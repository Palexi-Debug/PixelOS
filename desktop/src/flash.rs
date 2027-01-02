//! Eine Kamera mit Original-Firmware auf PixelOS umstellen und wieder zurück (Beta, Linux und Windows).
//!
//! Reihenfolge: Speicher zweimal lesen und vergleichen, Backup sichern, Abbild aus genau diesem Backup bauen, fragen,
//! dann erst schreiben. Der Startbereich wird zuerst gelöscht und als Letztes geschrieben: Bricht es mittendrin ab,
//! findet der Bootloader im Chip nichts zum Starten und wartet am USB, statt etwas Halbes zu starten.
use crate::leitung::{Flott, Geraet, IN_DEN_LADER, Kamera, Leitung, Panne, SEKTOR, halt};
use crate::pruefen::{self, Art, Erg, FLASH};
use sha2::{Digest, Sha256};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{Receiver, Sender, channel};
use std::sync::Arc;
use std::time::{Duration, Instant};

// Einteilung wie genesis/lifeboat/slot.h, src/settings.h und tools/flash_image.py
const OS: usize = 0x0a_c000;
const EINST: usize = 0x0f_f000;
const REC: usize = 0x1a_0000;
const REC_ENDE: usize = 0x1f_0000;
/// Startcode des Herstellers: stellt Takt und Speicher dieser Platine ein und bleibt erhalten
const VORSPANN: usize = 0x2200;
const VORSPANN_SUMME: &str = "67d86cda9d16c86a9fba418cfd984b0369bdbf860864fae617bd1e9f5e24464c";
/// Original-Firmware unserer Kamera bis zu den gespeicherten Bildern. Die Vergleichskamera des SDK hat genau dieselbe.
const FIRMWARE_ENDE: usize = 0x1b_9000;
const LADEORT: u32 = 0x0218_0000;

fn hex(d: &[u8]) -> String {
    Sha256::digest(d).iter().map(|b| format!("{b:02x}")).collect()
}

// ---------- Paket ----------

/// Alles, was auf die Kamera kommt, gebaut mit genesis/tools/flash_paket.py
#[derive(Clone)]
pub struct Paket {
    pub version: String,
    pub pixelos: String,
    pub recovery: String,
    start: u32,
    flasher: Vec<u8>,
    kern: Vec<u8>,
    os: Vec<u8>,
    rec: Vec<u8>,
}

impl Paket {
    pub fn lesen(d: &[u8]) -> Erg<Paket> {
        let kaputt = || "Das Flash-Paket ist beschädigt.".to_string();
        if d.len() < 64 || &d[..8] != b"PXFLASH1" {
            return Err("Das ist kein Flash-Paket.".into());
        }
        let (rest, summe) = d.split_at(d.len() - 32);
        if Sha256::digest(rest)[..] != *summe {
            return Err(kaputt());
        }
        let z = |i: usize| rest.get(i..i + 4).map(|b| u32::from_le_bytes([b[0], b[1], b[2], b[3]])).ok_or_else(kaputt);
        let (start, n) = (z(24)?, z(28)? as usize);
        if n > 8 {
            return Err(kaputt());
        }
        let mut ab = 32 + n * 16;
        let mut teile = std::collections::HashMap::new();
        for i in 0..n {
            let e = 32 + i * 16;
            let (laenge, crc) = (z(e + 8)? as usize, z(e + 12)?);
            let t = rest.get(ab..ab.saturating_add(laenge)).filter(|t| crc32fast::hash(t) == crc).ok_or_else(kaputt)?;
            teile.insert(String::from_utf8_lossy(&rest[e..e + 8]).trim_end_matches('\0').to_string(), t.to_vec());
            ab += laenge;
        }
        let mut teil = |n: &str| teile.remove(n).ok_or_else(kaputt);
        let p = Paket {
            version: String::from_utf8_lossy(&rest[8..24]).trim_end_matches('\0').into(),
            start,
            flasher: teil("FLASHER")?,
            kern: teil("KERN")?,
            os: teil("PIXELOS")?,
            rec: teil("RECOVERY")?,
            pixelos: String::new(),
            recovery: String::new(),
        };
        let (os, rec) = (pruefen::apx(&p.os)?, pruefen::apx(&p.rec)?);
        let start_ok = start.is_multiple_of(4) && start.checked_sub(LADEORT).is_some_and(|s| (s as usize) < p.kern.len());
        if os.art != Art::PixelOs || rec.art != Art::Recovery || !start_ok || p.kern.is_empty() || !p.kern.len().is_multiple_of(512) || VORSPANN + p.kern.len() > OS || p.os.len() > EINST - OS - SEKTOR || p.rec.len() > REC_ENDE - REC - SEKTOR {
            return Err(kaputt());
        }
        Ok(Paket { pixelos: os.version, recovery: rec.version, ..p })
    }

