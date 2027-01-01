//! Holt die neueste fertige Version von GitHub in den Ordner der App. Es wird nur gelesen, von der Kamera oder vom PC geht nichts raus.
//! Auf die Kamera kommt davon nichts von selbst, das bleibt ein Klick.
use crate::pruefen::{self, Art};
use sha2::{Digest, Sha256};
use std::io::Read;
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::Duration;

type Erg<T> = Result<T, String>;
const NEUESTE: &str = "https://api.github.com/repos/Palexi-Debug/PixelOS/releases/latest";
const TEXTE: &str = "https://raw.githubusercontent.com/Palexi-Debug/PixelOS";
const PAKET: u64 = 16 << 20;
const PROGRAMM: u64 = 1 << 20;

/// Hier liegt, was von GitHub kam
pub fn ordner() -> Option<PathBuf> {
    Some(crate::optionen::ordner()?.join("github"))
}

/// Ist das genau die Datei, die GitHub gerade anbietet?
pub fn von_dort(art: Art, d: &[u8]) -> bool {
    ordner().and_then(|o| std::fs::read(o.join(art.datei())).ok()).is_some_and(|g| g == d)
}

#[derive(Debug, PartialEq)]
struct Ausgabe {
    name: String,
    adresse: String,
    summe: String,
}

fn ausgabe(t: &[u8]) -> Erg<Ausgabe> {
    let komisch = || "GitHub hat etwas Unerwartetes geantwortet.".to_string();
    let j: serde_json::Value = serde_json::from_slice(t).map_err(|_| komisch())?;
    let name = j["tag_name"].as_str().filter(|n| !n.is_empty() && !n.contains("..") && n.chars().all(|c| c.is_ascii_alphanumeric() || ".-_".contains(c))).ok_or_else(komisch)?;
    let paket = j["assets"].as_array().into_iter().flatten().find(|a| a["name"].as_str().is_some_and(|n| n.ends_with("-Karte.zip"))).ok_or("In der neuesten Version auf GitHub fehlt das Paket für die Karte.")?;
    let adresse = paket["browser_download_url"].as_str().filter(|a| a.starts_with("https://github.com/")).ok_or_else(komisch)?;
    let summe = paket["digest"].as_str().and_then(|d| d.strip_prefix("sha256:")).filter(|s| s.len() == 64).ok_or_else(komisch)?;
    Ok(Ausgabe { name: name.into(), adresse: adresse.into(), summe: summe.to_lowercase() })
}

/// Nur was wir brauchen: eine Datei aus einer ZIP, gespeichert oder mit Deflate gepackt
fn aus_zip(z: &[u8], name: &str) -> Option<Vec<u8>> {
    let zahl = |i: usize, n: usize| Some(z.get(i..i + n)?.iter().rev().fold(0usize, |a, b| a << 8 | *b as usize));
    let ende = (0..=z.len().checked_sub(22)?).rev().take(66_000).find(|i| z[*i..].starts_with(b"PK\x05\x06"))?;
    let mut i = zahl(ende + 16, 4)?;
    for _ in 0..zahl(ende + 10, 2)? {
        if !z.get(i..)?.starts_with(b"PK\x01\x02") {
            return None;
        }
        let (art, summe, klein, gross) = (zahl(i + 10, 2)?, zahl(i + 16, 4)?, zahl(i + 20, 4)?, zahl(i + 24, 4)?);
        let (n, extra, text, ort) = (zahl(i + 28, 2)?, zahl(i + 30, 2)?, zahl(i + 32, 2)?, zahl(i + 42, 4)?);
        if z.get(i + 46..i + 46 + n)? == name.as_bytes() {
            let ab = ort + 30 + zahl(ort + 26, 2)? + zahl(ort + 28, 2)?;
            let roh = z.get(ab..ab + klein)?;
            let mut d = Vec::new();
            match art {
                0 => d.extend(roh),
                8 => drop(flate2::read::DeflateDecoder::new(roh).take(PROGRAMM + 1).read_to_end(&mut d).ok()?),
                _ => return None,
            }
            return (d.len() == gross && d.len() as u64 <= PROGRAMM && crc32fast::hash(&d) as usize == summe).then_some(d);
        }
        i += 46 + n + extra + text;
    }
    None
}

