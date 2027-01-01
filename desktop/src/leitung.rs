//! USB-Leitung zum Bootloader der Kamera und das kleine Flash-Programm, das dort im Speicher läuft.
//!
//! Der Zugriff auf das Gerät braucht Systemrechte. Die bekommt nicht die App, sondern nur ein Helfer: dasselbe Programm,
//! mit `--flash-helfer` gestartet, unter Linux über pkexec, unter Windows über die Nachfrage der Benutzerkontensteuerung. Er spricht ausschließlich mit einer Buildwin-Kamera,
//! kennt genau drei Befehle und fasst keine Dateien an.
//! Ablauf und Zahlen nach apxtool (rom_rescue.py, flasher.py) von matu6968, MIT-Lizenz.
use crate::pruefen::Erg;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Geraet {
    /// Kamera läuft mit Original-Firmware
    Original,
    /// Kamera wartet im Bootloader
    Lader,
}

/// Fehler mit `Weg` heißt: Verbindung verloren, neu suchen lohnt sich. `Halt`: Weitermachen wäre falsch.
#[derive(Clone, Debug, PartialEq)]
pub enum Panne {
    Weg(String),
    Halt(String),
}
impl Panne {
    pub fn text(self) -> String {
        match self {
            Panne::Weg(t) | Panne::Halt(t) => t,
        }
    }
}
pub type Flott<T> = Result<T, Panne>;
pub fn weg<T>(t: impl Into<String>) -> Flott<T> {
    Err(Panne::Weg(t.into()))
}
pub fn halt<T>(t: impl Into<String>) -> Flott<T> {
    Err(Panne::Halt(t.into()))
}

pub trait Leitung {
    /// Sucht die Kamera und öffnet sie
    fn suchen(&mut self) -> Flott<Option<Geraet>>;
    /// Ein SCSI-Befehl, entweder mit Daten hin oder mit `lesen` Bytes zurück
    fn befehl(&mut self, cdb: &[u8; 16], hin: &[u8], lesen: usize) -> Flott<Vec<u8>>;
}

// ---------- Befehle des Bootloaders ----------

pub const IN_DEN_LADER: [u8; 16] = [0xda, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255];
const FUNKTION: u32 = 0x0010_2620;
/// Kleiner Speicher im Chip: hier liegt das Flash-Programm, ab STEUER der Auftrag mit Daten
const START: u32 = 0x2000;
const STEUER: u32 = 0x3900;
const ENDE: u32 = 0x3c00;
const KEIN_RUF: u32 = 0xffff_ffff;
pub const STUECK: usize = 512;
const KOPF: usize = 28;
const KENNUNG: u32 = 0x5258_5041;
const OFFEN: u32 = 0xffff_ffff;

/// Speicher im Bootloader lesen oder schreiben, danach auf Wunsch das Programm bei `ruf` starten
pub fn speicher(ort: u32, ruf: u32) -> [u8; 16] {
    let mut c = [0xff; 16];
    c[0] = 0xcb;
    c[1..5].copy_from_slice(&FUNKTION.to_le_bytes());
    c[5..9].copy_from_slice(&ort.to_le_bytes());
    c[9..13].copy_from_slice(&ruf.to_le_bytes());
    c
}

/// Mehr lässt der Helfer nicht durch
fn erlaubt(c: &[u8; 16], hin: usize, lesen: usize) -> bool {
    let z = |i: usize| u32::from_le_bytes([c[i], c[i + 1], c[i + 2], c[i + 3]]);
    match c[0] {
        0xda => *c == IN_DEN_LADER && hin == 0 && lesen == 0,
        0xcb => {
            let (ort, n) = (z(5), hin.max(lesen));
            z(1) == FUNKTION && (hin == 0) != (lesen == 0) && n <= 0x1c00 && ort >= START && ort as usize + n <= ENDE as usize && (z(9) == KEIN_RUF || z(9) == START && ort == STEUER && hin == 0)
        }
        _ => false,
    }
}

// ---------- Flash-Programm ----------

const LESEN: u32 = 1;
const SCHREIBEN: u32 = 2;
const LOESCHEN: u32 = 3;
const ZUSTAND: u32 = 6;
pub const SEITE: usize = 256;
pub const SEKTOR: usize = 4096;
const BAUSTEIN: [u8; 3] = [0x5e, 0x40, 0x15];