    /// Sucht neben dem Programm und in den Einstellungen nach dem neuesten Paket
    pub fn finden() -> Option<(PathBuf, Paket)> {
        let orte = crate::optionen::neben();
        let mut l: Vec<_> = orte.iter().flat_map(|o| std::fs::read_dir(o).into_iter().flatten().flatten()).map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("pxf"))).filter_map(|p| laden(&p).ok().map(|k| (p, k))).collect();
        l.sort_by_key(|(_, k)| pruefen::zahlen(&k.version));
        l.pop()
    }
}
pub fn laden(p: &Path) -> Erg<Paket> {
    match std::fs::metadata(p) {
        Ok(m) if m.len() <= 4 << 20 => Paket::lesen(&std::fs::read(p).map_err(|e| e.to_string())?),
        Ok(_) => Err("Das ist kein Flash-Paket.".into()),
        Err(e) => Err(e.to_string()),
    }
}

// ---------- Abbild ----------

/// Was steckt in der Kamera?
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Inhalt {
    /// Original. false: andere Version als bei unserer Kamera
    Original(bool),
    PixelOs,
    /// Startbereich fehlt: abgebrochen
    Halb,
    Fremd,
}

/// Hat der Speicher vorn eine gültige Startkennung?
fn startet(d: &[u8]) -> bool {
    d[2..4] == [2, 0] && &d[4..8] == b"BLDR" && d[510..512] == [0x55, 0xaa]
}
/// Der zweite Sektor gehört zum Startcode des Herstellers. PixelOS lässt ihn, wie er ist, deshalb steht er auch in einer
/// Kamera, bei der das Flashen abgebrochen wurde. Daran ist unser Kameratyp immer zu erkennen.
const TYP_SUMME: &str = "99128cb5bcdaebe0bf20af178df22f001ade79b6863da0a85b4e2dcffaa53d47";

/// Darf dieser Vorgang auf eine Kamera mit diesem Inhalt schreiben?
fn darf(ziel: &Ziel, was: Inhalt) -> Erg<()> {
    match (ziel, was) {
        (_, Inhalt::Fremd) => Err("Das ist nicht unser Kameratyp. Ich schreibe hier nichts, sie könnte danach nicht mehr starten. Es wurde nichts verändert.".into()),
        (Ziel::PixelOs, Inhalt::PixelOs) => Err("Auf dieser Kamera ist schon PixelOS. Neue Versionen kommen über die Seite „Update“.".into()),
        (Ziel::PixelOs, Inhalt::Halb) => Err("Auf dieser Kamera wurde schon einmal ein Flashen abgebrochen. Nimm „Zurück auf Original“ mit ihrem Backup.".into()),
        _ => Ok(()),
    }
}

pub fn inhalt(d: &[u8]) -> Inhalt {
    if d.len() != FLASH {
        return Inhalt::Fremd;
    }
    // Erst der Kameratyp, dann alles andere. Sonst sähe eine fremde Kamera mit anderem Startcode aus wie eine halb beschriebene.
    if hex(&d[SEKTOR..2 * SEKTOR]) != TYP_SUMME {
        return Inhalt::Fremd;
    }
    if !startet(d) {
        return Inhalt::Halb;
    }
    match pruefen::backup(d) {
        Ok("PixelOS") => Inhalt::PixelOs,
        Ok("Original") if hex(&d[..VORSPANN]) == VORSPANN_SUMME => Inhalt::Original(hex(&d[..FIRMWARE_ENDE]) == FIRMWARE_SUMME),
        _ => Inhalt::Fremd,
    }
}
const FIRMWARE_SUMME: &str = "8012950d08912ef76b8a2002fe2fc574e5137d6e4b64cc4eb915a7fa699f6bac";

/// Abbild mit PixelOS aus dem Backup dieser Kamera, Byte für Byte wie tools/spi_image.py und tools/flash_image.py
pub fn abbild(original: &[u8], p: &Paket) -> Erg<Vec<u8>> {
    if !matches!(inhalt(original), Inhalt::Original(_)) {
        return Err("Das Backup enthält keine Original-Firmware, auf der ich aufbauen kann.".into());
    }
    let mut b = original.to_vec();
    let mut setzen = |ab: usize, d: &[u8]| b[ab..ab + d.len()].copy_from_slice(d);
    setzen(VORSPANN, &p.kern);
    setzen(0x20, &LADEORT.to_le_bytes());
    setzen(0x28, &((p.kern.len() / 512) as u32).to_le_bytes());
    // Der Startcode springt danach in unseren Kern statt in die Original-Firmware (l.movhi, l.ori)
    setzen(0x528, &(0x1840_0000 | (p.start >> 16)).to_le_bytes());
    setzen(0x52c, &(0xa842_0000 | (p.start & 0xffff)).to_le_bytes());
    setzen(OS, &vec![0xff; REC_ENDE - OS]);
    for (ab, marke, d, text) in [(OS, b"PXO1", &p.os, p.pixelos.as_str()), (REC, b"PXR1", &p.rec, "")] {
        let mut k = [0u8; 24];
        k[..4].copy_from_slice(marke);
        k[4..8].copy_from_slice(&(d.len() as u32).to_le_bytes());
        k[8..12].copy_from_slice(&crc32fast::hash(d).to_le_bytes());
        k[12..12 + text.len().min(12)].copy_from_slice(&text.as_bytes()[..text.len().min(12)]);
        setzen(ab, &k);
        setzen(ab + SEKTOR, d);
    }
    Ok(b)
}

