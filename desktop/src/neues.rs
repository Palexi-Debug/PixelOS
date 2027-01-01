//! Was ist neu? Liest NEUES.txt: die eingebaute und, falls vorhanden, die neben den Update-Dateien.
use crate::pruefen::{Art, zahlen};
use std::path::PathBuf;

const EINGEBAUT: &str = include_str!("../NEUES.txt");
const HOECHSTENS: u64 = 64 << 10;

#[derive(Clone, Debug, PartialEq)]
pub struct Ausgabe {
    pub art: Art,
    /// Wie in der .APX: "1.0.8", "Update 11", bei DOOM leer
    pub version: String,
    pub datum: String,
    pub punkte: Vec<String>,
}

fn lesen(t: &str) -> Vec<Ausgabe> {
    let mut l: Vec<Ausgabe> = Vec::new();
    let mut gilt = false;
    for z in t.trim_start_matches('\u{feff}').lines().map(str::trim) {
        if let Some(k) = z.strip_prefix('=') {
            let (name, datum) = k.split_once('|').unwrap_or((k, ""));
            let name = name.trim();
            let art = Art::ALLE.into_iter().find_map(|a| Some((a, name.strip_prefix(a.name())?)));
            gilt = art.is_some();
            if let Some((art, v)) = art {
                l.push(Ausgabe { art, version: v.trim().into(), datum: datum.trim().into(), punkte: Vec::new() });
            }
        } else if let (Some(p), Some(a), true) = (z.strip_prefix('-'), l.last_mut(), gilt) {
            a.punkte.push(p.trim().into());
        }
    }
    l.retain(|a| !a.punkte.is_empty());
    l
}

/// Neueste zuerst. Steht eine Version in beiden, gilt die Datei.
fn zusammen(datei: Vec<Ausgabe>, mut l: Vec<Ausgabe>) -> Vec<Ausgabe> {
    l.retain(|a| !datei.iter().any(|d| d.art == a.art && d.version == a.version));
    l.extend(datei);
    l.sort_by(|a, b| zahlen(&b.version).cmp(&zahlen(&a.version)));
    l
}

pub fn laden(orte: &[PathBuf]) -> Vec<Ausgabe> {
    let datei = orte.iter().map(|o| o.join("NEUES.txt")).find(|p| p.metadata().is_ok_and(|m| m.is_file() && m.len() <= HOECHSTENS));
    let text = datei.and_then(|p| std::fs::read(p).ok()).map(|d| String::from_utf8_lossy(&d).into_owned()).unwrap_or_default();
    zusammen(lesen(&text), lesen(EINGEBAUT))
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Wer eine neue Version baut, soll auch sagen, was neu ist.
    #[test]
    fn neueste_versionen_stehen_drin() {
        let wert = |t: &str, name: &str| t.split(&format!("#define {name} \"")).nth(1).and_then(|r| r.split('"').next()).unwrap().to_string();
        let l = laden(&[]);
        for (art, v) in [(Art::PixelOs, wert(include_str!("../../genesis/src/app.h"), "PX_VERSION")), (Art::Recovery, wert(include_str!("../../genesis/lifeboat/menu.h"), "LB_VERSION"))] {
            assert_eq!(l.iter().find(|a| a.art == art).map(|a| a.version.as_str()), Some(v.as_str()), "NEUES.txt: {v} fehlt oder ist nicht die neueste");
        }
        assert!(l.iter().any(|a| a.art == Art::Doom));
        assert!(l.iter().all(|a| a.datum.len() == 10 && a.punkte.iter().all(|p| p.chars().count() < 90)));
    }

    #[test]
    fn datei_daneben_ergaenzt_und_gewinnt() {
        let d = lesen("\u{feff}- lose Zeile\r\n= PixelOS 1.10 | 02.01.2027\r\n- Neu\r\n= Unbekannt 3 | x\r\n- gehört zu nichts\r\n= PixelOS 1.0\r\n- Anders\r\n= Recovery Update 12 | leer\r\n");
        assert_eq!(d.len(), 2);
        assert_eq!(d[0].punkte, ["Neu"]);
        let l = zusammen(d, lesen("= PixelOS 1.9 | a\n- x\n= PixelOS 1.0 | b\n- y"));
        assert_eq!(l.iter().map(|a| a.version.as_str()).collect::<Vec<_>>(), ["1.10", "1.9", "1.0"]);
        assert_eq!(l[2].punkte, ["Anders"]);
        assert!(lesen("").is_empty() && lesen("= | |\n-\n=").is_empty());
    }
}
