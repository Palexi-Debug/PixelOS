//! Aufträge an die Kamera. Sie gehen über die Karte, so braucht niemand einen Treiber:
//! Die App legt PIXELOS/AUFTRAG.TXT ab und wirft die Karte aus. Die Kamera liest den Auftrag, antwortet in
//! PIXELOS/ANTWORT.TXT und gibt die Karte zurück. Beim Rettungsmenü startet sie stattdessen neu hinein. Ein Update spielt das
//! Rettungsmenü ein, danach startet PixelOS und gibt die Karte zurück.
//! Das Gegenstück auf der Kamera: genesis/src/order.h
use crate::karte;
use crate::pruefen::{self, Art, Erg};
use std::hash::{BuildHasher, Hasher};
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Wort {
    /// Nur antworten
    #[cfg_attr(not(test), allow(dead_code))]
    Hallo,
    Rettung,
    /// Ganzen Speicher als neue Datei auf die Karte sichern
    Sichern,
    /// APPS/PIXELOS.APX oder APPS/RECOVERY.APX einspielen
    Update(Art),
}
impl Wort {
    fn text(self) -> &'static str {
        match self {
            Wort::Hallo => "HALLO",
            Wort::Rettung => "RETTUNG",
            Wort::Sichern => "SICHERN",
            Wort::Update(Art::Recovery) => "RECOVERY",
            Wort::Update(_) => "UPDATE",
        }
    }
}

/// Was nach dem Auswerfen passiert ist
pub enum Danach {
    /// Die Karte ist wieder da
    Karte(PathBuf),
    /// Die Karte ist wieder da, aber die Kamera zeigt noch das Rettungsmenü
    KarteImMenue(PathBuf),
    /// Die Kamera ist im Rettungsmenü
    Rettungsmenue,
    Nichts,
}

/// Acht Zeichen, an denen die App ihre eigene Antwort erkennt. Nicht geheim, nur jedes Mal anders.
fn nummer() -> String {
    const Z: &[u8; 36] = b"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    let mut n = std::hash::RandomState::new().build_hasher().finish();
    (0..8)
        .map(|_| {
            let c = Z[(n % 36) as usize] as char;
            n /= 36;
            c
        })
        .collect()
}

fn zeile(nummer: &str, wort: Wort) -> String {
    format!("PIXELOS-AUFTRAG 1 {nummer} {}\r\n", wort.text())
}

/// Visitenkarte der Kamera: Version von PixelOS, wenn sie Aufträge versteht
fn version_aus(text: &str) -> Option<String> {
    match text.split_whitespace().collect::<Vec<_>>()[..] {
        ["PIXELOS", v, "AUFTRAG", "1"] => Some(v.to_string()),
        _ => None,
    }
}
pub fn version(ort: &Path) -> Option<String> {
    version_aus(&std::fs::read_to_string(ort.join("PIXELOS/KAMERA.TXT")).ok()?)
}

/// Ab PixelOS 1.0.4 installiert die Kamera Updates auf Zuruf
pub fn installiert_selbst(version: &str) -> bool {
    pruefen::zahlen(version) >= vec![1, 0, 4]
}

/// Wie ein Update ausging, wenn es nicht geklappt hat. im_menue: Die Kamera zeigt das grüne Menü, dort geht es von Hand weiter.
#[derive(Clone, PartialEq, Debug)]
pub struct Panne {
    pub text: String,
    pub im_menue: bool,
}

