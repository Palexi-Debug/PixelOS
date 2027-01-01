//! Dateien der Kamera erkennen und prüfen: .APX (wie genesis/lifeboat/apxfile.h), Backups, Videos.

pub const BOARD: &[u8] = b"action-vision";
const KENNUNG: usize = 0x4158_5041; // in der Datei steht "APXA"
pub const FLASH: usize = 0x20_0000;
const OS_PLATZ: usize = 0x0a_c000; // genesis/lifeboat/slot.h
const REC_PLATZ: usize = 0x1a_0000;

/// Text für den Menschen vor dem Bildschirm.
pub type Erg<T> = Result<T, String>;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Art {
    PixelOs,
    Recovery,
    Doom,
}

impl Art {
    pub const ALLE: [Art; 3] = [Art::PixelOs, Art::Recovery, Art::Doom];
    pub fn name(self) -> &'static str {
        ["PixelOS", "Recovery", "DOOM"][self as usize]
    }
    pub fn datei(self) -> &'static str {
        ["PIXELOS.APX", "RECOVERY.APX", "DOOM.APX"][self as usize]
    }
}

#[derive(Clone, PartialEq, Eq, Debug)]
pub struct Apx {
    pub art: Art,
    pub version: String,
    pub build: String,
    pub bytes: usize,
}

fn le32(d: &[u8], i: usize) -> usize {
    u32::from_le_bytes([d[i], d[i + 1], d[i + 2], d[i + 3]]) as usize
}

pub fn finde(d: &[u8], was: &[u8]) -> Option<usize> {
    d.windows(was.len()).position(|w| w == was)
}

fn text(d: &[u8]) -> String {
    d.iter().take_while(|&&b| b != 0).map(|&b| if (32..127).contains(&b) { b as char } else { '?' }).collect()
}

/// Prüft Kopf, Kamera und alle Prüfsummen und erkennt, was darin steckt.
pub fn apx(d: &[u8]) -> Erg<Apx> {
    let fremd = || "Das ist keine PixelOS-Datei.".to_string();
    if d.len() < 96 {
        return Err(fremd());
    }
    let (kopf, fenster, teile) = (le32(d, 8), le32(d, 16), le32(d, 20));
    if le32(d, 0) != KENNUNG || le32(d, 4) != 1 || !(1..=8).contains(&fenster) || !(1..=16).contains(&teile) || kopf != 96 + 8 * fenster + 20 * teile {
        return Err(fremd());
    }
    let mut tabelle = d.get(..kopf).ok_or("Die Datei ist nicht vollständig.")?.to_vec();
    let summe = le32(&tabelle, 84) as u32;
    tabelle[84..88].fill(0);
    if crc32fast::hash(&tabelle) != summe {
        return Err("Die Datei ist beschädigt.".into());
    }
    if text(&d[24..56]).as_bytes() != BOARD {
        return Err("Die Datei ist für eine andere Kamera.".into());
    }
    let mut inhalt = Vec::new();
    for i in 0..teile {
        let e = 96 + 8 * fenster + 20 * i;
        let (laenge, crc, ab) = (le32(d, e + 4), le32(d, e + 12) as u32, le32(d, e + 16));
        match ab.checked_add(laenge).and_then(|bis| d.get(ab..bis)) {
            Some(t) if crc32fast::hash(t) == crc => inhalt.push(t),
            _ => return Err("Die Datei ist beschädigt oder nicht vollständig.".into()),
        }
    }
    let (art, version) = inhalt.iter().find_map(|t| erkennen(t)).ok_or("Die Datei ist in Ordnung, aber weder PixelOS noch Recovery noch DOOM.")?;
    Ok(Apx { art, version, build: text(&d[56..80]), bytes: d.len() })
}

/// Reihenfolge zählt: Die Recovery enthält auch den Text, an dem sie PixelOS erkennt.
fn erkennen(t: &[u8]) -> Option<(Art, String)> {
    if finde(t, b"PIXI BIOS  LIFEBOAT").is_some() {
        let mut rest = t;
        while let Some(i) = finde(rest, b"Update ") {
            rest = &rest[i + 7..];
            let n = rest.iter().take_while(|b| b.is_ascii_digit()).count();
            if (1..=3).contains(&n) {
                return Some((Art::Recovery, format!("Update {}", text(&rest[..n]))));
            }
        }
        return Some((Art::Recovery, String::new()));
    }
    let mut rest = t;
    while let Some(i) = finde(rest, b"@PixelOS-Version:") {
        rest = &rest[i + 17..];
        let n = rest.iter().take_while(|b| (33..127).contains(*b)).count();
        if (1..=11).contains(&n) && rest.get(n) == Some(&0) {
            return Some((Art::PixelOs, text(&rest[..n])));
        }
    }
    finde(t, b"DOOM: engine state cleared").map(|_| (Art::Doom, String::new()))
}