/// Prüft das Paket und gibt die Programme darin zurück
fn auspacken(z: &[u8], summe: &str) -> Erg<Vec<(Art, Vec<u8>)>> {
    if Sha256::digest(z).iter().map(|b| format!("{b:02x}")).collect::<String>() != summe {
        return Err("Der Download ist beschädigt. Versuch es noch einmal.".into());
    }
    let l: Vec<_> = Art::ALLE.into_iter().filter_map(|a| Some((a, aus_zip(z, &format!("APPS/{}", a.datei()))?))).collect();
    if !l.iter().any(|(a, _)| *a == Art::PixelOs) || l.iter().any(|(a, d)| !pruefen::apx(d).is_ok_and(|x| x.art == *a)) {
        return Err("Das Paket von GitHub passt nicht zu dieser Kamera.".into());
    }
    Ok(l)
}

/// Erst daneben schreiben, dann umbenennen: Nie liegt eine halbe Datei da.
fn ablegen(o: &Path, name: &str, d: &[u8]) -> Erg<()> {
    let neu = o.join(format!("{name}.neu"));
    std::fs::create_dir_all(o).and_then(|()| std::fs::write(&neu, d)).and_then(|()| std::fs::rename(&neu, o.join(name))).map_err(|e| format!("Das Update ließ sich nicht speichern: {e}"))
}

fn laden(a: &ureq::Agent, adresse: &str, hoechstens: u64) -> Erg<Vec<u8>> {
    let mut r = a.get(adresse).header("User-Agent", "PixelOS-Companion").call().map_err(|e| match e {
        ureq::Error::StatusCode(403 | 429) => "GitHub macht gerade Pause. Versuch es in einer Stunde noch einmal.".to_string(),
        ureq::Error::StatusCode(n) => format!("GitHub antwortet nicht richtig (Fehler {n})."),
        _ => "GitHub ist nicht erreichbar. Hast du Internet?".into(),
    })?;
    r.body_mut().with_config().limit(hoechstens).read_to_vec().map_err(|_| "Der Download ist abgebrochen.".into())
}

