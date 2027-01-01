//! Karte der Kamera finden, Fotos holen, Updates und Backups kopieren.
//!
//! Regeln: Auf der Karte wird nie etwas gelöscht, nur ein eigener Auftrag (auftrag.rs). Geschrieben wird erst in eine Hilfsdatei,
//! dann zurückgelesen und verglichen, dann erst umbenannt.
#[cfg(windows)]
use crate::fenster;
#[cfg(target_os = "macos")]
use crate::mac;
use crate::pruefen::{self, Apx, Art, Erg, FLASH};
use sha2::{Digest, Sha256};
use std::fs::{self, File, OpenOptions};
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::time::{Duration, SystemTime};

const FEHLT_PLATZ: u64 = 1 << 20;

// ---------- Laufwerke ----------

pub struct Laufwerk {
    pub ort: PathBuf,
    pub name: String,
    /// Karte mit einem Dateisystem, das die Kamera lesen kann
    pub fat: bool,
}

/// Für Versuche ohne Kamera: PIXELOS_DEMO zeigt auf einen Ordner mit KARTEN/ und PC/.
fn demo() -> Option<PathBuf> {
    std::env::var_os("PIXELOS_DEMO").map(PathBuf::from)
}

pub fn laufwerke() -> Vec<Laufwerk> {
    if let Some(d) = demo() {
        let mut l: Vec<_> = fs::read_dir(d.join("KARTEN")).into_iter().flatten().flatten().map(|e| von(e.path(), true)).collect();
        l.sort_by(|a, b| a.name.cmp(&b.name));
        return l;
    }
    system_laufwerke()
}

fn von(ort: PathBuf, fat: bool) -> Laufwerk {
    let name = ort.file_name().map_or_else(|| ort.display().to_string(), |n| n.to_string_lossy().into_owned());
    Laufwerk { ort, name, fat }
}

#[cfg(target_os = "linux")]
fn system_laufwerke() -> Vec<Laufwerk> {
    mounts().into_iter().filter(|(_, o, _)| ["/run/media/", "/media/", "/mnt/"].iter().any(|p| o.starts_with(p))).map(|(_, o, art)| von(o.into(), ["vfat", "exfat", "msdos"].contains(&art.as_str()))).collect()
}

/// Gerät, Ort und Art aller eingehängten Datenträger
#[cfg(target_os = "linux")]
fn mounts() -> Vec<(String, String, String)> {
    let t = fs::read_to_string("/proc/mounts").unwrap_or_default();
    t.lines()
        .filter_map(|z| {
            let mut t = z.split(' ');
            Some((t.next()?.to_string(), entkommen(t.next()?), t.next()?.to_string()))
        })
        .collect()
}

/// Angesteckter Datenträger mit einem Dateisystem, das die Kamera lesen kann
#[derive(Clone, Debug, PartialEq)]
pub struct Gesteckt {
    pub geraet: String,
    /// Zählt bei jedem Anstecken weiter, so ist dieselbe Karte nach dem Umstecken neu
    pub id: String,
    pub name: String,
    pub kamera: bool,
    pub offen: bool,
}

/// Viele Systeme öffnen eine Karte nicht von selbst. Hier stehen auch die, die noch zu sind.
#[cfg(target_os = "linux")]
pub fn gesteckt() -> Vec<Gesteckt> {
    if demo().is_some() {
        return Vec::new();
    }
    let r = std::process::Command::new("lsblk").args(["-Ppno", "NAME,FSTYPE,LABEL,MOUNTPOINT,HOTPLUG,VENDOR,MODEL,PKNAME"]).stdin(std::process::Stdio::null()).output();
    let text = r.map(|r| String::from_utf8_lossy(&r.stdout).into_owned()).unwrap_or_default();
    gesteckt_aus(&text, &|platte| fs::read_to_string(format!("/sys/block/{}/diskseq", platte.trim_start_matches("/dev/"))).unwrap_or_default().trim().to_string())
}

/// So meldet sich die Kamera im USB-Speichermodus: seit 0.9.11 mit eigenem Namen, davor mit dem des SDK
#[cfg(any(target_os = "linux", windows))]
pub fn unsere(hersteller: &str, modell: &str) -> bool {
    matches!((hersteller.trim(), modell.trim()), ("PixelOS", "PIXI Kamera") | ("AppoTech", "JT5295 SDK Disk"))
}

#[cfg(target_os = "linux")]
fn gesteckt_aus(text: &str, nummer: &dyn Fn(&str) -> String) -> Vec<Gesteckt> {
    let feld = |z: &str, n: &str| {
        let z = format!(" {z}");
        z.split_once(&format!(" {n}=\"")).and_then(|(_, r)| r.split_once('"')).map(|(w, _)| w.trim().to_string()).unwrap_or_default()
    };
    let kameras: Vec<String> = text.lines().filter(|z| unsere(&feld(z, "VENDOR"), &feld(z, "MODEL"))).map(|z| feld(z, "NAME")).collect();
    text.lines()
        .filter(|z| feld(z, "HOTPLUG") == "1" && ["vfat", "exfat"].contains(&feld(z, "FSTYPE").as_str()))
        .map(|z| {
            let (geraet, name) = (feld(z, "NAME"), feld(z, "LABEL"));
            let platte = Some(feld(z, "PKNAME")).filter(|p| !p.is_empty()).unwrap_or_else(|| geraet.clone());
            Gesteckt { id: format!("{geraet}:{}", nummer(&platte)), name: if name.is_empty() { "Karte".into() } else { name }, kamera: kameras.contains(&platte), offen: !feld(z, "MOUNTPOINT").is_empty(), geraet }
        })
        .collect()
}

/// Ändert sich, sobald etwas an- oder abgesteckt, geöffnet oder ausgeworfen wird
#[cfg(target_os = "linux")]
pub fn spur() -> String {
    let nummern: Vec<String> = fs::read_dir("/sys/block").into_iter().flatten().flatten().filter_map(|e| fs::read_to_string(e.path().join("diskseq")).ok()).collect();
    ["/proc/partitions", "/proc/mounts"].map(|p| fs::read_to_string(p).unwrap_or_default()).concat() + &nummern.concat()
}
#[cfg(windows)]
pub fn spur() -> String {
    if demo().is_some() { String::new() } else { format!("{:?}{:?}", fenster::platten(), fenster::usb_namen()) }
}
#[cfg(target_os = "macos")]
pub fn spur() -> String {
    mac::spur()
}

#[cfg(target_os = "linux")]
pub fn oeffnen(geraet: &str) -> Erg<()> {
    let r = std::process::Command::new("udisksctl").args(["mount", "--no-user-interaction", "-b", geraet]).stdin(std::process::Stdio::null()).output();
    match r {
        Ok(r) if r.status.success() => Ok(()),
        _ => Err("Die Karte ließ sich nicht öffnen. Bitte einmal im Dateimanager anklicken.".into()),
    }
}