// ---------- Ablauf ----------

#[derive(Clone, Debug, PartialEq)]
pub enum Schritt {
    Suchen,
    /// Lesen: Durchgang 1 oder 2, Anteil
    Lesen(u8, f32),
    Schreiben(usize, usize),
    Nachlesen(f32),
    /// Verbindung verloren und warum. Die App wartet und macht dann weiter.
    Warten(String),
}

/// Schreibt mit, was beim Flashen schiefging, damit man später den Grund findet. Steht neben der App, sonst in ihrem Ordner.
fn merke(text: &str) {
    use std::io::Write;
    static ZULETZT: std::sync::Mutex<String> = std::sync::Mutex::new(String::new());
    let Ok(mut z) = ZULETZT.lock() else { return };
    if cfg!(test) || *z == text {
        return; // dieselbe Meldung nicht hundertmal
    }
    *z = text.into();
    for o in crate::optionen::neben() {
        let f = std::fs::OpenOptions::new().create(true).append(true).open(o.join("flash-protokoll.txt"));
        if f.is_ok_and(|mut f| writeln!(f, "{} {text}\r", chrono::Local::now().format("%H:%M:%S%.3f")).is_ok()) {
            return;
        }
    }
}

struct Lauf<'a> {
    l: &'a mut dyn Leitung,
    flasher: &'a [u8],
    melden: &'a dyn Fn(Schritt),
    stopp: &'a AtomicBool,
    geduld: Duration,
    pause: Duration,
}

impl Lauf<'_> {
    /// Wartet auf die Kamera im Bootloader. Läuft noch die Original-Firmware, schickt sie dorthin.
    fn lader(&mut self) -> Flott<()> {
        let ende = Instant::now() + self.geduld;
        let mut geschickt = false;
        loop {
            match self.l.suchen() {
                Ok(Some(Geraet::Lader)) => return Ok(()),
                Ok(Some(Geraet::Original)) if !geschickt => {
                    geschickt = self.l.befehl(&IN_DEN_LADER, &[], 0).is_ok();
                }
                Err(Panne::Halt(t)) => return halt(t),
                Err(Panne::Weg(t)) => merke(&format!("Beim Suchen: {t}")),
                Ok(_) => {}
            }
            if self.stopp.load(Ordering::Relaxed) {
                return halt("Abgebrochen.");
            }
            if Instant::now() > ende {
                return halt("Ich finde die Kamera nicht.");
            }
            std::thread::sleep(self.pause);
        }
    }

    /// Führt `was` mit laufendem Flash-Programm aus und fängt nach einer Störung von vorn an
    fn mit<T>(&mut self, was: &mut dyn FnMut(&mut Kamera, &dyn Fn(Schritt)) -> Flott<T>) -> Flott<T> {
        let mut gestoert = 0;
        loop {
            self.lader()?;
            let r = Kamera::starten(self.l, self.flasher).and_then(|mut k| was(&mut k, self.melden));
            match r {
                Err(Panne::Weg(t)) => {
                    gestoert += 1;
                    merke(&format!("Abbruch {gestoert}: {t}"));
                    if gestoert > 40 {
                        return halt(format!("Die Verbindung bricht immer wieder ab. {t}"));
                    }
                    (self.melden)(Schritt::Warten(t));
                    std::thread::sleep(self.pause * 10); // der Bootloader meldet sich erst ab und dann neu an
                }
                r => return r,
            }
        }
    }

    /// Zweimal lesen, nur gleiche Ergebnisse zählen
    fn lesen(&mut self) -> Flott<Vec<u8>> {
        (self.melden)(Schritt::Suchen);
        self.mit(&mut |k, melden| {
            let mut mal = |n: u8| k.lesen(0, FLASH, &mut |i| melden(Schritt::Lesen(n, i as f32 / FLASH as f32)));
            let (a, b) = (mal(1)?, mal(2)?);
            if a == b { Ok(a) } else { halt("Zweimal gelesen, zweimal etwas anderes. So ist kein sicheres Backup möglich. Es wurde nichts verändert.") }
        })
    }

    /// Bringt die Kamera von `alt` nach `neu`. Darf jederzeit abbrechen und neu anfangen.
    /// `begonnen` wird erst wahr, wenn wirklich gelöscht oder geschrieben wird.
    fn schreiben(&mut self, alt: &[u8], neu: &[u8], begonnen: &mut bool) -> Flott<()> {
        if alt.len() != FLASH || neu.len() != FLASH || !startet(neu) {
            return halt("Das Abbild ist unbrauchbar. Es wurde nichts verändert.");
        }
        self.mit(&mut |k, melden| {
            let ist = k.lesen(0, FLASH, &mut |i| melden(Schritt::Lesen(1, i as f32 / FLASH as f32)))?;
            let teil = |d: &[u8], i: usize| d[i * SEKTOR..(i + 1) * SEKTOR].to_vec();
            let n = FLASH / SEKTOR;
            // Gehört der Inhalt zu genau diesem Vorgang? Höchstens ein Sektor darf mitten in der Arbeit gewesen sein.
            let fremd = (0..n).filter(|&i| { let s = teil(&ist, i); s != teil(alt, i) && s != teil(neu, i) && s.iter().any(|&b| b != 0xff) }).count();
            if fremd > usize::from(*begonnen) * 2 || !*begonnen && ist != alt {
                return halt("In der Kamera steckt nicht mehr das, was ich gesichert habe. Ich schreibe nichts.");
            }
            let offen: Vec<usize> = (1..n).filter(|&i| teil(&ist, i) != teil(neu, i)).collect();
            let alles = offen.len() + 1;
            if !offen.is_empty() || teil(&ist, 0) != teil(neu, 0) {
                *begonnen = true;
                melden(Schritt::Schreiben(0, alles));
                if !offen.is_empty() && startet(&ist) {
                    k.loeschen(0)?;
                }
                for (j, &i) in offen.iter().enumerate() {
                    k.sektor(i * SEKTOR, &teil(neu, i))?;
                    melden(Schritt::Schreiben(j + 1, alles));
                }
                k.sektor(0, &teil(neu, 0))?;
                melden(Schritt::Schreiben(alles, alles));
            }
            let nach = k.lesen(0, FLASH, &mut |i| melden(Schritt::Nachlesen(i as f32 / FLASH as f32)))?;
            if nach == neu { Ok(()) } else { crate::leitung::weg("Beim Nachlesen stimmte etwas nicht.") }
        })
    }
}