/// Verbindung zu einer Kamera, auf der das Flash-Programm läuft
pub struct Kamera<'a> {
    l: &'a mut dyn Leitung,
    nr: u32,
}

impl<'a> Kamera<'a> {
    /// Die Kamera muss im Bootloader sein. Der startet sich nach zwei Sekunden Ruhe neu, darum geht hier alles am Stück.
    pub fn starten(l: &'a mut dyn Leitung, programm: &[u8]) -> Flott<Kamera<'a>> {
        if programm.is_empty() || programm.len() > 0xf00 {
            return halt("Das Flash-Programm im Paket ist unbrauchbar.");
        }
        let mut k = Kamera { l, nr: 0 };
        k.hin(START, programm)?;
        if k.her(START, programm.len())? != programm {
            return weg("Das Flash-Programm kam nicht richtig an.");
        }
        // Der erste Auftrag schaltet auch die Uhr ab, die den Bootloader sonst neu startet
        k.auftrag(ZUSTAND, 0, 32, &[])?;
        // Erst so, wie der Bootloader den Baustein eingestellt hat, sonst mit eigener Einstellung
        for einstellung in [1, 0] {
            let (stand, id) = k.roh(0, einstellung, 0, &[])?;
            if [0, 3].contains(&stand) && id != [0; 3] && id != [0xff; 3] {
                return if id == BAUSTEIN && stand == 0 { Ok(k) } else { halt(format!("In dieser Kamera steckt ein anderer Speicher ({:02x}{:02x}{:02x}). Dafür ist PixelOS nicht gebaut.", id[0], id[1], id[2])) };
            }
        }
        weg("Der Speicher der Kamera antwortet nicht.")
    }

    fn hin(&mut self, ort: u32, d: &[u8]) -> Flott<()> {
        for (i, t) in d.chunks(STUECK).enumerate() {
            self.l.befehl(&speicher(ort + (i * STUECK) as u32, KEIN_RUF), t, 0)?;
        }
        Ok(())
    }
    fn her(&mut self, ort: u32, n: usize) -> Flott<Vec<u8>> {
        self.l.befehl(&speicher(ort, KEIN_RUF), &[], n)
    }

    /// Ergebnis: Stand (0 = gut) und Antwort
    fn roh(&mut self, was: u32, ort: u32, n: usize, d: &[u8]) -> Flott<(u32, Vec<u8>)> {
        self.nr = self.nr.wrapping_add(1);
        let mut a = Vec::with_capacity(KOPF + d.len());
        for z in [KENNUNG, self.nr, was, ort, n as u32, OFFEN, 0] {
            a.extend(z.to_le_bytes());
        }
        a.extend(d);
        self.hin(STEUER, &a)?;
        if [SCHREIBEN, LOESCHEN].contains(&was) && self.her(STEUER, a.len())? != a {
            return weg("Ein Auftrag kam nicht richtig an.");
        }
        self.l.befehl(&speicher(STEUER, START), &[], KOPF)?;
        let mut r = self.her(STEUER, KOPF + if was == 0 { 3 } else { n })?;
        if r.len() < KOPF || r[..20] != a[..20] {
            return weg("Die Antwort der Kamera passt nicht zum Auftrag.");
        }
        let stand = u32::from_le_bytes([r[20], r[21], r[22], r[23]]);
        Ok((stand, r.split_off(KOPF)))
    }
    fn auftrag(&mut self, was: u32, ort: u32, n: usize, d: &[u8]) -> Flott<Vec<u8>> {
        match self.roh(was, ort, n, d)? {
            (0, r) => Ok(r),
            (OFFEN, _) => weg("Das Flash-Programm antwortet nicht."),
            (s, _) => weg(format!("Die Kamera meldet Fehler {s}.")),
        }
    }

    pub fn lesen(&mut self, ab: usize, n: usize, melden: &mut dyn FnMut(usize)) -> Flott<Vec<u8>> {
        let mut aus = Vec::with_capacity(n);
        while aus.len() < n {
            let s = STUECK.min(n - aus.len());
            aus.extend(self.auftrag(LESEN, (ab + aus.len()) as u32, s, &[])?);
            if aus.len() % (16 * SEKTOR) == 0 {
                melden(aus.len());
            }
        }
        Ok(aus)
    }
    pub fn loeschen(&mut self, sektor: usize) -> Flott<()> {
        debug_assert!(sektor.is_multiple_of(SEKTOR));
        self.auftrag(LOESCHEN, sektor as u32, 0, &[]).map(drop)
    }
    /// Löscht einen Sektor, schreibt ihn neu und liest ihn zurück. Von hinten nach vorn: Im ersten Sektor steht vorn die
    /// Startkennung, und die darf erst da sein, wenn alles dahinter stimmt.
    pub fn sektor(&mut self, ab: usize, d: &[u8]) -> Flott<()> {
        for _ in 0..3 {
            self.loeschen(ab)?;
            for (i, s) in d.chunks(SEITE).enumerate().rev() {
                if s.iter().any(|&b| b != 0xff) {
                    self.auftrag(SCHREIBEN, (ab + i * SEITE) as u32, s.len(), s)?;
                }
            }
            if self.lesen(ab, d.len(), &mut |_| {})? == d {
                return Ok(());
            }
        }
        halt(format!("Der Speicher nimmt die Daten bei {ab:#08x} nicht an. Vielleicht ist der Akku zu leer oder der Speicher kaputt."))
    }
}

// ---------- Helfer mit Systemrechten ----------

const GRUSS: &[u8] = b"PXHELFER1";

/// Was steckt gerade am USB? Geht ohne Systemrechte.
#[cfg(target_os = "linux")]
pub fn gesehen() -> Vec<(String, Geraet)> {
    let lies = |o: &std::path::Path, n: &str| std::fs::read_to_string(o.join("device").join(n)).unwrap_or_default();
    let mut l: Vec<_> = ["/sys/class/scsi_generic", "/sys/class/block"]
        .iter()
        .flat_map(|o| std::fs::read_dir(o).into_iter().flatten().flatten())
        .filter_map(|e| Some((e.file_name().into_string().ok()?, art(&lies(&e.path(), "vendor"), &lies(&e.path(), "model"))?)))
        .collect();
    // sg0 und sda sind dieselbe Kamera, zum Reden braucht es sg
    if l.iter().any(|g| g.0.starts_with("sg")) {
        l.retain(|g| g.0.starts_with("sg"));
    }
    l
}
#[cfg(windows)]
pub fn gesehen() -> Vec<(String, Geraet)> {
    crate::fenster::usb_platten().into_iter().filter_map(|(pfad, h, m)| Some((pfad, art(&h, &m)?))).collect()
}
#[cfg(not(any(target_os = "linux", windows)))]
pub fn gesehen() -> Vec<(String, Geraet)> {
    Vec::new()
}

pub fn art(hersteller: &str, modell: &str) -> Option<Geraet> {
    let n = |s: &str| s.chars().filter(|c| c.is_ascii_alphanumeric()).collect::<String>().to_lowercase();
    match (n(hersteller).as_str(), n(modell).as_str()) {
        ("buildwin", "mediaplayer") => Some(Geraet::Original),
        ("buildwin", "video050loader") => Some(Geraet::Lader),
        _ => None,
    }
}

/// Verbindung zum Helfer. Beim Starten fragt das System, ob das in Ordnung ist.
pub struct Helfer {
    kind: Option<std::process::Child>,
    ein: Box<dyn std::io::Write>,
    aus: Box<dyn std::io::Read>,
}

impl Helfer {
    #[cfg(windows)]
    pub fn starten() -> Erg<Helfer> {
        let ich = std::env::current_exe().map_err(|e| e.to_string())?;
        let rohr = crate::fenster::helfer_starten(&ich)?;
        let ein = rohr.try_clone().map_err(|e| e.to_string())?;
        Helfer { kind: None, ein: Box::new(ein), aus: Box::new(rohr) }.begruessen()
    }
    #[cfg(not(windows))]
    pub fn starten() -> Erg<Helfer> {
        use std::process::{Command, Stdio};
        if !cfg!(target_os = "linux") {
            return Err("Flashen geht nur unter Linux und Windows.".into());
        }
        let ich = std::env::current_exe().map_err(|e| e.to_string())?;
        let mut c = Command::new("pkexec");
        c.arg(&ich).arg("--flash-helfer");
        // Für Versuche: ein nachgebauter Helfer mit nachgemachter Kamera
        #[cfg(debug_assertions)]
        if let Some(h) = std::env::var_os("PIXELOS_FLASH_HELFER") {
            c = Command::new("sh");
            c.arg("-c").arg(h);
        }
        let mut kind = c.stdin(Stdio::piped()).stdout(Stdio::piped()).stderr(Stdio::inherit()).spawn().map_err(|_| "Das Programm „pkexec“ fehlt. Ohne kommt die App nicht an die Kamera.".to_string())?;
        let (Some(ein), Some(aus)) = (kind.stdin.take(), kind.stdout.take()) else { return Err("Der Helfer ließ sich nicht starten.".into()) };
        Helfer { kind: Some(kind), ein: Box::new(ein), aus: Box::new(std::io::BufReader::new(aus)) }.begruessen()
    }
    fn begruessen(mut self) -> Erg<Helfer> {
        let mut g = [0; GRUSS.len()];
        match self.aus.read_exact(&mut g) {
            Ok(()) if g == GRUSS => Ok(self),
            _ => Err("Ohne deine Erlaubnis kommt die App nicht an die Kamera. Es wurde nichts verändert.".into()),
        }
    }
    fn frage(&mut self, f: &[u8]) -> Flott<Vec<u8>> {
        let mut lauf = || -> std::io::Result<(u8, Vec<u8>)> {
            self.ein.write_all(f)?;
            self.ein.flush()?;
            let mut k = [0; 5];
            self.aus.read_exact(&mut k)?;
            let mut d = vec![0; (u32::from_le_bytes([k[1], k[2], k[3], k[4]]) as usize).min(1 << 20)];
            self.aus.read_exact(&mut d)?;
            Ok((k[0], d))
        };
        match lauf() {
            Ok((0, d)) => Ok(d),
            Ok((_, d)) => weg(String::from_utf8_lossy(&d)),
            Err(_) => halt("Der Helfer für die Kamera ist abgestürzt."),
        }
    }
}
impl Drop for Helfer {
    fn drop(&mut self) {
        // Ein Prozess mit Systemrechten lässt sich nicht von hier beenden. Er geht selbst, sobald ihm keiner mehr zuhört.
        let _ = std::io::Write::write_all(&mut self.ein, b"E");
        let _ = std::io::Write::flush(&mut self.ein);
        if let Some(k) = &mut self.kind {
            let _ = k.wait();
        }
    }
}
impl Leitung for Helfer {
    fn suchen(&mut self) -> Flott<Option<Geraet>> {
        match self.frage(b"S")?.first() {
            Some(1) => Ok(Some(Geraet::Original)),
            Some(2) => Ok(Some(Geraet::Lader)),
            Some(3) => halt("Es stecken mehrere Kameras. Bitte nur eine anstecken."),
            _ => Ok(None),
        }
    }
    fn befehl(&mut self, cdb: &[u8; 16], hin: &[u8], lesen: usize) -> Flott<Vec<u8>> {
        let mut f = vec![b'B'];
        f.extend(cdb);
        f.extend((hin.len() as u32).to_le_bytes());
        f.extend((lesen as u32).to_le_bytes());
        f.extend(hin);
        let d = self.frage(&f)?;
        if d.len() == lesen { Ok(d) } else { weg("Die Kamera hat zu wenig geschickt.") }
    }
}

/// Der Helfer selbst. Unter Linux redet er über Ein- und Ausgabe, unter Windows über das Rohr, das die App ihm nennt.
#[cfg(target_os = "linux")]
pub fn helfer() {
    if !std::path::Path::new("/sys/class/scsi_generic").exists() {
        let _ = std::process::Command::new("/usr/bin/modprobe").arg("sg").stdin(std::process::Stdio::null()).stdout(std::process::Stdio::null()).status();
    }
    bedienen(&mut std::io::stdin().lock(), &mut std::io::stdout().lock());
}
#[cfg(windows)]
pub fn helfer() {
    let Some(rohr) = std::env::args().nth(2).and_then(|n| crate::fenster::rohr_zur_app(&n)) else { return };
    if let Ok(mut ein) = rohr.try_clone() {
        bedienen(&mut ein, &mut &rohr);
    }
}
#[cfg(not(any(target_os = "linux", windows)))]
pub fn helfer() {}

/// Liest Aufträge, bis die App weg ist
#[cfg(any(target_os = "linux", windows))]
pub fn bedienen(ein: &mut dyn std::io::Read, aus: &mut dyn std::io::Write) {
    let mut offen: Option<draht::Draht> = None;
    if aus.write_all(GRUSS).and_then(|()| aus.flush()).is_err() {
        return;
    }
    let mut was = [0u8; 1];
    while ein.read_exact(&mut was).is_ok() {
        let erg = match was[0] {
            b'S' => finden(&mut offen),
            b'B' => {
                let mut k = [0u8; 24];
                if ein.read_exact(&mut k).is_err() {
                    return;
                }
                let z = |i: usize| u32::from_le_bytes([k[i], k[i + 1], k[i + 2], k[i + 3]]) as usize;
                let (n, lesen) = (z(16), z(20));
                if n > 0x1c00 || lesen > 0x1c00 {
                    return;
                }
                let mut hin = vec![0; n];
                if ein.read_exact(&mut hin).is_err() {
                    return;
                }
                let mut cdb = [0; 16];
                cdb.copy_from_slice(&k[..16]);
                match &offen {
                    _ if !erlaubt(&cdb, n, lesen) => Err("Diesen Befehl lässt der Helfer nicht zu.".to_string()),
                    Some(f) => draht::befehl(f, &cdb, &hin, lesen),
                    None => Err("Keine Kamera offen.".into()),
                }
            }
            _ => return,
        };
        let (stand, d) = match erg {
            Ok(d) => (0u8, d),
            Err(e) => (1, e.into_bytes()),
        };
        let mut r = vec![stand];
        r.extend((d.len() as u32).to_le_bytes());
        r.extend(d);
        if aus.write_all(&r).and_then(|()| aus.flush()).is_err() {
            return;
        }
    }
}
/// Öffnet die Kamera, wenn genau eine da ist
#[cfg(any(target_os = "linux", windows))]
fn finden(offen: &mut Option<draht::Draht>) -> Result<Vec<u8>, String> {
    *offen = None;
    let mut da = gesehen();
    da.retain(|g| draht::passt(&g.0));
    match da.as_slice() {
        [] => Ok(vec![0]),
        [(name, _)] => {
            let f = draht::oeffnen(name)?;
            // Nicht dem System glauben, sondern die Kamera selbst fragen
            let i = draht::befehl(&f, &[0x12, 0, 0, 0, 36, 0], &[], 36)?;
            let t = |r: std::ops::Range<usize>| String::from_utf8_lossy(&i[r]).into_owned();
            let g = art(&t(8..16), &t(16..32)).ok_or("Das ist keine Kamera, die ich kenne.")?;
            *offen = Some(f);
            Ok(vec![if g == Geraet::Original { 1 } else { 2 }])
        }
        _ => Ok(vec![3]),
    }
}

#[cfg(windows)]
use crate::fenster::draht;
#[cfg(target_os = "linux")]
mod draht {
    use std::fs::File;
    use std::os::fd::AsRawFd;
    pub type Draht = File;