/// Schickt die Kamera los, ein Update einzuspielen, das schon auf der Karte liegt. Ergebnis: die Version, die jetzt drauf ist.
pub fn updaten(ort: &Path, art: Art, auswerfen: &dyn Fn(&Path) -> Erg<()>, warten: &dyn Fn() -> Danach) -> Result<String, Panne> {
    let panne = |text: &str, im_menue| Err(Panne { text: text.into(), im_menue });
    let n = nummer();
    abschicken(ort, &n, Wort::Update(art), auswerfen).map_err(|text| Panne { text, im_menue: false })?;
    let (k, im_menue) = match warten() {
        Danach::Karte(k) => (k, false),
        Danach::KarteImMenue(k) => (k, true),
        Danach::Rettungsmenue => return panne("Die Kamera ist noch im Rettungsmenü. Schau auf ihr Display.", true),
        Danach::Nichts => return panne("Die Kamera meldet sich nicht. Schau auf ihr Display. Fragt sie nach USB, ist das Update fertig.", false),
    };
    let text = std::fs::read_to_string(k.join("PIXELOS/ANTWORT.TXT")).unwrap_or_default();
    let mut t = text.trim().splitn(3, ' ');
    match (t.next() == Some(&n), t.next(), t.next().unwrap_or("")) {
        (true, Some("OK"), v) => Ok(v.into()),
        (true, Some("FEHLER"), grund) if im_menue => Err(Panne { text: format!("Das Update hat nicht geklappt: {grund}. Mach es im grünen Menü noch einmal."), im_menue }),
        (true, Some("FEHLER"), grund) => Err(Panne { text: format!("Das Update hat nicht geklappt: {grund}. Auf der Kamera läuft noch das alte."), im_menue }),
        (true, Some("UNBEKANNT"), _) => panne("Das kann dein PixelOS noch nicht. Nimm diesmal den Weg von Hand.", false),
        (true, Some("LAEUFT"), _) => panne("Deine Recovery kann das noch nicht, erst ab „Update 10“. Mach diesmal an der Kamera weiter.", im_menue),
        _ => panne("Die Kamera hat nicht geantwortet. Schau im grünen Menü nach, ob das Update drauf ist.", im_menue),
    }
}

/// None: Das ist nicht die Antwort auf diesen Auftrag. Nach OK steht die Version oder der Name des neuen Backups.
fn antwort(text: &str, nummer: &str) -> Option<Erg<String>> {
    let mut t = text.split_whitespace();
    (t.next()? == nummer).then(|| match t.next() {
        Some("OK") => Ok(t.next().unwrap_or("").into()),
        Some("UNBEKANNT") => Err("Das kann dein PixelOS noch nicht. Installiere zuerst das neueste Update.".into()),
        _ => Err("Die Kamera konnte das nicht ausführen. Schau auf ihr Display.".into()),
    })
}

fn abschicken(ort: &Path, nummer: &str, wort: Wort, auswerfen: &dyn Fn(&Path) -> Erg<()>) -> Erg<()> {
    let ziel = ort.join("PIXELOS/AUFTRAG.TXT");
    karte::sichern(&ziel, zeile(nummer, wort).as_bytes()).map_err(|_| "Der Auftrag ließ sich nicht schreiben. Wähle an der Kamera im USB-Modus „Lesen und schreiben“.".to_string())?;
    auswerfen(ort).inspect_err(|_| {
        let _ = std::fs::remove_file(&ziel); // sonst läuft er erst beim nächsten Auswerfen
    })
}