// ---------- Offener Vorgang, damit es nach einem Absturz weitergehen kann ----------

/// Merkt sich vor dem ersten Schreiben, was von wo nach wo sollte.
pub struct Offen {
    ort: PathBuf,
}
impl Offen {
    fn neu(ordner: &Path) -> Offen {
        Offen { ort: ordner.join("flash-offen.bin") }
    }
    pub fn hier() -> Option<Offen> {
        crate::optionen::ordner().map(|o| Offen::neu(&o))
    }
    fn merken(&self, alt: &[u8], neu: &[u8]) -> Erg<()> {
        let mut d = [b"PXOFFEN1", alt, neu].concat();
        let s = Sha256::digest(&d);
        d.extend(s);
        if let Some(o) = self.ort.parent() {
            std::fs::create_dir_all(o).map_err(|e| e.to_string())?;
        }
        crate::karte::sichern(&self.ort, &d)
    }
    pub fn lesen(&self) -> Option<(Vec<u8>, Vec<u8>)> {
        let d = std::fs::read(&self.ort).ok().filter(|d| d.len() == 8 + 2 * FLASH + 32 && d.starts_with(b"PXOFFEN1"))?;
        let (rest, s) = d.split_at(8 + 2 * FLASH);
        (Sha256::digest(rest)[..] == *s).then(|| (rest[8..8 + FLASH].to_vec(), rest[8 + FLASH..].to_vec()))
    }
    fn fertig(&self) {
        let _ = std::fs::remove_file(&self.ort);
    }
}

// ---------- Hintergrund ----------

#[derive(Clone, PartialEq, Debug)]
pub enum Ziel {
    PixelOs,
    /// Zurück mit diesem Backup
    Original(PathBuf),
    /// Abgebrochenen Vorgang zu Ende bringen
    Weiter,
}

pub enum Nachricht {
    Schritt(Schritt),
    /// Backup liegt sicher, jetzt entscheidet der Mensch: Dateiname und was in der Kamera steckt
    Bereit(PathBuf, Inhalt),
    /// Was jetzt auf der Kamera ist
    Fertig(Inhalt),
    /// Text, und ob schon geschrieben wurde
    Fehler(String, bool),
}

pub struct Vorgang {
    pub nachricht: Receiver<Nachricht>,
    los: Sender<()>,
    stopp: Arc<AtomicBool>,
}
impl Vorgang {
    pub fn starten(ctx: eframe::egui::Context, ziel: Ziel, paket: Paket, backups: PathBuf) -> Vorgang {
        let (dort, nachricht) = channel();
        let (los, ja) = channel();
        let stopp = Arc::new(AtomicBool::new(false));
        let s = stopp.clone();
        std::thread::spawn(move || {
            let sag = move |n| {
                let _ = dort.send(n);
                ctx.request_repaint();
            };
            let mut geschrieben = false;
            let r = Offen::hier().ok_or_else(|| Panne::Halt("Kein Platz für die Einstellungen gefunden.".into())).and_then(|offen| {
                if ziel != Ziel::Weiter {
                    crate::karte::original_schliessen().map_err(Panne::Halt)?;
                }
                let mut h = crate::leitung::Helfer::starten().map_err(Panne::Halt)?;
                ablauf(&mut h, &ziel, &paket, &backups, &offen, &sag, &ja, &s, &mut geschrieben, Duration::from_millis(50))
            });
            match r {
                Ok(Some(i)) => sag(Nachricht::Fertig(i)),
                Ok(None) => {}
                Err(e) => sag(Nachricht::Fehler(e.text(), geschrieben)),
            }
        });
        Vorgang { nachricht, los, stopp }
    }
    pub fn ja(&self) {
        let _ = self.los.send(());
    }
    /// Wirkt nur, solange gewartet wird. Mitten im Schreiben hört nichts auf.
    pub fn stopp(&self) {
        self.stopp.store(true, Ordering::Relaxed);
    }
}