    pub fn passt(name: &str) -> bool {
        name.starts_with("sg")
    }
    pub fn oeffnen(name: &str) -> Result<Draht, String> {
        File::options().read(true).write(true).open(format!("/dev/{name}")).map_err(|e| format!("Die Kamera ließ sich nicht öffnen ({e})."))
    }

    /// struct sg_io_hdr aus <scsi/sg.h>
    #[repr(C)]
    struct Kopf {
        kennung: i32,
        richtung: i32,
        befehl_len: u8,
        fehler_max: u8,
        iovec: u16,
        daten_len: u32,
        daten: *mut u8,
        befehl: *const u8,
        fehler: *mut u8,
        zeit: u32,
        flags: u32,
        nummer: i32,
        eigen: *mut u8,
        status: u8,
        masked_status: u8,
        msg_status: u8,
        fehler_len: u8,
        host: u16,
        treiber: u16,
        rest: i32,
        dauer: u32,
        info: u32,
    }
    const SG_IO: libc::c_ulong = 0x2285;

    pub fn befehl(f: &File, cdb: &[u8], hin: &[u8], lesen: usize) -> Result<Vec<u8>, String> {
        // Beide Puffer leben bis nach dem Aufruf, der Kernel schreibt höchstens daten_len Bytes
        let mut d = if lesen > 0 { vec![0u8; lesen] } else { hin.to_vec() };
        let mut fehler = [0u8; 32];
        let mut k: Kopf = unsafe { std::mem::zeroed() };
        k.kennung = b'S' as i32;
        k.richtung = if lesen > 0 { -3 } else if hin.is_empty() { -1 } else { -2 };
        (k.befehl_len, k.befehl) = (cdb.len() as u8, cdb.as_ptr());
        (k.fehler_max, k.fehler) = (32, fehler.as_mut_ptr());
        if !d.is_empty() {
            (k.daten_len, k.daten) = (d.len() as u32, d.as_mut_ptr());
        }
        k.zeit = 5000;
        if unsafe { libc::ioctl(f.as_raw_fd(), SG_IO as _, &mut k as *mut Kopf) } < 0 {
            return Err(format!("Die Kamera antwortet nicht ({}).", std::io::Error::last_os_error()));
        }
        if k.info & 1 != 0 || k.rest != 0 {
            return Err(format!("Übertragung gestört ({:02x}/{:02x}/{:02x}, Rest {}).", k.status, k.host, k.treiber, k.rest));
        }
        if lesen == 0 {
            d.clear();
        }
        Ok(d)
    }