/// Windows öffnet Karten selbst. Zu ist hier nur eine Kamera, die schon ausgeworfen wurde.
#[cfg(windows)]
pub fn gesteckt() -> Vec<Gesteckt> {
    if demo().is_some() {
        return Vec::new();
    }
    let passt = |p: &fenster::Platte| p.karte.as_ref().map_or(p.kamera, |k| k.1.contains("FAT"));
    let name = |p: &fenster::Platte| p.karte.as_ref().map(|k| k.0.clone()).filter(|n| !n.is_empty()).unwrap_or_else(|| "Karte".into());
    fenster::platten().into_iter().filter(passt).map(|p| Gesteckt { name: name(&p), kamera: p.kamera, offen: p.karte.is_some(), id: p.id, geraet: p.buchstabe }).collect()
}
/// Gleich nach dem Anstecken braucht Windows noch einen Moment
#[cfg(windows)]
pub fn oeffnen(geraet: &str) -> Erg<()> {
    for _ in 0..10 {
        if fenster::inhalt(geraet).is_some() {
            return Ok(());
        }
        std::thread::sleep(Duration::from_millis(300));
    }
    Err("Die Karte ist ausgeworfen. Zieh das Kabel kurz ab und steck es wieder an.".into())
}

/// Der Mac öffnet Karten meist selbst. Hier interessiert nur die Kamera.
#[cfg(target_os = "macos")]
pub fn gesteckt() -> Vec<Gesteckt> {
    if demo().is_some() {
        return Vec::new();
    }
    let m = mac::mounts();
    let eine = |u: mac::Usb| {
        let offen = u.platten.iter().find_map(|p| m.iter().find(|m| m.0 == format!("/dev/{p}")));
        let name = offen.and_then(|m| Path::new(&m.1).file_name()).map_or("Karte".into(), |n| n.to_string_lossy().into_owned());
        // Zu: die Partition nehmen, sonst die ganze Karte
        let platte = u.platten.iter().max_by_key(|p| p.len())?;
        Some(Gesteckt { geraet: offen.map_or_else(|| format!("/dev/{platte}"), |m| m.0.clone()), kamera: true, offen: offen.is_some(), name, id: u.id.clone() })
    };
    mac::usb().into_iter().filter(mac::Usb::kamera).filter_map(eine).collect()
}
#[cfg(target_os = "macos")]
pub fn oeffnen(geraet: &str) -> Erg<()> {
    for _ in 0..5 {
        if ort_von(geraet).is_some() || mac::einhaengen(geraet) {
            return Ok(());
        }
        std::thread::sleep(Duration::from_millis(500));
    }
    Err("Die Karte ließ sich nicht öffnen. Zieh das Kabel kurz ab und steck es wieder an.".into())
}

/// Der Kernel schreibt Leerzeichen und Ähnliches als \040
#[cfg(target_os = "linux")]
fn entkommen(s: &str) -> String {
    let (b, mut aus, mut i) = (s.as_bytes(), Vec::new(), 0);
    while i < b.len() {
        let zahl = (b[i] == b'\\').then(|| b.get(i + 1..i + 4)).flatten().and_then(|o| u8::from_str_radix(std::str::from_utf8(o).ok()?, 8).ok());
        aus.push(zahl.unwrap_or(b[i]));
        i += if zahl.is_some() { 4 } else { 1 };
    }
    String::from_utf8_lossy(&aus).into_owned()
}

#[cfg(target_os = "macos")]
fn system_laufwerke() -> Vec<Laufwerk> {
    mac::mounts().into_iter().filter(|(g, o, _)| g.starts_with("/dev/disk") && o.starts_with("/Volumes/")).map(|(_, o, art)| von(o.into(), ["msdos", "exfat"].contains(&art.as_str()))).collect()
}

#[cfg(windows)]
fn system_laufwerke() -> Vec<Laufwerk> {
    let karte = |b: String| {
        let (name, art) = fenster::inhalt(&b)?; // None: leerer Kartenleser
        Some(Laufwerk { name: if name.is_empty() { b.clone() } else { name }, fat: art.contains("FAT"), ort: format!("{b}\\").into() })
    };
    fenster::buchstaben().into_iter().filter_map(karte).collect()
}

/// Freier und gesamter Platz in Bytes
#[cfg(unix)]
fn platz(ort: &Path) -> Option<(u64, u64)> {
    use std::os::unix::ffi::OsStrExt;
    let c = std::ffi::CString::new(ort.as_os_str().as_bytes()).ok()?;
    let mut s: libc::statvfs = unsafe { std::mem::zeroed() };
    if unsafe { libc::statvfs(c.as_ptr(), &mut s) } != 0 {
        return None;
    }
    #[allow(clippy::unnecessary_cast)]
    Some((s.f_bavail as u64 * s.f_frsize as u64, s.f_blocks as u64 * s.f_frsize as u64))
}

#[cfg(windows)]
fn platz(ort: &Path) -> Option<(u64, u64)> {
    use std::os::windows::ffi::OsStrExt;
    let w: Vec<u16> = ort.as_os_str().encode_wide().chain([0]).collect();
    let (mut frei, mut alles) = (0u64, 0u64);
    let ok = unsafe { windows_sys::Win32::Storage::FileSystem::GetDiskFreeSpaceExW(w.as_ptr(), &mut frei, &mut alles, std::ptr::null_mut()) };
    (ok != 0).then_some((frei, alles))
}

// ---------- Ordner am PC ----------

#[derive(Clone, Debug)]
pub struct Ordner {
    pub bilder: PathBuf,
    pub backups: PathBuf,
}

impl Ordner {
    pub fn finden() -> Ordner {
        if let Some(d) = demo() {
            return Ordner { bilder: d.join("PC/PixelOS"), backups: d.join("PC/PixelOS-Backups") };
        }
        let heim = std::env::home_dir().unwrap_or_else(|| PathBuf::from("."));
        let ordner = |xdg: &str, sonst: &str| xdg_ordner(&heim, xdg).unwrap_or_else(|| heim.join(sonst));
        Ordner { bilder: ordner("PICTURES", "Pictures").join("PixelOS"), backups: ordner("DOCUMENTS", "Documents").join("PixelOS-Backups") }
    }
}

fn xdg_ordner(heim: &Path, art: &str) -> Option<PathBuf> {
    if !cfg!(target_os = "linux") {
        return None;
    }
    let konfig = std::env::var_os("XDG_CONFIG_HOME").map_or_else(|| heim.join(".config"), PathBuf::from);
    let t = fs::read_to_string(konfig.join("user-dirs.dirs")).ok()?;
    let wert = t.lines().find_map(|z| z.strip_prefix(&format!("XDG_{art}_DIR=\""))?.strip_suffix('"'))?;
    Some(match wert.strip_prefix("$HOME") {
        Some(rest) => heim.join(rest.trim_start_matches('/')),
        None => wert.into(),
    })
}