/// Some = geschrieben und geprüft, None = der Mensch hat nein gesagt
#[allow(clippy::too_many_arguments)]
fn ablauf(l: &mut dyn Leitung, ziel: &Ziel, paket: &Paket, backups: &Path, offen: &Offen, sag: &dyn Fn(Nachricht), ja: &Receiver<()>, stopp: &AtomicBool, geschrieben: &mut bool, pause: Duration) -> Flott<Option<Inhalt>> {
    let melden = |s| sag(Nachricht::Schritt(s));
    let mut lauf = Lauf { l, flasher: &paket.flasher, melden: &melden, stopp, geduld: pause * 2400, pause };
    if *ziel == Ziel::Weiter {
        let (alt, neu) = offen.lesen().ok_or(Panne::Halt("Von dem abgebrochenen Vorgang ist nichts mehr da.".into()))?;
        *geschrieben = true;
        melden(Schritt::Suchen);
        lauf.schreiben(&alt, &neu, geschrieben)?;
        offen.fertig();
        return Ok(Some(inhalt(&neu)));
    }
    // Das gewünschte Backup zuerst prüfen, dann erst die Kamera anfassen
    let zurueck = match ziel {
        Ziel::Original(p) => {
            let d = std::fs::read(p).map_err(|e| Panne::Halt(e.to_string()))?;
            if !matches!(inhalt(&d), Inhalt::Original(_)) {
                return halt("In diesem Backup steckt keine Original-Firmware.");
            }
            Some(d)
        }
        _ => None,
    };
    merke(&format!("App {} ({}), Paket {}, los", env!("CARGO_PKG_VERSION"), crate::ui::bau(), paket.version));
    let alt = lauf.lesen()?;
    merke("Zweimal gelesen, beide gleich");
    let was = inhalt(&alt);
    darf(ziel, was).map_err(Panne::Halt)?;
    let neu = match zurueck {
        Some(d) => d,
        None => abbild(&alt, paket).map_err(Panne::Halt)?,
    };
    let datei = backup_sichern(backups, &alt, was).map_err(Panne::Halt)?;
    if alt == neu {
        return halt("In der Kamera steckt schon genau das. Es gibt nichts zu tun.");
    }
    sag(Nachricht::Bereit(datei, was));
    if ja.recv().is_err() || stopp.load(Ordering::Relaxed) {
        return Ok(None);
    }
    offen.merken(&alt, &neu).map_err(Panne::Halt)?;
    melden(Schritt::Suchen);
    let r = lauf.schreiben(&alt, &neu, geschrieben);
    if r.is_ok() || !*geschrieben {
        offen.fertig(); // vor dem ersten Schreiben gescheitert: nichts, womit man weitermachen müsste
    }
    r?;
    Ok(Some(inhalt(&neu)))
}