    #[cfg(test)]
    #[test]
    fn kopf_wie_im_kernel() {
        // 88 Bytes auf 64 Bit, wie sizeof(struct sg_io_hdr)
        if cfg!(target_pointer_width = "64") {
            assert_eq!(std::mem::size_of::<Kopf>(), 88);
            assert_eq!(std::mem::offset_of!(Kopf, daten), 16);
            assert_eq!(std::mem::offset_of!(Kopf, info), 80);
        }
    }
}

#[cfg(test)]
pub mod tests {
    use super::*;

    /// Nachgemachte Kamera: Bootloader und Flash-Programm, mit einem Baustein, der sich wie echter Flash verhält
    pub struct Nachbau {
        pub flash: Vec<u8>,
        pub art: Option<Geraet>,
        pub id: [u8; 3],
        ram: Vec<u8>,
        /// Nach so vielen Lösch- und Schreibvorgängen reißt die Verbindung ab, mitten im Vorgang
        pub schnitt: Option<usize>,
        /// so oft findet die Suche danach nichts
        pub fort: usize,
        pub geschrieben: Vec<usize>,
        /// Diese Bytes nimmt der Baustein nie an
        pub kaputt: Option<usize>,
    }
    impl Nachbau {
        pub fn neu(flash: Vec<u8>, art: Geraet) -> Nachbau {
            Nachbau { flash, art: Some(art), id: BAUSTEIN, ram: vec![0; 0x4000], schnitt: None, fort: 0, geschrieben: Vec::new(), kaputt: None }
        }
        fn programm(&mut self) -> bool {
            let s = STEUER as usize;
            let z = |r: &[u8], i: usize| u32::from_le_bytes(r[s + i..s + i + 4].try_into().unwrap()) as usize;
            let (kenn, was, ort, n) = (z(&self.ram, 0), z(&self.ram, 8), z(&self.ram, 12), z(&self.ram, 16));
            assert_eq!(kenn, KENNUNG as usize);
            assert!(n <= STUECK && self.ram[START as usize] != 0, "Programm fehlt");
            let mut stand = 0u32;
            if [2, 3].contains(&was) {
                if self.schnitt == Some(0) {
                    // Strom oder Kabel weg: nur halb gelöscht oder halb geschrieben
                    self.schnitt = None;
                    if was == 3 {
                        self.flash[ort..ort + SEKTOR / 2].fill(0xff);
                    } else {
                        (0..n / 2).for_each(|i| self.flash[ort + i] &= self.ram[s + KOPF + i]);
                    }
                    self.fort = 3;
                    return false;
                }
                self.schnitt = self.schnitt.map(|n| n - 1);
            }
            match was {
                0 => self.ram[s + KOPF..s + KOPF + 3].copy_from_slice(&self.id),
                1 => self.ram[s + KOPF..s + KOPF + n].copy_from_slice(&self.flash[ort..ort + n]),
                2 if n > 0 && n <= 256 - ort % 256 => (0..n).for_each(|i| self.flash[ort + i] &= self.ram[s + KOPF + i]),
                3 if ort % SEKTOR == 0 && n == 0 => {
                    self.flash[ort..ort + SEKTOR].fill(0xff);
                    self.geschrieben.push(ort);
                }
                6 => {}
                _ => stand = 1,
            }
            if let Some(k) = self.kaputt {
                self.flash[k] = 0x12;
            }
            self.ram[s + 20..s + 24].copy_from_slice(&stand.to_le_bytes());
            true
        }
    }
    impl Leitung for Nachbau {
        fn suchen(&mut self) -> Flott<Option<Geraet>> {
            if self.fort > 0 {
                self.fort -= 1;
                self.ram.fill(0);
                return Ok(None);
            }
            Ok(self.art)
        }
        fn befehl(&mut self, c: &[u8; 16], hin: &[u8], lesen: usize) -> Flott<Vec<u8>> {
            assert!(erlaubt(c, hin.len(), lesen), "{c:x?} {} {lesen}", hin.len());
            if self.fort > 0 {
                return weg("ab");
            }
            if c[0] == 0xda {
                assert_eq!(self.art, Some(Geraet::Original));
                self.art = Some(Geraet::Lader);
                self.fort = 2;
                return Ok(vec![]);
            }
            assert_eq!(self.art, Some(Geraet::Lader));
            let ort = u32::from_le_bytes(c[5..9].try_into().unwrap()) as usize;
            self.ram[ort..ort + hin.len()].copy_from_slice(hin);
            if c[9..13] != [0xff; 4] && !self.programm() {
                return weg("ab");
            }
            Ok(self.ram[ort..ort + lesen].to_vec())
        }
    }