/// Ergebnis: wo die Karte wieder steckt und was die Kamera geantwortet hat. None: Sie ist im Rettungsmenü.
/// `auswerfen` wirft die Karte richtig aus, `warten` sieht danach eine Weile nach, was die Kamera macht.
pub fn schicken(ort: &Path, wort: Wort, auswerfen: &dyn Fn(&Path) -> Erg<()>, warten: &dyn Fn() -> Danach) -> Erg<Option<(PathBuf, String)>> {
    let n = nummer();
    abschicken(ort, &n, wort, auswerfen)?;
    match warten() {
        Danach::Rettungsmenue if wort == Wort::Rettung => Ok(None),
        Danach::Karte(k) => {
            let text = std::fs::read_to_string(k.join("PIXELOS/ANTWORT.TXT")).unwrap_or_default();
            match antwort(&text, &n) {
                // Ein OK heißt beim Rettungsmenü nur „ich versuche es“: Kommt die Karte zurück, hat es nicht geklappt
                Some(Ok(_)) if wort == Wort::Rettung => Err("Die Kamera konnte das Rettungsmenü nicht öffnen. Nimm den Weg mit HOCH beim Einschalten.".into()),
                Some(Err(_)) if wort == Wort::Sichern && text.contains(" FEHLER ") => Err("Das Backup hat nicht geklappt. Auf der Karte müssen mindestens 3 MB frei sein.".into()),
                Some(e) => e.map(|t| Some((k, t))),
                None => Err("Die Kamera hat nicht geantwortet. Zieh das Kabel ab, steck es wieder an und versuch es noch einmal.".into()),
            }
        }
        _ => Err("Die Kamera meldet sich nicht. Schau auf ihr Display. Im Zweifel: Kabel ab, ausschalten, neu anstecken.".into()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    /// Dieselben Zeilen prüft genesis/tests/host_test.c
    #[test]
    fn worte() {
        assert_eq!(zeile("ABCD1234", Wort::Hallo), "PIXELOS-AUFTRAG 1 ABCD1234 HALLO\r\n");
        assert_eq!(zeile("00000000", Wort::Rettung), "PIXELOS-AUFTRAG 1 00000000 RETTUNG\r\n");
        assert_eq!(zeile("00000000", Wort::Update(Art::PixelOs)), "PIXELOS-AUFTRAG 1 00000000 UPDATE\r\n");
        assert_eq!(zeile("00000000", Wort::Update(Art::Recovery)), "PIXELOS-AUFTRAG 1 00000000 RECOVERY\r\n");
        assert!(["1.0.4", "1.0.10", "1.1", "2.0"].iter().all(|v| installiert_selbst(v)) && !["", "1.0.3", "1.0", "0.9.13"].iter().any(|v| installiert_selbst(v)));
        let (a, b) = (nummer(), nummer());
        assert!(a != b && a.len() == 8 && a.chars().all(|c| c.is_ascii_digit() || c.is_ascii_uppercase()));
        assert_eq!(version_aus("PIXELOS 1.0.2 AUFTRAG 1\r\n").as_deref(), Some("1.0.2"));
        assert!(["", "PIXELOS 1.0.2", "PIXELOS 9 AUFTRAG 2", "x PIXELOS 1 AUFTRAG 1"].iter().all(|t| version_aus(t).is_none()));
        assert_eq!(antwort("ABCD1234 OK 1.0.2\r\n", "ABCD1234"), Some(Ok("1.0.2".into())));
        assert!(antwort("ABCD1234 UNBEKANNT 1.0.2\r\n", "ABCD1234").unwrap().is_err() && antwort("ABCD1234 FEHLER 1.0.2", "ABCD1234").unwrap().is_err() && antwort("ABCD1234", "ABCD1234").unwrap().is_err());
        assert!(antwort("", "ABCD1234").is_none() && antwort("ABCD1235 OK 1.0.2\r\n", "ABCD1234").is_none());
    }

    fn ordner(name: &str) -> PathBuf {
        let o = std::env::temp_dir().join(format!("pixelos-auftrag-{name}-{}", std::process::id()));
        fs::create_dir_all(o.join("PIXELOS")).unwrap();
        o
    }

    #[test]
    fn hin_und_zurueck() {
        let o = ordner("hin");
        let (a, b) = (o.join("PIXELOS/AUFTRAG.TXT"), o.join("PIXELOS/ANTWORT.TXT"));
        let kamera = |wort: &'static str| {
            let (a, b) = (a.clone(), b.clone());
            move |_: &Path| {
                let t = fs::read_to_string(&a).unwrap();
                fs::remove_file(&a).unwrap();
                fs::write(&b, format!("{} {wort} 1.0.2\r\n", t.split(' ').nth(2).unwrap())).unwrap();
                Ok(())
            }
        };
        let da = || Danach::Karte(o.clone());
        assert_eq!(schicken(&o, Wort::Hallo, &kamera("OK"), &da), Ok(Some((o.clone(), "1.0.2".into()))));
        assert!(schicken(&o, Wort::Sichern, &kamera("FEHLER"), &da).unwrap_err().contains("3 MB") && schicken(&o, Wort::Sichern, &kamera("UNBEKANNT"), &da).unwrap_err().contains("Update"));
        assert!(schicken(&o, Wort::Hallo, &kamera("UNBEKANNT"), &da).unwrap_err().contains("Update"));
        assert!(schicken(&o, Wort::Hallo, &|_| Ok(()), &da).unwrap_err().contains("nicht geantwortet")); // alte Antwort liegt noch da
        assert!(schicken(&o, Wort::Hallo, &kamera("OK"), &|| Danach::Nichts).is_err());
        assert_eq!(schicken(&o, Wort::Rettung, &kamera("OK"), &|| Danach::Rettungsmenue), Ok(None));
        assert!(schicken(&o, Wort::Rettung, &kamera("OK"), &da).is_err() && schicken(&o, Wort::Rettung, &kamera("FEHLER"), &da).is_err());
        assert!(schicken(&o, Wort::Hallo, &|_| Err("zu".into()), &da).unwrap_err() == "zu" && !a.exists()); // nichts bleibt liegen
        let (menue, art) = (|| Danach::KarteImMenue(o.clone()), Art::PixelOs);
        assert_eq!(updaten(&o, art, &kamera("OK"), &da), Ok("1.0.2".into()));
        let panne = |w, d: &dyn Fn() -> Danach| updaten(&o, art, &kamera(w), d).unwrap_err();
        assert!(panne("LAEUFT", &menue).text.contains("Update 10") && panne("LAEUFT", &menue).im_menue && !panne("UNBEKANNT", &da).im_menue);
        assert!(panne("FEHLER", &da).text.contains("1.0.2. Auf der Kamera läuft noch") && panne("FEHLER", &menue).im_menue);
        assert!(panne("OK", &|| Danach::Nichts).text.contains("meldet sich nicht") && updaten(&o, art, &|_| Ok(()), &da).is_err());
        fs::remove_dir_all(&o).unwrap();
        assert!(schicken(&o, Wort::Hallo, &kamera("OK"), &da).unwrap_err().contains("Lesen und schreiben"));
    }

    /// Mit dem echten PixelOS im Simulator. PIXELOS_SIMULATOR: Befehl, der AUFTRAG.TXT aus dem Ordner (1. Argument) in die
    /// Kamera bringt, auswirft und ANTWORT.TXT zurücklegt; 2. Argument ist das Wort.
    #[test]
    fn mit_simulator() {
        let Ok(befehl) = std::env::var("PIXELOS_SIMULATOR") else { return };
        for wort in [Wort::Hallo, Wort::Rettung, Wort::Sichern] {
            let o = ordner(wort.text());
            let lauf = |p: &Path| std::process::Command::new(&befehl).arg(p).arg(wort.text()).status().unwrap().success().then_some(()).ok_or("Simulator".to_string());
            let warten = || if o.join("RETTUNGSMENUE").exists() { Danach::Rettungsmenue } else { Danach::Karte(o.clone()) };
            let erg = schicken(&o, wort, &lauf, &warten).unwrap();
            let v = version(&o).unwrap();
            match wort {
                Wort::Hallo => assert_eq!(erg, Some((o.clone(), v))),
                Wort::Rettung => assert_eq!(erg, None),
                Wort::Sichern => {
                    let pc = karte::Ordner { bilder: o.join("pc"), backups: o.join("pc") };
                    let name = karte::neues_backup(&o, &erg.unwrap().1, &pc, &mut |_| {}).unwrap();
                    assert!(name.starts_with("PIXI0001-PixelOS-") && fs::read(pc.backups.join(name)).unwrap() == fs::read(o.join("flash.bin")).unwrap());
                }
                Wort::Update(_) => unreachable!(),
            }
            fs::remove_dir_all(&o).unwrap();
        }
        for (art, menue) in [(Art::PixelOs, false), (Art::Recovery, false), (Art::PixelOs, true)] {
            let wort = Wort::Update(art).text();
            let o = ordner(wort);
            let lauf = |p: &Path| std::process::Command::new(&befehl).arg(p).arg(if menue { "ALT" } else { wort }).status().unwrap().success().then_some(()).ok_or("Simulator".to_string());
            let warten = || if menue { Danach::KarteImMenue(o.clone()) } else { Danach::Karte(o.clone()) };
            let erg = updaten(&o, art, &lauf, &warten);
            match (art, menue) {
                (_, true) => assert!(erg.unwrap_err().text.contains("Update 10")),
                (Art::PixelOs, _) => assert_eq!(erg.ok(), version(&o)),
                _ => assert!(erg.is_ok()),
            }
            fs::remove_dir_all(&o).unwrap();
        }
    }
}