/// "0.10.2" wird [0, 10, 2]
pub fn zahlen(v: &str) -> Vec<u32> {
    v.split(|c: char| !c.is_ascii_digit()).filter_map(|t| t.parse().ok()).collect()
}

/// Was steckt in einem Abbild des ganzen Flash-Speichers?
pub fn backup(d: &[u8]) -> Erg<&'static str> {
    if d.len() != FLASH {
        return Err("Das Backup ist nicht vollständig.".into());
    }
    if d.iter().all(|&b| b == d[0]) {
        return Err("Das Backup ist leer.".into());
    }
    Ok(if &d[OS_PLATZ..OS_PLATZ + 4] == b"PXO1" || &d[REC_PLATZ..REC_PLATZ + 4] == b"PXR1" {
        "PixelOS"
    } else if finde(d, b"iLi9225G").is_some() {
        "Original"
    } else {
        "Unbekannt"
    })
}

/// MJPEG-Video der Kamera: Stellen aller Bilder und Bilder pro Sekunde. Liest nur Stücke, der Film selbst bleibt auf dem Datenträger.
pub fn video(d: &mut (impl std::io::Read + std::io::Seek)) -> std::io::Result<(Vec<std::ops::Range<u64>>, f32)> {
    use std::io::Read;
    let ende = d.seek(std::io::SeekFrom::End(0))?;
    let mut puffer = Vec::new();
    let mut lies = |ab: u64, n: u64, p: &mut Vec<u8>| -> std::io::Result<()> {
        p.clear();
        d.seek(std::io::SeekFrom::Start(ab))?;
        Read::by_ref(d).take(n).read_to_end(p).map(|_| ())
    };
    lies(0, 4096, &mut puffer)?;
    let us = finde(&puffer, b"avih").filter(|i| i + 12 <= puffer.len()).map_or(0, |i| le32(&puffer, i + 8));
    let fps = if (10_000..2_000_000).contains(&us) { 1e6 / us as f32 } else { 10.0 };
    let (mut aus, mut i, mut stueck) = (Vec::new(), 0u64, 64);
    while i < ende {
        // Das nächste Bild fängt fast immer gleich hinter dem letzten an, nur sonst wird weiter gesucht
        lies(i, stueck, &mut puffer)?;
        let Some(k) = finde(&puffer, b"00dc") else {
            i += (puffer.len() as u64).saturating_sub(3).max(1);
            stueck = 1 << 16;
            continue;
        };
        let a = i + k as u64 + 8;
        if k + 10 > puffer.len() {
            lies(a - 8, 10, &mut puffer)?;
            if puffer.len() < 10 {
                break;
            }
        } else {
            puffer.drain(..k);
        }
        let bis = a + le32(&puffer, 4) as u64;
        if puffer[8..10] == [0xff, 0xd8] && bis <= ende {
            aus.push(a..bis);
            (i, stueck) = (bis, 64);
        } else {
            (i, stueck) = (a - 4, 1 << 16);
        }
    }
    Ok((aus, fps))
}

#[cfg(test)]
pub mod tests {
    use super::*;

    /// Echte Dateien aus dem Bau, mit PIXELOS_ECHT=ordner. Selbst gebaute Testdateien
    /// allein hätten einen Zahlendreher in der Kennung nicht bemerkt.
    #[test]
    fn echte_dateien() {
        assert_eq!((KENNUNG as u32).to_le_bytes(), *b"APXA");
        let Some(o) = std::env::var_os("PIXELOS_ECHT") else { return };
        let mut n = 0;
        for e in std::fs::read_dir(o).unwrap().flatten() {
            if e.path().extension().is_some_and(|x| x == "APX") {
                let a = apx(&std::fs::read(e.path()).unwrap());
                println!("{:?} {a:?}", e.file_name());
                n += a.is_ok() as usize;
            }
        }
        assert!(n > 0);
    }

    /// Baut eine gültige APX-Datei mit zwei Teilen.
    pub fn bauen(marke: &[u8], build: &[u8; 16], board: &[u8]) -> Vec<u8> {
        let t = [vec![0x11u8; 5000], [b"\0", marke, b"\0", &[0x22u8; 100][..]].concat()];
        let kopf = 96 + 8 + 40;
        let (mut tab, mut daten, mut ab) = (Vec::new(), Vec::new(), kopf);
        let zahl = |v: &mut Vec<u8>, n: usize| v.extend((n as u32).to_le_bytes());
        zahl(&mut tab, 0x0218_0000);
        zahl(&mut tab, 4096);
        for s in &t {
            for n in [0x0218_0000, s.len(), s.len(), crc32fast::hash(s) as usize, ab] {
                zahl(&mut tab, n);
            }
            daten.extend(s);
            daten.resize(daten.len().next_multiple_of(4), 0);
            ab = kopf + daten.len();
        }
        let mut k = Vec::new();
        for n in [KENNUNG, 1, kopf, 0x0218_0000, 1, 2] {
            zahl(&mut k, n);
        }
        k.extend(board);
        k.resize(56, 0);
        k.extend(build);
        k.resize(80, 0);
        for n in [1, 0, 0, 0] {
            zahl(&mut k, n);
        }
        k.extend(tab);
        let crc = crc32fast::hash(&k);
        k[84..88].copy_from_slice(&crc.to_le_bytes());
        k.extend(daten);
        k
    }
    pub fn alt() -> Vec<u8> {
        bauen(b"@PixelOS-Version:0.9.8", b"aaaaaaaaaaaaaaaa", BOARD)
    }
    pub fn neu() -> Vec<u8> {
        bauen(b"@PixelOS-Version:0.10.0", b"bbbbbbbbbbbbbbbb", BOARD)
    }
    pub fn rec() -> Vec<u8> {
        bauen(b"PIXI BIOS  LIFEBOAT\0@PixelOS-Version:\0Update \0Update 6", b"cccccccccccccccc", BOARD)
    }