// ---------- Lesen und Schreiben ----------

fn io<T>(was: &str, e: std::io::Result<T>) -> Erg<T> {
    e.map_err(|e| {
        use std::io::ErrorKind::*;
        let grund = match e.kind() {
            NotFound => "nicht mehr da. Ist die Karte noch drin?".to_string(),
            PermissionDenied | ReadOnlyFilesystem => "kein Schreiben erlaubt. Steht die Kamera auf „Nur lesen“?".to_string(),
            StorageFull => "kein Platz mehr.".to_string(),
            _ => e.to_string(),
        };
        format!("{was}: {grund}")
    })
}

type Summe = [u8; 32];

fn summe_von(d: &[u8]) -> Summe {
    Sha256::digest(d).into()
}

fn kurz(s: &Summe) -> String {
    s[..4].iter().map(|b| format!("{b:02x}")).collect()
}

fn summe(ort: &Path) -> std::io::Result<Summe> {
    let mut f = File::open(ort)?;
    #[cfg(target_os = "linux")]
    unsafe {
        // wirklich vom Datenträger lesen, nicht aus dem Zwischenspeicher
        use std::os::fd::AsRawFd;
        libc::posix_fadvise(f.as_raw_fd(), 0, 0, libc::POSIX_FADV_DONTNEED);
    }
    #[cfg(target_os = "macos")]
    unsafe {
        use std::os::fd::AsRawFd;
        libc::fcntl(f.as_raw_fd(), libc::F_NOCACHE, 1);
    }
    let (mut h, mut puffer) = (Sha256::new(), vec![0u8; 1 << 18]);
    loop {
        match f.read(&mut puffer)? {
            0 => return Ok(h.finalize().into()),
            n => h.update(&puffer[..n]),
        }
    }
}

/// Löscht die Hilfsdatei, egal wie es ausgeht.
struct Hilfe(PathBuf);
impl Drop for Hilfe {
    fn drop(&mut self) {
        let _ = fs::remove_file(&self.0);
    }
}

fn schreiben(ziel: &Path, daten: &[u8], zeit: Option<SystemTime>) -> Erg<()> {
    uebernehmen(ziel, zeit, |f| f.write_all(daten).map(|()| summe_von(daten)))
}
/// Kopiert in kleinen Stücken, damit ein langes Video nicht ganz in den Speicher muss
fn kopieren(quelle: &Path, nach: &mut File) -> std::io::Result<Summe> {
    let (mut von, mut h, mut puffer) = (File::open(quelle)?, Sha256::new(), vec![0u8; 1 << 18]);
    loop {
        match von.read(&mut puffer)? {
            0 => return Ok(h.finalize().into()),
            n => {
                h.update(&puffer[..n]);
                nach.write_all(&puffer[..n])?;
            }
        }
    }
}
/// Füllt erst eine Hilfsdatei, liest sie zur Kontrolle zurück und tauscht dann. `fuellen` gibt die Summe dessen zurück, was drinstehen muss.
fn uebernehmen(ziel: &Path, zeit: Option<SystemTime>, fuellen: impl FnOnce(&mut File) -> std::io::Result<Summe>) -> Erg<()> {
    let name = ziel.file_name().unwrap_or_default().to_string_lossy().into_owned();
    let hilfe = Hilfe(ziel.with_extension("TMP"));
    let soll = io(&name, (|| {
        let mut f = File::create(&hilfe.0)?;
        let soll = fuellen(&mut f)?;
        if let Some(z) = zeit {
            let _ = f.set_modified(z);
        }
        f.sync_all().map(|()| soll)
    })())?;
    if io(&name, summe(&hilfe.0))? != soll {
        return Err(format!("{name}: Die Kopie stimmt nicht. Es wurde nichts ersetzt."));
    }
    io(&name, fs::rename(&hilfe.0, ziel))?;
    // Beim Ersetzen steht im Verzeichnis zuerst noch, wo die alte Datei lag. Linux schreibt das sonst erst Sekunden später:
    // Wer in der Zeit das Kabel zieht, hat eine unlesbare Datei (so passiert am 31.12.2026). „Fertig“ heißt deshalb: alles steht drauf.
    io(&name, OpenOptions::new().write(true).open(ziel).and_then(|f| f.sync_all()))?;
    #[cfg(windows)]
    fenster::leeren(ziel);
    // Am Mac drückt sync_all alles bis in die Karte. Das Verzeichnis lässt sich dort nicht bei jedem Dateisystem einzeln sichern.
    #[cfg(target_os = "macos")]
    unsafe {
        libc::sync();
    }
    #[cfg(target_os = "linux")]
    if let Some(o) = ziel.parent() {
        let o = io(&name, File::open(o))?;
        io(&name, o.sync_all())?;
        if unsafe { libc::syncfs(std::os::fd::AsRawFd::as_raw_fd(&o)) } != 0 {
            return Err(format!("{name}: {}", std::io::Error::last_os_error()));
        }
    }
    Ok(())
}

/// Für Dateien am PC: schreiben, zurücklesen, vergleichen, dann erst umbenennen
pub fn sichern(ziel: &Path, daten: &[u8]) -> Erg<()> {
    schreiben(ziel, daten, None)
}

// ---------- Übersicht ----------

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Aufnahme {
    pub name: String,
    pub video: bool,
    pub bytes: u64,
    pub zeit: SystemTime,
    pub karte: Option<PathBuf>,
    pub pc: Option<PathBuf>,
}