/// ORIGINAL-1a2b3c4d.BIN: Gleicher Inhalt gibt denselben Namen, überschrieben wird nie etwas
fn backup_sichern(ordner: &Path, d: &[u8], was: Inhalt) -> Erg<PathBuf> {
    let art = match was {
        Inhalt::Original(_) => "ORIGINAL",
        Inhalt::PixelOs => "PIXELOS",
        _ => "UNBEKANNT",
    };
    let ziel = ordner.join(format!("KAMERA-{art}-{}.BIN", &hex(d)[..8]));
    std::fs::create_dir_all(ordner).map_err(|e| format!("Der Ordner für Backups ließ sich nicht anlegen: {e}"))?;
    if std::fs::read(&ziel).is_ok_and(|alt| alt == d) {
        return Ok(ziel);
    }
    if ziel.exists() {
        return Err(format!("{} gibt es schon, aber mit anderem Inhalt. Ich überschreibe sie nicht.", ziel.display()));
    }
    crate::karte::sichern(&ziel, d)?;
    Ok(ziel)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::leitung::tests::Nachbau;
    use crate::pruefen::tests::{bauen, rec};
    use std::cell::RefCell;

    fn paket_bytes() -> Vec<u8> {
        let mut kern = vec![0x33u8; 0x9000];
        kern[100..119].copy_from_slice(b"PIXI BIOS  LIFEBOAT");
        let teile: [(&[u8], Vec<u8>); 4] = [(b"FLASHER\0", vec![1; 3000]), (b"KERN\0\0\0\0", kern), (b"PIXELOS\0", bauen(b"@PixelOS-Version:0.9.9", b"aaaaaaaaaaaaaaaa", pruefen::BOARD)), (b"RECOVERY", rec())];
        let mut d = b"PXFLASH11.0\0\0\0\0\0\0\0\0\0\0\0\0\0".to_vec();
        d.extend((LADEORT + 12).to_le_bytes());
        d.extend(4u32.to_le_bytes());
        for (n, t) in &teile {
            d.extend(*n);
            d.extend((t.len() as u32).to_le_bytes());
            d.extend(crc32fast::hash(t).to_le_bytes());
        }
        teile.iter().for_each(|t| d.extend(&t.1));
        let s = Sha256::digest(&d);
        d.extend(s);
        d
    }
    /// Kein echter Startcode: Die Tests für den ganzen Weg fangen deshalb beim fertigen Abbild an.
    fn flash(saat: u32) -> Vec<u8> {
        let mut d: Vec<u8> = (0..FLASH as u32).map(|i| ((i ^ saat << 21).wrapping_mul(2_654_435_761) >> 13) as u8 ^ (saat as u8).wrapping_mul(37)).collect();
        d[2..8].copy_from_slice(b"\x02\0BLDR");
        d[510..512].copy_from_slice(&[0x55, 0xaa]);
        d
    }
    fn schreiben(n: &mut Nachbau, alt: &[u8], neu: &[u8], mut begonnen: bool, log: &RefCell<Vec<Schritt>>) -> Flott<()> {
        let stopp = AtomicBool::new(false);
        Lauf { l: n, flasher: &[1; 3000], melden: &|s| log.borrow_mut().push(s), stopp: &stopp, geduld: Duration::from_secs(20), pause: Duration::from_micros(100) }.schreiben(alt, neu, &mut begonnen)
    }
    /// Wie `neu`, aber nur ein paar Sektoren anders als `alt`
    fn paar() -> (Vec<u8>, Vec<u8>) {
        let (alt, anders) = (flash(1), flash(2));
        let mut neu = alt.clone();
        for i in [0usize, 1, 2, 9, 200, 511] {
            neu[i * SEKTOR..(i + 1) * SEKTOR].copy_from_slice(&anders[i * SEKTOR..(i + 1) * SEKTOR]);
        }
        neu[9 * SEKTOR..10 * SEKTOR].fill(0xff);
        (alt, neu)
    }

    /// Start löschen, vier Sektoren mit je 16 Seiten, ein leerer, zum Schluss der Start
    const VORGAENGE: usize = 1 + 4 * 17 + 1 + 17;

    #[test]
    fn paket_lesen() {
        let d = paket_bytes();
        let p = Paket::lesen(&d).unwrap();
        assert_eq!((p.version.as_str(), p.pixelos.as_str(), p.recovery.as_str(), p.start), ("1.0", "0.9.9", "Update 6", LADEORT + 12));
        for i in (0..200).chain((200..d.len()).step_by(997)) {
            let mut k = d.clone();
            k[i] ^= 1;
            assert!(Paket::lesen(&k).is_err(), "Byte {i}");
        }
        for n in (0..100).chain((100..d.len()).step_by(4999)) {
            assert!(Paket::lesen(&d[..n]).is_err());
        }
    }

    #[test]
    fn start_zuerst_weg_und_zuletzt_neu() {
        let (alt, neu) = paar();
        let mut n = Nachbau::neu(alt.clone(), Geraet::Lader);
        schreiben(&mut n, &alt, &neu, false, &RefCell::default()).unwrap();
        assert!(n.flash == neu);
        assert_eq!(n.geschrieben, [0, 0x1000, 0x2000, 0x9000, 0xc8000, 0x1ff000, 0]);
        // Nochmal: nichts mehr zu tun
        n.geschrieben.clear();
        schreiben(&mut n, &alt, &neu, true, &RefCell::default()).unwrap();
        assert!(n.geschrieben.is_empty());
    }

    #[test]
    fn abreissen_an_jeder_stelle() {
        let (alt, neu) = paar();
        for i in 0..VORGAENGE {
            let mut n = Nachbau::neu(alt.clone(), Geraet::Lader);
            n.schnitt = Some(i);
            let log = RefCell::default();
            schreiben(&mut n, &alt, &neu, false, &log).unwrap_or_else(|e| panic!("Schnitt {i}: {e:?}"));
            assert!(n.flash == neu && n.schnitt.is_none(), "Schnitt {i}");
            assert!(log.borrow().iter().any(|s| matches!(s, Schritt::Warten(_))));
        }
    }

    #[test]
    fn halb_geschrieben_startet_nie() {
        let (alt, neu) = paar();
        for i in 1..VORGAENGE - 1 {
            let mut n = Nachbau::neu(alt.clone(), Geraet::Lader);
            n.schnitt = Some(i);
            // Kamera kommt nicht wieder: Kabel bleibt ab
            struct Ab(Nachbau);
            impl Leitung for Ab {
                fn suchen(&mut self) -> Flott<Option<Geraet>> {
                    if self.0.fort > 0 { Ok(None) } else { self.0.suchen() }
                }
                fn befehl(&mut self, c: &[u8; 16], h: &[u8], l: usize) -> Flott<Vec<u8>> {
                    self.0.befehl(c, h, l)
                }
            }
            let mut a = Ab(n);
            let stopp = AtomicBool::new(false);
            let mut begonnen = false;
            let r = Lauf { l: &mut a, flasher: &[1; 3000], melden: &|_| {}, stopp: &stopp, geduld: Duration::from_millis(3), pause: Duration::from_micros(100) }.schreiben(&alt, &neu, &mut begonnen);
            assert!(matches!(r, Err(Panne::Halt(_))) && begonnen);
            // Solange noch etwas fehlt, hat der Bootloader keinen gültigen Start
            assert!(!startet(&a.0.flash), "Schnitt {i}");
            // Später, mit neu gestarteter App, geht es weiter
            a.0.fort = 0;
            schreiben(&mut a.0, &alt, &neu, true, &RefCell::default()).unwrap();
            assert!(a.0.flash == neu);
        }
    }

    #[test]
    fn schreibt_nie_auf_die_falsche_kamera() {
        let (alt, neu) = paar();
        for (d, begonnen) in [(flash(7), false), (flash(7), true)] {
            let mut n = Nachbau::neu(d.clone(), Geraet::Lader);
            assert!(matches!(schreiben(&mut n, &alt, &neu, begonnen, &RefCell::default()), Err(Panne::Halt(_))));
            assert!(n.geschrieben.is_empty() && n.flash == d);
        }
        // Ein einziges geändertes Byte seit dem Backup reicht, um gar nicht erst anzufangen
        let mut d = alt.clone();
        d[0x150000] ^= 1;
        let mut n = Nachbau::neu(d, Geraet::Lader);
        assert!(schreiben(&mut n, &alt, &neu, false, &RefCell::default()).is_err() && n.geschrieben.is_empty());
        // Kaputtes Abbild
        let mut n = Nachbau::neu(alt.clone(), Geraet::Lader);
        assert!(schreiben(&mut n, &alt, &vec![0xff; FLASH], false, &RefCell::default()).is_err() && n.geschrieben.is_empty());
    }

    #[test]
    fn fremde_kamera_bleibt_unberuehrt() {
        let o = std::env::temp_dir().join(format!("pixelos-flash-{}", std::process::id()));
        let paket = Paket::lesen(&paket_bytes()).unwrap();
        let (_los, ja) = channel();
        for d in [flash(3), vec![0xff; FLASH], vec![0; FLASH], flash(5).split_off(0).iter().map(|b| !b).collect()] {
            let mut n = Nachbau::neu(d.clone(), Geraet::Original);
            let mut geschrieben = false;
            let r = ablauf(&mut n, &Ziel::PixelOs, &paket, &o, &Offen::neu(&o), &|_| {}, &ja, &AtomicBool::new(false), &mut geschrieben, Duration::from_micros(100));
            assert!(matches!(&r, Err(Panne::Halt(t)) if t.contains("nicht unser Kameratyp")), "{r:?}");
            assert!(!geschrieben && n.flash == d && n.geschrieben.is_empty() && !o.exists());
        }
    }

    /// Gefunden von Sonnet (1.1.2027): Der Rückweg überschrieb auch fremde Kameras.
    #[test]
    fn fremd_ist_in_jede_richtung_verboten() {
        let zurueck = Ziel::Original("egal.BIN".into());
        for z in [&Ziel::PixelOs, &zurueck, &Ziel::Weiter] {
            assert!(darf(z, Inhalt::Fremd).is_err());
        }
        for w in [Inhalt::Original(true), Inhalt::Original(false), Inhalt::PixelOs, Inhalt::Halb] {
            assert!(darf(&zurueck, w).is_ok());
            assert_eq!(darf(&Ziel::PixelOs, w).is_ok(), matches!(w, Inhalt::Original(_)));
        }
    }

    /// Scheitert es, bevor etwas geschrieben ist, darf die App nicht „zum Teil beschrieben“ sagen.
    #[test]
    fn nichts_geschrieben_heisst_nichts_geschrieben() {
        let (alt, neu) = paar();
        let mut anders = alt.clone();
        anders[0x150000] ^= 1;
        for (ist, ziel, erwartet) in [(&anders, &neu, false), (&alt, &alt, false), (&alt, &neu, true)] {
            let mut n = Nachbau::neu(ist.clone(), Geraet::Lader);
            let (stopp, mut begonnen) = (AtomicBool::new(false), false);
            let _ = Lauf { l: &mut n, flasher: &[1; 3000], melden: &|_| {}, stopp: &stopp, geduld: Duration::from_secs(20), pause: Duration::from_micros(100) }.schreiben(&alt, ziel, &mut begonnen);
            assert_eq!((begonnen, n.geschrieben.is_empty()), (erwartet, !erwartet));
        }
        // Kamera weg, bevor es losgeht
        let mut n = Nachbau::neu(alt.clone(), Geraet::Lader);
        n.fort = usize::MAX;
        let (stopp, mut begonnen) = (AtomicBool::new(false), false);
        let r = Lauf { l: &mut n, flasher: &[1; 3000], melden: &|_| {}, stopp: &stopp, geduld: Duration::from_millis(3), pause: Duration::from_micros(100) }.schreiben(&alt, &neu, &mut begonnen);
        assert!(r.is_err() && !begonnen && n.flash == alt);
    }

    #[test]
    fn offener_vorgang() {
        let o = std::env::temp_dir().join(format!("pixelos-offen-{}", std::process::id()));
        let (offen, (alt, neu)) = (Offen::neu(&o), paar());
        assert!(offen.lesen().is_none());
        offen.merken(&alt, &neu).unwrap();
        assert!(offen.lesen().is_some_and(|(a, n)| a == alt && n == neu));
        let mut d = std::fs::read(&offen.ort).unwrap();
        d[5000] ^= 1;
        std::fs::write(&offen.ort, &d).unwrap();
        assert!(offen.lesen().is_none());
        offen.fertig();
        assert!(!offen.ort.exists());
        std::fs::remove_dir_all(&o).unwrap();
    }

    /// Ganzer Weg mit dem echten Flash-Programm: PIXELOS_NACHBAU=ordner mit paket.pxf, original.bin und soll.bin,
    /// dazu PIXELOS_SDK. Siehe tests/kamera_nachbau.py
    #[test]
    fn ganzer_weg_mit_nachbau() {
        let (Some(o), Some(sdk)) = (std::env::var_os("PIXELOS_NACHBAU").map(PathBuf::from), std::env::var("PIXELOS_SDK").ok()) else { return };
        let paket = laden(&o.join("paket.pxf")).unwrap();
        let (original, soll) = (std::fs::read(o.join("original.bin")).unwrap(), std::fs::read(o.join("soll.bin")).unwrap());
        assert_eq!(inhalt(&original), Inhalt::Original(true));
        assert!(abbild(&original, &paket).unwrap() == soll, "anders als die Werkzeuge des SDK");
        assert_eq!(inhalt(&soll), Inhalt::PixelOs);
        let kamera = o.join("kamera.bin");
        let (backups, offen) = (o.join("backups"), Offen::neu(&o.join("merken")));
        let lauf = |ziel: Ziel, umgebung: &str, ja: bool| {
            // sicher, weil dieser Test der einzige ist, der die Umgebung anfasst
            unsafe { std::env::set_var("PIXELOS_FLASH_HELFER", format!("{umgebung} exec python3 tests/kamera_nachbau.py {sdk} {}", kamera.display())) };
            let (los, warten) = channel();
            if ja {
                los.send(()).unwrap();
            }
            drop(los);
            let (mut geschrieben, bereit) = (false, RefCell::new(None));
            let sag = |n| if let Nachricht::Bereit(p, w) = n { *bereit.borrow_mut() = Some((p, w)) };
            let r = ablauf(&mut crate::leitung::Helfer::starten().unwrap(), &ziel, &paket, &backups, &offen, &sag, &warten, &AtomicBool::new(false), &mut geschrieben, Duration::from_micros(500));
            println!("{ziel:?} {umgebung}: {r:?} {:?}", bereit.borrow());
            (r, geschrieben, bereit.into_inner())
        };
        let jetzt = || std::fs::read(&kamera).unwrap();
        std::fs::write(&kamera, &original).unwrap();
        // Nur prüfen und sichern: nichts verändert
        let (r, geschrieben, bereit) = lauf(Ziel::PixelOs, "", false);
        let (backup, was) = bereit.unwrap();
        assert!(r == Ok(None) && !geschrieben && jetzt() == original && was == Inhalt::Original(true));
        assert!(std::fs::read(&backup).unwrap() == original);
        // Fremde Kameras mit demselben Speicherchip: anderer Startcode, einmal mit und einmal ohne gültigen Anfang
        for ohne_start in [false, true] {
            let mut fremd = original.clone();
            fremd[SEKTOR..2 * SEKTOR].iter_mut().for_each(|b| *b ^= 0x55);
            if ohne_start {
                fremd[..SEKTOR].fill(0xff);
            }
            std::fs::write(&kamera, &fremd).unwrap();
            for ziel in [Ziel::PixelOs, Ziel::Original(backup.clone())] {
                let (r, geschrieben, bereit) = lauf(ziel, "", true);
                assert!(matches!(&r, Err(Panne::Halt(t)) if t.contains("nicht unser Kameratyp")), "{r:?}");
                assert!(!geschrieben && bereit.is_none() && jetzt() == fremd && offen.lesen().is_none());
            }
        }
        std::fs::write(&kamera, &original).unwrap();
        // Flashen
        assert!(lauf(Ziel::PixelOs, "", true).0 == Ok(Some(Inhalt::PixelOs)) && jetzt() == soll && offen.lesen().is_none());
        // Nochmal: schon PixelOS
        assert!(matches!(lauf(Ziel::PixelOs, "NACHBAU_ART=lader", true).0, Err(Panne::Halt(t)) if t.contains("schon PixelOS")) && jetzt() == soll);
        // Zurück, mit kurzem Wackler am Kabel
        assert!(lauf(Ziel::Original(backup.clone()), "NACHBAU_ART=lader NACHBAU_SCHNITT=700", true).0 == Ok(Some(Inhalt::Original(true))) && jetzt() == original);
        // Kabel mitten im Flashen ganz ab, dann neu gestartete App
        let (r, geschrieben, _) = lauf(Ziel::PixelOs, "NACHBAU_BLEIBT=1 NACHBAU_SCHNITT=2000", true);
        assert!(r.is_err() && geschrieben && inhalt(&jetzt()) == Inhalt::Halb && offen.lesen().is_some());
        assert!(lauf(Ziel::Weiter, "", true).0 == Ok(Some(Inhalt::PixelOs)) && jetzt() == soll && offen.lesen().is_none());
    }
}