    #[test]
    fn arten() {
        assert_eq!((apx(&alt()).unwrap().art, apx(&alt()).unwrap().version.as_str()), (Art::PixelOs, "0.9.8"));
        assert_eq!((apx(&rec()).unwrap().art, apx(&rec()).unwrap().version.as_str()), (Art::Recovery, "Update 6"));
        assert_eq!(apx(&bauen(b"DOOM: engine state cleared", b"0123456789abcdef", BOARD)).unwrap().art, Art::Doom);
        assert!(apx(&bauen(b"irgendwas", b"0123456789abcdef", BOARD)).is_err());
        assert!(apx(&bauen(b"@PixelOS-Version:0.9.8", b"0123456789abcdef", b"andere")).unwrap_err().contains("andere Kamera"));
        assert!(zahlen("0.10.0") > zahlen("0.9.8"));
    }

    #[test]
    fn jedes_kaputte_byte_faellt_auf() {
        let d = alt();
        for i in (0..144).chain((144..5145).step_by(97)) {
            let mut k = d.clone();
            k[i] ^= 4;
            assert!(apx(&k).is_err(), "Byte {i}");
        }
        for n in (0..200).chain((200..d.len() - 3).step_by(131)) {
            assert!(apx(&d[..n]).is_err(), "Länge {n}");
        }
    }

    #[test]
    fn backups() {
        let mut d = vec![0u8; FLASH];
        assert!(backup(&d).is_err());
        d[5000..5008].copy_from_slice(b"iLi9225G");
        assert_eq!(backup(&d), Ok("Original"));
        assert!(backup(&d[1..]).is_err());
        d[OS_PLATZ..OS_PLATZ + 4].copy_from_slice(b"PXO1");
        assert_eq!(backup(&d), Ok("PixelOS"));
    }

    #[test]
    fn videos() {
        let video = |d: &[u8]| video(&mut std::io::Cursor::new(d)).unwrap();
        assert!(video(b"").0.is_empty() && video(b"00dc").0.is_empty() && video(b"00dc\xff\xff\xff\xff\xff\xd8").0.is_empty());
        let bild = |n: u8| [&b"00dc"[..], &6u32.to_le_bytes(), &[0xff, 0xd8, n, n, 0xff, 0xd9]].concat();
        let d = [&b"RIFF....avih"[..], &[56, 0, 0, 0], &66_667u32.to_le_bytes(), b"xx00dc\0\0\0\0", &bild(1), &bild(2)].concat();
        let (b, fps) = video(&d);
        assert_eq!(b.iter().map(|r| d[r.start as usize + 2]).collect::<Vec<_>>(), [1, 2]);
        assert!((fps - 15.0).abs() < 0.1);
        // Auch mit Lücken, kaputten Stücken und Kennungen genau auf der Grenze zwischen zwei Lesestücken: alle Bilder, in der Reihenfolge
        let mut z = 1u32;
        let mut wuerfel = |n: u32| {
            z ^= z << 13;
            z ^= z >> 17;
            z ^= z << 5;
            z % n
        };
        for _ in 0..40 {
            let (mut d, mut soll) = (b"RIFF".to_vec(), Vec::new());
            for n in 0..60u8 {
                let luecke = [0, 0, 0, 1, 50, 55, 60, 65_530 + wuerfel(12)][wuerfel(8) as usize];
                d.extend(std::iter::repeat_n(b'0', luecke as usize));
                if wuerfel(9) == 0 {
                    d.extend(b"00dc\xff\xff\xff\x00\xff\xd8"); // behauptet, länger als die Datei zu sein
                }
                soll.push((d.len() as u64 + 8, n));
                d.extend(bild(n));
            }
            d.extend(b"00dc\x06\0\0\0\xff\xd8"); // abgeschnitten
            assert_eq!(video(&d).0.iter().map(|r| (r.start, d[r.start as usize + 2])).collect::<Vec<_>>(), soll);
        }
    }
}