impl Aufnahme {
    pub fn ort(&self) -> &Path {
        self.pc.as_deref().or(self.karte.as_deref()).unwrap_or(Path::new(""))
    }
    pub fn neu(&self) -> bool {
        self.pc.is_none()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Sicherung {
    pub name: String,
    pub ort: PathBuf,
    pub zeit: SystemTime,
    /// "Original", "PixelOS", "Unbekannt", leer = beschädigt
    pub inhalt: &'static str,
    pub summe: Summe,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Karte {
    pub ort: PathBuf,
    pub name: String,
    pub leer: bool,
    pub frei: u64,
    pub gesamt: u64,
    /// PixelOS, Recovery, DOOM: fehlt, in Ordnung oder beschädigt
    pub programme: [Option<Erg<Apx>>; 3],
    pub bytes: [u64; 3], // Fotos, Videos, Rest
    pub backups: Vec<Sicherung>,
    /// so viele Backups werden noch gelesen
    pub fehlen: usize,
    /// Die Karte steckt in der Kamera, und deren PixelOS nimmt Aufträge der App an
    pub hoert: bool,
    /// Das PixelOS, das dann gerade läuft, sonst leer
    pub system: String,
    /// Die Karte steckt in der Kamera, und die ist im Rettungsmenü (ab Update 9)
    pub rettung: bool,
}

fn name_ok(n: &str, endungen: &[&str]) -> bool {
    n.rsplit_once('.').is_some_and(|(s, e)| {
        endungen.iter().any(|x| e.eq_ignore_ascii_case(x)) && (1..=40).contains(&s.len()) && s.bytes().all(|b| b.is_ascii_alphanumeric() || b"_~-".contains(&b))
    })
}

fn dateien(ort: &Path, endungen: &[&str]) -> Vec<(String, PathBuf, u64, SystemTime)> {
    let mut l: Vec<_> = fs::read_dir(ort)
        .into_iter()
        .flatten()
        .flatten()
        .filter_map(|e| {
            let (name, m) = (e.file_name().into_string().ok()?, e.metadata().ok()?);
            (m.is_file() && name_ok(&name, endungen)).then(|| (name, e.path(), m.len(), m.modified().unwrap_or(SystemTime::UNIX_EPOCH)))
        })
        .collect();
    l.sort();
    l
}

const FOTO: &[&str] = &["jpg", "jpeg"];
const VIDEO: &[&str] = &["avi"];

/// Alle Karten, die zur Kamera passen, dazu leere FAT-Karten
pub fn karten() -> Vec<(Laufwerk, bool)> {
    laufwerke()
        .into_iter()
        .filter_map(|l| {
            let namen: Vec<String> = fs::read_dir(&l.ort).ok()?.flatten().map(|e| e.file_name().to_string_lossy().to_uppercase()).collect();
            let da = |n: &str| namen.iter().any(|x| x == n);
            if l.ort.join("APPS/PIXELOS.APX").is_file() || da("PHOTO") && da("VIDEO") {
                return Some((l, false));
            }
            (l.fat && namen.iter().all(|n| n.starts_with('.') || n == "SYSTEM VOLUME INFORMATION")).then_some((l, true))
        })
        .collect()
}

fn sicherungen(ort: &Path) -> Vec<Sicherung> {
    dateien(ort, &["bin"])
        .into_iter()
        .map(|d| sicherung(d, &mut |_| ()))
        .collect()
}

pub type Datei = (String, PathBuf, u64, SystemTime);

pub fn backup_dateien(karte: &Path) -> Vec<Datei> {
    dateien(&karte.join("BACKUP"), &["bin"]).into_iter().filter(|d| kamera_backup(&d.0)).collect()
}

/// Liest in Stücken und meldet jedes, damit ein Balken mitlaufen kann
fn stueckweise(ort: &Path, neu: &mut dyn FnMut(u64)) -> std::io::Result<Vec<u8>> {
    use std::io::Read;
    let mut f = fs::File::open(ort)?;
    let mut d = Vec::with_capacity(f.metadata().map_or(0, |m| m.len().min(FLASH as u64) as usize));
    loop {
        let n = (&mut f).take(64 << 10).read_to_end(&mut d)?;
        if n == 0 {
            return Ok(d);
        }
        #[cfg(debug_assertions)]
        if let Some(ms) = std::env::var("PIXELOS_LANGSAM").ok().filter(|_| ort.components().any(|c| c.as_os_str() == "KARTEN")).and_then(|t| t.parse().ok()) {
            std::thread::sleep(std::time::Duration::from_millis(ms)); // so langsam wie an der Kamera
        }
        neu(n as u64);
    }
}

/// Liest das ganze Backup, an der Kamera gut eine Sekunde. `neu` bekommt die Größe jedes gelesenen Stücks.
pub fn sicherung((name, ort, bytes, zeit): Datei, neu: &mut dyn FnMut(u64)) -> Sicherung {
    let d = if bytes == FLASH as u64 { stueckweise(&ort, neu).unwrap_or_default() } else { Vec::new() };
    Sicherung { inhalt: pruefen::backup(&d).unwrap_or(""), summe: summe_von(&d), name, ort, zeit }
}

fn kamera_backup(n: &str) -> bool {
    n.len() == 12 && n.is_ascii() && n[..4].eq_ignore_ascii_case("PIXI") && n[4..8].bytes().all(|b| b.is_ascii_digit())
}

pub fn backups_pc(o: &Ordner) -> Vec<Sicherung> {
    sicherungen(&o.backups)
}

/// Ändert sich dieser Wert nicht, muss die Karte nicht neu gelesen werden.
pub fn kennung(ort: &Path) -> Vec<(String, u64, Option<SystemTime>)> {
    ["", "APPS", "PHOTO", "VIDEO", "BACKUP"]
        .iter()
        .flat_map(|o| fs::read_dir(ort.join(o)).into_iter().flatten().flatten())
        .map(|e| {
            let m = e.metadata().ok();
            (e.path().to_string_lossy().into_owned(), m.as_ref().map_or(0, |m| m.len()), m.and_then(|m| m.modified().ok()))
        })
        .collect()
}

pub const UNLESBAR: &str = "Die Karte hat einen Fehler, nicht die Kamera. Repariere zuerst die Karte.";

/// None = gibt es nicht. Eine Datei, die da ist, sich aber nicht lesen lässt, ist etwas anderes: Dann ist die Karte beschädigt.
fn programm(ort: &Path, neu: &mut dyn FnMut(u64)) -> Option<Erg<Apx>> {
    match stueckweise(ort, neu) {
        Ok(d) => Some(pruefen::apx(&d)),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => None,
        Err(_) => Some(Err(UNLESBAR.into())),
    }
}

/// Alles bis auf die Backups: Die sind groß und kommen an der Kamera einzeln hinterher.
/// `anteil` bekommt den Fortschritt von 0 bis 1.
pub fn lesen(l: &Laufwerk, leer: bool, anteil: &mut dyn FnMut(f32)) -> Karte {
    let orte = Art::ALLE.map(|a| l.ort.join("APPS").join(a.datei()));
    let alle: u64 = orte.iter().filter_map(|o| Some(o.metadata().ok()?.len())).sum();
    let mut da = 0;
    let mut neu = |n| {
        da += n;
        anteil(da as f32 / alle.max(da) as f32);
    };
    let (frei, gesamt) = platz(&l.ort).unwrap_or((0, 0));
    let zusammen = |o: &str, e| dateien(&l.ort.join(o), e).iter().map(|d| d.2).sum::<u64>();
    let (fotos, videos) = (zusammen("PHOTO", FOTO), zusammen("VIDEO", VIDEO));
    Karte {
        programme: orte.map(|o| programm(&o, &mut neu)),
        bytes: [fotos, videos, (gesamt - frei.min(gesamt)).saturating_sub(fotos + videos)],
        backups: Vec::new(),
        fehlen: 0,
        hoert: false,
        system: String::new(),
        rettung: false,
        ort: l.ort.clone(),
        name: l.name.clone(),
        leer,
        frei,
        gesamt,
    }
}

// ---------- Fotos und Videos ----------

/// Namen, unter denen eine Aufnahme schon geholt sein kann: PX1.JPG, PX1-2.JPG, ...
fn am_pc<'a>(ziel: &'a Path, name: &'a str) -> impl Iterator<Item = PathBuf> + 'a {
    let (s, e) = name.rsplit_once('.').unwrap_or((name, ""));
    std::iter::once(ziel.join(name)).chain((2..1000).map(move |i| ziel.join(format!("{s}-{i}.{e}"))))
}

/// Alles von der Karte und vom PC, jede Aufnahme einmal, neueste zuerst
pub fn aufnahmen(karte: Option<&Path>, o: &Ordner) -> Vec<Aufnahme> {
    let mut aus = Vec::new();
    let mut weg = std::collections::HashSet::new();
    for (ordner, endung, video) in [("PHOTO", FOTO, false), ("VIDEO", VIDEO, true)] {
        for (name, ort, bytes, zeit) in karte.map_or(Vec::new(), |k| dateien(&k.join(ordner), endung)) {
            let pc = am_pc(&o.bilder, &name).map_while(|p| Some((fs::metadata(&p).ok()?, p))).find_map(|(m, p)| {
                // gleiche Größe reicht nicht: im Zweifel den Inhalt vergleichen
                let nah = m.modified().is_ok_and(|t| t.duration_since(zeit).unwrap_or_else(|e| e.duration()) <= Duration::from_secs(2));
                (m.len() == bytes && (nah || matches!((summe(&p), summe(&ort)), (Ok(a), Ok(b)) if a == b))).then_some(p)
            });
            weg.extend(pc.clone());
            aus.push(Aufnahme { name, video, bytes, zeit, karte: Some(ort), pc });
        }
    }
    for (e, video) in [(FOTO, false), (VIDEO, true)] {
        aus.extend(dateien(&o.bilder, e).into_iter().filter(|d| !weg.contains(&d.1)).map(|(name, ort, bytes, zeit)| Aufnahme { name, video, bytes, zeit, karte: None, pc: Some(ort) }));
    }
    aus.sort_by(|a, b| b.zeit.cmp(&a.zeit).then_with(|| b.name.cmp(&a.name)));
    aus
}

/// Kopiert eine Aufnahme an den PC. Gleicher Name mit anderem Inhalt bekommt eine Nummer. true = neu kopiert
pub fn holen(quelle: &Path, o: &Ordner) -> Erg<bool> {
    let name = quelle.file_name().and_then(|n| n.to_str()).filter(|n| name_ok(n, &["jpg", "jpeg", "avi"])).ok_or("Unbekannter Name.")?;
    let zeit = io(name, fs::metadata(quelle))?.modified().ok();
    io(name, fs::create_dir_all(&o.bilder))?;
    let mut soll = None;
    for ziel in am_pc(&o.bilder, name) {
        if !ziel.exists() {
            return uebernehmen(&ziel, zeit, |f| kopieren(quelle, f)).map(|()| true);
        }
        let soll = match soll {
            Some(s) => s,
            None => *soll.insert(io(name, summe(quelle))?),
        };
        if io(name, summe(&ziel))? == soll {
            return Ok(false);
        }
    }
    Err(format!("{name}: Es gibt schon zu viele Dateien mit diesem Namen."))
}

// ---------- Update ----------

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Vergleich {
    Neuer,
    Aelter,
    Gleich,
    Unklar,
}

pub fn vergleich(alt: Option<&Erg<Apx>>, neu: &Apx) -> Vergleich {
    let Some(Ok(alt)) = alt else { return Vergleich::Unklar };
    let (a, n) = (pruefen::zahlen(&alt.version), pruefen::zahlen(&neu.version));
    match n.cmp(&a) {
        _ if alt.build == neu.build => Vergleich::Gleich,
        std::cmp::Ordering::Greater if !a.is_empty() => Vergleich::Neuer,
        std::cmp::Ordering::Less if !n.is_empty() => Vergleich::Aelter,
        _ => Vergleich::Unklar,
    }
}

/// Legt eine geprüfte .APX nach APPS. Die bisherige bleibt mit Version im Namen als Reserve; ihr Name kommt zurück.
pub fn installieren(karte: &Path, daten: &[u8]) -> Erg<Option<String>> {
    let neu = pruefen::apx(daten)?;
    let apps = karte.join("APPS");
    if !karte.is_dir() {
        return Err("Die Karte ist nicht mehr da.".into());
    }
    io("APPS", if apps.is_dir() { Ok(()) } else { fs::create_dir(&apps) })?;
    let ziel = apps.join(neu.art.datei());
    let alt = if ziel.exists() { Some(fs::read(&ziel).map_err(|_| UNLESBAR.to_string())?) } else { None };
    if alt.as_deref() == Some(daten) {
        return Ok(None);
    }
    let braucht = (daten.len() + alt.as_ref().map_or(0, Vec::len)) as u64 + FEHLT_PLATZ;
    if platz(karte).is_some_and(|(frei, _)| frei < braucht) {
        return Err("Auf der Karte ist zu wenig Platz.".into());
    }
    let mut reserve = None;
    if let Some(alt) = alt.filter(|a| !a.is_empty()) {
        let stamm = neu.art.datei().trim_end_matches(".APX");
        let nummer = kurz(&summe_von(&alt));
        let version = pruefen::apx(&alt).map_or(nummer.clone(), |v| if v.version.is_empty() { v.build.chars().take(8).collect() } else { v.version.replace("Update ", "") });
        let sauber: String = version.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '.').collect();
        let mut r = apps.join(format!("{stamm}-{sauber}.APX"));
        if r.exists() && io("Reserve", fs::read(&r))? != alt {
            r = apps.join(format!("{stamm}-{nummer}.APX")); // gleiche Version, anderer Inhalt
        }
        if !r.exists() {
            schreiben(&r, &alt, None)?;
        }
        reserve = r.file_name().map(|n| n.to_string_lossy().into_owned());
    }
    schreiben(&ziel, daten, None)?;
    Ok(reserve)
}

/// Kopiert ein Backup an den PC und gibt den neuen Namen zurück.
/// Holt das Backup, dessen Namen die Kamera gerade genannt hat
pub fn neues_backup(karte: &Path, name: &str, o: &Ordner, neu: &mut dyn FnMut(u64)) -> Erg<String> {
    if !kamera_backup(name) {
        return Err("Die Kamera hat einen unbekannten Namen genannt.".into());
    }
    backup_holen(&karte.join("BACKUP").join(name), o, neu).map_err(|e| format!("Das Backup liegt auf der Karte, kam aber nicht am PC an. {e}"))
}
pub fn backup_holen(quelle: &Path, o: &Ordner, neu: &mut dyn FnMut(u64)) -> Erg<String> {
    let name = quelle.file_name().and_then(|n| n.to_str()).filter(|n| kamera_backup(n)).ok_or("Unbekannter Name.")?;
    let daten = io(name, stueckweise(quelle, neu))?;
    let (inhalt, s) = (pruefen::backup(&daten)?, summe_von(&daten));
    let ziel = o.backups.join(format!("{}-{inhalt}-{}.BIN", name[..8].to_uppercase(), kurz(&s)));
    io(name, fs::create_dir_all(&o.backups))?;
    if !(ziel.exists() && io(name, summe(&ziel))? == s) {
        schreiben(&ziel, &daten, fs::metadata(quelle).and_then(|m| m.modified()).ok())?;
    }
    Ok(ziel.file_name().unwrap_or_default().to_string_lossy().into_owned())
}

// ---------- Betriebssystem ----------

/// Nur wenn das System meldet, dass es fertig ist, kommt Ok zurück.
#[cfg(target_os = "linux")]
pub fn auswerfen(ort: &Path) -> Erg<()> {
    let geraet = mounts().into_iter().find(|(_, o, _)| Path::new(o) == ort).ok_or("Die Karte ist nicht mehr da.")?.0;
    for _ in 0..3 {
        let r = std::process::Command::new("udisksctl").args(["unmount", "--no-user-interaction", "-b", &geraet]).stdin(std::process::Stdio::null()).output();
        match r {
            Ok(r) if r.status.success() => return Ok(()),
            Ok(_) => std::thread::sleep(Duration::from_secs(1)),
            Err(_) => return Err("Auswerfen ging nicht. Bitte im Dateimanager auswerfen.".into()),
        }
    }
    Err("Die Karte ist noch in Benutzung. Andere Fenster schließen und nochmal versuchen.".into())
}

/// Hängt die Karte aus und sagt es auch der Kamera. Erst dann beendet sie den USB-Modus von selbst.
#[cfg(target_os = "linux")]
pub fn auswerfen_mit_kamera(ort: &Path) -> Erg<()> {
    let geraet = mounts().into_iter().find(|(_, o, _)| Path::new(o) == ort).ok_or("Die Karte ist nicht mehr da.")?.0;
    auswerfen(ort)?;
    let name = geraet.trim_start_matches("/dev/");
    let busctl = |args: &[&str]| {
        let r = std::process::Command::new("busctl").args(args).stdin(std::process::Stdio::null()).output().ok()?;
        r.status.success().then(|| String::from_utf8_lossy(&r.stdout).into_owned())
    };
    const DIENST: &str = "org.freedesktop.UDisks2";
    busctl(&["get-property", DIENST, &format!("/org/freedesktop/UDisks2/block_devices/{name}"), "org.freedesktop.UDisks2.Block", "Drive"])
        .and_then(|t| Some(t.split('"').nth(1)?.to_string()))
        .and_then(|platte| busctl(&["call", DIENST, &platte, "org.freedesktop.UDisks2.Drive", "Eject", "a{sv}", "1", "auth.no_user_interaction", "b", "true"]))
        .map(|_| ())
        .ok_or("Die Kamera hat vom Auswerfen nichts gemerkt. Drück dort LINKS und dann den AUSLÖSER.".into())
}
/// Unter Windows und am Mac hört die Kamera jedes Auswerfen
#[cfg(not(target_os = "linux"))]
pub fn auswerfen_mit_kamera(ort: &Path) -> Erg<()> {
    auswerfen(ort)
}

/// Das Rettungsmenü hat kein Laufwerk, meldet sich aber mit seinem Namen
#[cfg(target_os = "linux")]
pub fn im_rettungsmenue() -> bool {
    demo().is_none() && fs::read_dir("/sys/bus/usb/devices").into_iter().flatten().flatten().any(|e| fs::read_to_string(e.path().join("product")).is_ok_and(|n| n.trim() == "PIXI Rettungsmenue"))
}
#[cfg(windows)]
pub fn im_rettungsmenue() -> bool {
    demo().is_none() && fenster::usb_namen().iter().any(|n| n == "PIXI Rettungsmenue")
}
#[cfg(target_os = "macos")]
pub fn im_rettungsmenue() -> bool {
    demo().is_none() && mac::usb().iter().any(|u| u.name == "PIXI Rettungsmenue")
}

/// Steckt die Kamera am Kabel, egal in welchem Modus?
#[cfg(target_os = "linux")]
pub fn am_kabel() -> bool {
    fs::read_dir("/sys/bus/usb/devices").into_iter().flatten().flatten().any(|e| fs::read_to_string(e.path().join("product")).is_ok_and(|n| n.starts_with("PIXI ")))
}
#[cfg(windows)]
pub fn am_kabel() -> bool {
    fenster::usb_namen().iter().any(|n| n.starts_with("PIXI "))
}
#[cfg(target_os = "macos")]
pub fn am_kabel() -> bool {
    mac::usb().iter().any(|u| u.name.starts_with("PIXI "))
}

/// Wo ist dieses Gerät geöffnet?
#[cfg(target_os = "linux")]
pub fn ort_von(geraet: &str) -> Option<PathBuf> {
    mounts().into_iter().find(|m| m.0 == geraet).map(|m| m.1.into())
}
#[cfg(windows)]
pub fn ort_von(geraet: &str) -> Option<PathBuf> {
    fenster::inhalt(geraet).map(|_| format!("{geraet}\\").into())
}
#[cfg(target_os = "macos")]
pub fn ort_von(geraet: &str) -> Option<PathBuf> {
    mac::mounts().into_iter().find(|m| m.0 == geraet).map(|m| m.1.into())
}

/// Steckt diese Karte in der Kamera, oder nur in einem Kartenleser?
pub fn in_kamera(ort: &Path, da: &[Gesteckt]) -> bool {
    demo().is_some() || da.iter().any(|g| g.kamera && ort_von(&g.geraet).as_deref() == Some(ort))
}

/// Gibt den Speicher einer Kamera mit Original-Firmware frei, falls das System ihn geöffnet hat
#[cfg(target_os = "linux")]
pub fn original_schliessen() -> Erg<()> {
    for (g, ort, _) in mounts() {
        let platte = g.trim_start_matches("/dev/").trim_end_matches(|c: char| c.is_ascii_digit()).to_string();
        let modell = fs::read_to_string(format!("/sys/block/{platte}/device/vendor")).unwrap_or_default();
        if modell.trim().eq_ignore_ascii_case("buildwin") {
            auswerfen(Path::new(&ort))?;
        }
    }
    Ok(())
}
#[cfg(windows)]
pub fn original_schliessen() -> Erg<()> {
    fenster::freigeben(&|h, m| crate::leitung::art(h, m).is_some())
}
#[cfg(not(any(target_os = "linux", windows)))]
pub fn original_schliessen() -> Erg<()> {
    Ok(())
}

#[cfg(windows)]
pub fn auswerfen(ort: &Path) -> Erg<()> {
    let b: String = ort.to_string_lossy().chars().take(2).collect();
    if !fenster::buchstaben().contains(&b) {
        return Err("Die Karte ist nicht mehr da.".into());
    }
    fenster::auswerfen(&b)
}
#[cfg(target_os = "macos")]
pub fn auswerfen(ort: &Path) -> Erg<()> {
    if !mac::mounts().iter().any(|m| Path::new(&m.1) == ort) {
        return Err("Die Karte ist nicht mehr da.".into());
    }
    mac::auswerfen(ort)
}

pub fn zeigen(ort: &Path) -> Erg<()> {
    io("Ordner", fs::create_dir_all(ort))?;
    let programm = if cfg!(windows) { "explorer" } else if cfg!(target_os = "macos") { "open" } else { "xdg-open" };
    let null = std::process::Stdio::null;
    std::process::Command::new(programm).arg(ort).stdin(null()).stdout(null()).stderr(null()).spawn().map(|_| ()).map_err(|_| "Der Ordner ließ sich nicht öffnen.".into())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::pruefen::tests::{alt, neu, rec};
    use std::collections::BTreeMap;

    struct Aufbau(PathBuf);
    impl Drop for Aufbau {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }
    impl Aufbau {
        fn neu(name: &str) -> Aufbau {
            let a = Aufbau(std::env::temp_dir().join(format!("pixelos-test-{}-{name}", std::process::id())));
            for o in ["APPS", "PHOTO", "VIDEO", "BACKUP"] {
                fs::create_dir_all(a.sd().join(o)).unwrap();
            }
            fs::write(a.sd().join("APPS/PIXELOS.APX"), alt()).unwrap();
            for i in 0..3u8 {
                fs::write(a.sd().join(format!("PHOTO/PX00000{i}.JPG")), [b'b', b'i', i]).unwrap();
            }
            fs::write(a.sd().join("PHOTO/._PX000000.JPG"), b"x").unwrap();
            fs::write(a.sd().join("VIDEO/PV000001.AVI"), b"film").unwrap();
            a
        }
        fn sd(&self) -> PathBuf {
            self.0.join("KARTE")
        }
        fn o(&self) -> Ordner {
            Ordner { bilder: self.0.join("pc/bilder"), backups: self.0.join("pc/backups") }
        }
        fn alles(&self) -> Vec<Aufnahme> {
            aufnahmen(Some(&self.sd()), &self.o())
        }
        fn holen(&self) -> Vec<bool> {
            self.alles().iter().filter_map(|a| a.karte.as_ref()).map(|k| holen(k, &self.o()).unwrap()).collect()
        }
    }
    fn stand(ort: &Path) -> BTreeMap<PathBuf, Vec<u8>> {
        let mut aus = BTreeMap::new();
        for e in fs::read_dir(ort).into_iter().flatten().flatten() {
            if e.path().is_dir() { aus.extend(stand(&e.path())) } else { aus.insert(e.path(), fs::read(e.path()).unwrap()); }
        }
        aus
    }

    /// Mit echter FAT-Karte: PIXELOS_FAT=Ordner auf der Karte, PIXELOS_FAT_ABBILD=Abbild dahinter. Direkt nach „Fertig“
    /// wird das Abbild kopiert, als zöge jemand das Kabel. Die Kopie (….kopie) prüft dann fsck.fat.
    #[test]
    fn fertig_heisst_alles_steht_drauf() {
        let (Some(o), Some(abbild)) = (std::env::var_os("PIXELOS_FAT").map(PathBuf::from), std::env::var_os("PIXELOS_FAT_ABBILD").map(PathBuf::from)) else { return };
        let ziel = o.join("PIXELOS.APX");
        for (n, groesse) in [(1u8, 290_309usize), (2, 296_481), (3, 120_000)] {
            schreiben(&ziel, &vec![n; groesse], None).unwrap();
            fs::copy(&abbild, abbild.with_extension(format!("kopie{n}"))).unwrap();
        }
    }

    #[cfg(target_os = "linux")]
    #[test]
    fn angesteckt_aber_zu() {
        // So meldet Linux die Kamera, einen Stick und die feste Platte
        let t = r#"NAME="/dev/sda" FSTYPE="" LABEL="" MOUNTPOINT="" HOTPLUG="1" VENDOR="AppoTech" MODEL="JT5295 SDK Disk" PKNAME=""
NAME="/dev/sda1" FSTYPE="vfat" LABEL="MEINE KARTE" MOUNTPOINT="" HOTPLUG="1" VENDOR="" MODEL="" PKNAME="/dev/sda"
NAME="/dev/sdb" FSTYPE="exfat" LABEL="" MOUNTPOINT="/run/media/x/A B" HOTPLUG="1" VENDOR="SanDisk " MODEL="Ultra" PKNAME=""
NAME="/dev/sdc1" FSTYPE="ext4" LABEL="x" MOUNTPOINT="" HOTPLUG="1" VENDOR="" MODEL="" PKNAME="/dev/sdc"
NAME="/dev/nvme0n1p1" FSTYPE="vfat" LABEL="" MOUNTPOINT="" HOTPLUG="0" VENDOR="" MODEL="" PKNAME="/dev/nvme0n1""#;
        let l = gesteckt_aus(t, &|p| if p == "/dev/sda" { "25".into() } else { "7".into() });
        assert_eq!(l.len(), 2);
        assert_eq!(l[0], Gesteckt { geraet: "/dev/sda1".into(), id: "/dev/sda1:25".into(), name: "MEINE KARTE".into(), kamera: true, offen: false });
        assert!(!l[1].kamera && l[1].offen && l[1].name == "Karte" && l[1].id == "/dev/sdb:7");
        assert!(gesteckt_aus("", &|_| String::new()).is_empty());
        let neu = gesteckt_aus(&t.replace("AppoTech", "PixelOS ").replace("JT5295 SDK Disk", "PIXI Kamera     "), &|p| if p == "/dev/sda" { "25".into() } else { "7".into() });
        assert!(neu.len() == l.len() && neu.iter().zip(&l).all(|(a, b)| a.kamera == b.kamera && a.id == b.id));
    }

    #[test]
    fn holen_ueberschreibt_nichts() {
        let a = Aufbau::neu("holen");
        let vorher = stand(&a.sd());
        assert_eq!(a.alles().iter().filter(|b| b.neu()).count(), 4);
        assert_eq!(a.holen(), [true; 4]);
        assert_eq!(a.holen(), [false; 4]);
        assert!(a.alles().len() == 4 && a.alles().iter().all(|b| !b.neu()));
        assert_eq!(stand(&a.sd()), vorher);
        // gleich groß, anderes Bild, andere Zeit: gilt als neu und bekommt eine Nummer
        let k = a.sd().join("PHOTO/PX000001.JPG");
        fs::write(&k, b"neu").unwrap();
        File::options().write(true).open(&k).unwrap().set_modified(SystemTime::UNIX_EPOCH + Duration::from_secs(1_000_000_000)).unwrap();
        assert_eq!(a.alles().iter().filter(|b| b.neu()).map(|b| b.name.as_str()).collect::<Vec<_>>(), ["PX000001.JPG"]);
        assert_eq!(a.alles().len(), 5); // das alte liegt nur noch am PC
        assert_eq!((holen(&k, &a.o()), holen(&k, &a.o())), (Ok(true), Ok(false)));
        let pc = stand(&a.o().bilder);
        assert_eq!((pc.len(), &pc[&a.o().bilder.join("PX000001.JPG")][..], &pc[&a.o().bilder.join("PX000001-2.JPG")][..]), (5, &b"bi\x01"[..], &b"neu"[..]));
        assert!(holen(&a.sd().join("APPS/PIXELOS.APX"), &a.o()).is_err() && holen(&a.sd().join("PHOTO/._PX000000.JPG"), &a.o()).is_err());
        assert_eq!(aufnahmen(None, &a.o()).len(), 5); // ohne Karte bleiben die Bilder am PC sichtbar
    }

    #[test]
    fn update_mit_reserve() {
        let a = Aufbau::neu("update");
        let (sd, mut soll) = (a.sd(), stand(&a.sd()));
        assert_eq!(installieren(&sd, &neu()), Ok(Some("PIXELOS-0.9.8.APX".into())));
        soll.insert(sd.join("APPS/PIXELOS.APX"), neu());
        soll.insert(sd.join("APPS/PIXELOS-0.9.8.APX"), alt());
        assert_eq!(stand(&sd), soll);
        assert_eq!(installieren(&sd, &neu()), Ok(None));
        assert_eq!(installieren(&sd, &rec()), Ok(None));
        let da = Some(pruefen::apx(&neu()));
        assert_eq!(vergleich(da.as_ref(), &pruefen::apx(&alt()).unwrap()), Vergleich::Aelter);
        assert_eq!(vergleich(da.as_ref(), &pruefen::apx(&neu()).unwrap()), Vergleich::Gleich);
        assert_eq!(vergleich(None, &pruefen::apx(&neu()).unwrap()), Vergleich::Unklar);
        // auch Unlesbares wird aufgehoben, und eine fremde Reserve bleibt, wie sie ist
        fs::write(sd.join("APPS/PIXELOS.APX"), b"kaputt").unwrap();
        let r = installieren(&sd, &alt()).unwrap().unwrap();
        assert_eq!(fs::read(sd.join("APPS").join(r)).unwrap(), b"kaputt");
        fs::write(sd.join("APPS/PIXELOS-0.9.8.APX"), b"fremd").unwrap();
        let r = installieren(&sd, &neu()).unwrap().unwrap();
        assert_ne!(r, "PIXELOS-0.9.8.APX");
        assert_eq!((fs::read(sd.join("APPS/PIXELOS-0.9.8.APX")).unwrap(), fs::read(sd.join("APPS").join(r)).unwrap()), (b"fremd".to_vec(), alt()));
        assert!(installieren(&sd, &[7u8; 900]).is_err() && installieren(&a.0.join("weg"), &neu()).is_err());
        assert!(!stand(&sd).keys().any(|p| p.extension().is_some_and(|e| e == "TMP")));
    }

    #[test]
    fn abbruch_laesst_die_alte_datei() {
        let a = Aufbau::neu("abbruch");
        let ziel = a.sd().join("APPS/PIXELOS.APX");
        fs::create_dir(a.sd().join("APPS/PIXELOS.TMP")).unwrap(); // Hilfsdatei lässt sich nicht anlegen
        assert!(installieren(&a.sd(), &neu()).is_err());
        assert_eq!(fs::read(&ziel).unwrap(), alt());
    }

    /// 1.1.2027: PIXELOS.APX war da, aber nicht lesbar, und die App sagte „fehlt“.
    #[test]
    fn unlesbar_ist_nicht_fehlt() {
        let a = Aufbau::neu("unlesbar");
        let ziel = a.sd().join("APPS/PIXELOS.APX");
        fs::remove_file(&ziel).unwrap();
        assert!(lesen(&von(a.sd(), true), false, &mut |_| ()).programme[0].is_none());
        fs::create_dir(&ziel).unwrap(); // ein Ordner lässt sich nicht als Datei lesen
        assert!(matches!(&lesen(&von(a.sd(), true), false, &mut |_| ()).programme[0], Some(Err(t)) if t == UNLESBAR));
        assert_eq!(installieren(&a.sd(), &neu()), Err(UNLESBAR.into()));
        assert!(ziel.is_dir());
    }

    #[test]
    fn backups() {
        let a = Aufbau::neu("backups");
        let mut d = vec![0u8; FLASH];
        d[5000..5008].copy_from_slice(b"iLi9225G");
        fs::write(a.sd().join("BACKUP/PIXI0001.BIN"), &d).unwrap();
        fs::write(a.sd().join("BACKUP/PIXI0002.BIN"), b"halb").unwrap();
        fs::write(a.sd().join("BACKUP/fremd.BIN"), b"halb").unwrap();
        let mut teile = Vec::new();
        let mut k = lesen(&von(a.sd(), true), false, &mut |q| teile.push(q));
        assert!(teile.windows(2).all(|t| t[0] <= t[1]) && teile.last().is_none_or(|q| *q == 1.0), "{teile:?}");
        k.backups = backup_dateien(&a.sd()).into_iter().map(|d| sicherung(d, &mut |_| ())).collect();
        assert_eq!(k.backups.iter().map(|b| b.inhalt).collect::<Vec<_>>(), ["Original", ""]);
        assert!(k.frei > 0 && k.gesamt >= k.frei && k.bytes[..2] == [9, 4]);
        assert_eq!(k.programme[0].as_ref().unwrap().as_ref().unwrap().version, "0.9.8");
        let n = backup_holen(&k.backups[0].ort, &a.o(), &mut |_| ()).unwrap();
        assert!(n.starts_with("PIXI0001-Original-") && fs::read(a.o().backups.join(&n)).unwrap() == d);
        assert_eq!(backups_pc(&a.o())[0].summe, k.backups[0].summe);
        assert!(backup_holen(&k.backups[1].ort, &a.o(), &mut |_| ()).is_err() && backup_holen(&a.sd().join("BACKUP/fremd.BIN"), &a.o(), &mut |_| ()).is_err());
    }

    #[test]
    fn dieses_system() {
        let _ = karten();
        let o = Ordner::finden();
        assert!(o.bilder.is_absolute() && o.backups.is_absolute());
        #[cfg(target_os = "linux")]
        assert_eq!(entkommen("/run/media/a/MEINE\\040KARTE\\"), "/run/media/a/MEINE KARTE\\");
    }
}