/// Schaut nach und holt, was fehlt. Ergebnis: Name der neuesten Version, und ob sie eben dazukam
pub fn holen() -> Erg<(String, bool)> {
    static EINER: Mutex<()> = Mutex::new(());
    let _einer = EINER.lock().unwrap_or_else(|e| e.into_inner());
    let o = ordner().ok_or("Kein Platz für das Update gefunden.")?;
    // ring baut ohne Zusatzprogramme unter Windows und Mac, für öffentliche Dateien reicht es
    #[allow(deprecated)]
    let _ = rustls::crypto::ring::default_provider().install_default();
    let agent: ureq::Agent = ureq::Agent::config_builder().https_only(true).timeout_connect(Some(Duration::from_secs(10))).timeout_global(Some(Duration::from_secs(120))).build().into();
    let neu = ausgabe(&laden(&agent, NEUESTE, 1 << 20)?)?;
    let merk = o.join("stand.txt");
    if std::fs::read_to_string(&merk).is_ok_and(|t| t.trim() == neu.summe) && o.join(Art::PixelOs.datei()).is_file() {
        return Ok((neu.name, false));
    }
    let l = auspacken(&laden(&agent, &neu.adresse, PAKET)?, &neu.summe)?;
    for (a, d) in &l {
        ablegen(&o, a.datei(), d)?;
    }
    // Ohne den Text geht es auch, dann fehlt nur „Was ist neu“
    if let Ok(t) = laden(&agent, &format!("{TEXTE}/{}/desktop/NEUES.txt", neu.name), 64 << 10) {
        ablegen(&o, "NEUES.txt", &t)?;
    }
    ablegen(&o, "stand.txt", neu.summe.as_bytes())?;
    Ok((neu.name, true))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;

    fn zip(l: &[(&str, &[u8], bool)]) -> Vec<u8> {
        let (mut z, mut v) = (Vec::new(), Vec::new());
        for (n, d, packen) in l {
            let mut e = flate2::write::DeflateEncoder::new(Vec::new(), flate2::Compression::default());
            e.write_all(d).unwrap();
            let p = if *packen { e.finish().unwrap() } else { d.to_vec() };
            let mut k = vec![20, 0, 0, 0, if *packen { 8 } else { 0 }, 0, 0, 0, 0, 0];
            for w in [crc32fast::hash(d), p.len() as u32, d.len() as u32] {
                k.extend(w.to_le_bytes());
            }
            k.extend([n.len() as u8, 0, 0, 0]);
            v.extend(b"PK\x01\x02\x14\0".iter().chain(&k).chain(&[0; 10]).chain(&(z.len() as u32).to_le_bytes()).chain(n.as_bytes()));
            z.extend(b"PK\x03\x04".iter().chain(&k).chain(n.as_bytes()).chain(&p));
        }
        let (ab, n) = (z.len() as u32, l.len() as u8);
        z.extend(&v);
        z.extend(b"PK\x05\x06\0\0\0\0".iter().chain(&[n, 0, n, 0]).chain(&(v.len() as u32).to_le_bytes()).chain(&ab.to_le_bytes()).chain(&[0, 0]));
        z
    }
    fn summe(z: &[u8]) -> String {
        Sha256::digest(z).iter().map(|b| format!("{b:02x}")).collect()
    }

    #[test]
    fn paket() {
        let (p, r) = (pruefen::tests::neu(), pruefen::tests::rec());
        let z = zip(&[("LIES-MICH.txt", b"hallo", false), ("APPS/PIXELOS.APX", &p, true), ("APPS/RECOVERY.APX", &r, false)]);
        let l = auspacken(&z, &summe(&z)).unwrap();
        assert_eq!(l.len(), 2);
        assert!(l[0] == (Art::PixelOs, p.clone()) && l[1] == (Art::Recovery, r.clone()));
        // Falsche Summe, falscher Inhalt, leer, abgeschnitten
        assert!(auspacken(&z, &summe(b"x")).is_err());
        for s in [zip(&[("APPS/PIXELOS.APX", &r, true)]), zip(&[("APPS/RECOVERY.APX", &r, true)]), zip(&[("APPS/PIXELOS.APX", b"MZ", true)]), Vec::new()] {
            assert!(auspacken(&s, &summe(&s)).is_err());
        }
        for n in 0..z.len().min(4000) {
            let _ = aus_zip(&z[n..], "APPS/PIXELOS.APX");
            assert!(aus_zip(&z[..z.len() - 1 - n], "APPS/PIXELOS.APX").is_none());
        }
    }

    #[test]
    fn antwort() {
        let s = "a".repeat(64);
        let gut = format!(r#"{{"tag_name":"v1.2","assets":[{{"name":"LIZENZEN.txt"}},{{"name":"PixelOS-1.2-Karte.zip","browser_download_url":"https://github.com/x.zip","digest":"sha256:{s}"}}]}}"#);
        assert_eq!(ausgabe(gut.as_bytes()).unwrap(), Ausgabe { name: "v1.2".into(), adresse: "https://github.com/x.zip".into(), summe: s });
        for (a, b) in [("v1.2\"", "../x\""), ("https://github.com/", "http://github.com/"), ("sha256:", "md5:"), ("-Karte.zip", ".zip"), ("{", "[")] {
            assert!(ausgabe(gut.replacen(a, b, 1).as_bytes()).is_err(), "{b}");
        }
    }

    /// Braucht Internet: cargo test -- --ignored echtes_github
    #[test]
    #[ignore]
    fn echtes_github() {
        let (name, _) = holen().unwrap();
        assert!(name.starts_with('v') && !holen().unwrap().1, "beim zweiten Mal ist schon alles da");
        for a in Art::ALLE {
            let d = std::fs::read(ordner().unwrap().join(a.datei())).unwrap();
            println!("{name}: {:?}", pruefen::apx(&d).unwrap());
            assert!(von_dort(a, &d));
        }
    }
}