    #[test]
    fn helfer_laesst_nur_das_noetige_durch() {
        let ok = |c, h, l| erlaubt(&c, h, l);
        assert!(ok(IN_DEN_LADER, 0, 0) && ok(speicher(0x2000, KEIN_RUF), 512, 0) && ok(speicher(0x3900, 0x2000), 0, 28));
        assert!(!ok(IN_DEN_LADER, 4, 0));
        assert!(!ok(speicher(0x1fff, KEIN_RUF), 4, 0) && !ok(speicher(0x3bff, KEIN_RUF), 4, 0) && !ok(speicher(0x0200_0000, KEIN_RUF), 4, 0));
        assert!(!ok(speicher(0x3900, 0x2004), 0, 28) && !ok(speicher(0x2000, 0x2000), 0, 28) && !ok(speicher(0x2000, KEIN_RUF), 4, 4));
        let mut fremd = speicher(0x2000, KEIN_RUF);
        fremd[1] ^= 1;
        assert!(!ok(fremd, 4, 0));
        assert!(!ok([0x2a; 16], 512, 0) && !ok([0x04; 16], 0, 0)); // WRITE, FORMAT
    }

    #[test]
    fn kameras_erkennen() {
        assert_eq!(art("Buildwin", "Media-Player    "), Some(Geraet::Original));
        assert_eq!(art("BuildWin", "Video050Loader"), Some(Geraet::Lader));
        assert_eq!((art("AppoTech", "JT5295 SDK Disk"), art("SanDisk", "Media-Player"), art("", "")), (None, None, None));
    }

    #[test]
    fn lesen_und_schreiben() {
        let mut n = Nachbau::neu((0..crate::pruefen::FLASH).map(|i| (i * 7 + i / 999) as u8).collect(), Geraet::Lader);
        let vorher = n.flash.clone();
        let neu: Vec<u8> = (0..SEKTOR).map(|i| if i / 256 == 3 { 0xff } else { (i * 3) as u8 }).collect();
        {
            let mut k = Kamera::starten(&mut n, &[1; 3000]).unwrap();
            assert!(k.lesen(0, vorher.len(), &mut |_| {}).unwrap() == vorher);
            k.sektor(0x5000, &neu).unwrap();
        }
        assert!(n.flash[0x5000..0x6000] == neu && n.flash[..0x5000] == vorher[..0x5000] && n.flash[0x6000..] == vorher[0x6000..]);
        n.kaputt = Some(0x5010);
        assert!(matches!(Kamera::starten(&mut n, &[1; 3000]).unwrap().sektor(0x5000, &neu), Err(Panne::Halt(_))));
        n.id = [0xef, 0x40, 0x16];
        assert!(matches!(Kamera::starten(&mut n, &[1; 3000]), Err(Panne::Halt(t)) if t.contains("ef4016")));
    }
}
