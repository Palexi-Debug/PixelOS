//! Was die App sich merkt: eine kleine Textdatei mit "name=wert" je Zeile.
use crate::karte::Ordner;
use std::path::{Path, PathBuf};

#[derive(Clone, Debug, PartialEq)]
pub struct Optionen {
    /// None = der übliche Platz
    pub bilder: Option<PathBuf>,
    pub backups: Option<PathBuf>,
    /// Neue Aufnahmen holen, sobald die Karte steckt
    pub gleich_holen: bool,
    /// Claude macht im Leerlauf etwas
    pub lebhaft: bool,
    /// Anleitung nach dem Kopieren eines Updates von selbst zeigen
    pub anleitung: bool,
    /// Beim Start bei GitHub nach Updates sehen
    pub online: bool,
    pub kachel: f32,
}

impl Default for Optionen {
    fn default() -> Self {
        Optionen { bilder: None, backups: None, gleich_holen: false, lebhaft: true, anleitung: true, online: true, kachel: 168.0 }
    }
}

/// Hier merkt sich die App Dinge
pub fn ordner() -> Option<PathBuf> {
    if let Some(d) = std::env::var_os("PIXELOS_DEMO") {
        return Some(d.into());
    }
    let ort = if cfg!(target_os = "macos") { std::env::home_dir().map(|h| h.join("Library/Application Support")) } else if cfg!(windows) { std::env::var_os("APPDATA").map(PathBuf::from) } else { std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).or_else(|| Some(std::env::home_dir()?.join(".config"))) };
    Some(ort?.join("pixelos-desktop"))
}
/// Hier sucht die App nach Updates, Flash-Paketen und NEUES.txt: neben sich und in ihrem eigenen Ordner
pub fn neben() -> Vec<PathBuf> {
    std::env::current_exe().ok().and_then(|p| daneben(&p)).into_iter().chain(ordner()).chain(crate::github::ordner()).collect()
}
/// Am Mac steckt das Programm in „PixelOS Companion.app/Contents/MacOS“. Daneben heißt dort: neben dem .app.
fn daneben(programm: &Path) -> Option<PathBuf> {
    let o = programm.parent()?;
    let app = o.ancestors().nth(2).filter(|a| o.ends_with("Contents/MacOS") && a.extension().is_some_and(|e| e == "app"));
    app.map_or(Some(o), Path::parent).map(Path::to_path_buf)
}
fn datei() -> Option<PathBuf> {
    Some(ordner()?.join("einstellungen.txt"))
}

impl Optionen {
    pub fn laden() -> Optionen {
        datei().and_then(|d| std::fs::read_to_string(d).ok()).map_or_else(Optionen::default, |t| Optionen::lesen(&t))
    }

    fn lesen(t: &str) -> Optionen {
        let mut o = Optionen::default();
        for (n, w) in t.lines().filter_map(|z| z.split_once('=')) {
            match n {
                "bilder" if !w.is_empty() => o.bilder = Some(w.into()),
                "backups" if !w.is_empty() => o.backups = Some(w.into()),
                "gleich_holen" => o.gleich_holen = w == "ja",
                "lebhaft" => o.lebhaft = w != "nein",
                "anleitung" => o.anleitung = w != "nein",
                "online" => o.online = w != "nein",
                "kachel" => o.kachel = w.parse().ok().filter(|k| (110.0..=360.0).contains(k)).unwrap_or(o.kachel),
                _ => {}
            }
        }
        o
    }

    fn text(&self) -> String {
        let p = |p: &Option<PathBuf>| p.as_ref().map(|p| p.display().to_string()).unwrap_or_default();
        let ja = |b| if b { "ja" } else { "nein" };
        format!("bilder={}\nbackups={}\ngleich_holen={}\nlebhaft={}\nanleitung={}\nonline={}\nkachel={}\n", p(&self.bilder), p(&self.backups), ja(self.gleich_holen), ja(self.lebhaft), ja(self.anleitung), ja(self.online), self.kachel.round())
    }

    pub fn sichern(&self) -> Result<(), String> {
        let d = datei().ok_or("Kein Platz für die Einstellungen gefunden.")?;
        d.parent().map_or(Ok(()), std::fs::create_dir_all).and_then(|()| std::fs::write(&d, self.text())).map_err(|e| format!("Die Einstellungen ließen sich nicht speichern: {e}"))
    }

    pub fn ordner(&self) -> Ordner {
        let o = Ordner::finden();
        Ordner { bilder: self.bilder.clone().unwrap_or(o.bilder), backups: self.backups.clone().unwrap_or(o.backups) }
    }
}

/// In einem gewählten Ordner bekommt die App einen eigenen, sonst zeigte sie alle fremden Bilder darin mit an.
pub fn eigener(gewaehlt: &Path, name: &str) -> PathBuf {
    if gewaehlt.file_name().is_some_and(|n| n == name) { gewaehlt.into() } else { gewaehlt.join(name) }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn neben_der_app() {
        assert_eq!(daneben(Path::new("/x/y/pixelos")), Some("/x/y".into()));
        assert_eq!(daneben(Path::new("/x/PixelOS Companion.app/Contents/MacOS/pixelos")), Some("/x".into()));
        assert_eq!(daneben(Path::new("/x/Contents/MacOS/pixelos")), Some("/x/Contents/MacOS".into()));
    }

    #[test]
    fn hin_und_zurueck() {
        let o = Optionen { bilder: Some("/a b/PixelOS".into()), backups: None, gleich_holen: true, lebhaft: false, anleitung: false, online: false, kachel: 200.0 };
        assert_eq!(Optionen::lesen(&o.text()), o);
        assert_eq!(Optionen::lesen("kaputt\nkachel=99999\nlebhaft=\n=\n"), Optionen::default());
        assert_eq!(eigener(Path::new("/x"), "PixelOS"), Path::new("/x/PixelOS"));
        assert_eq!(eigener(Path::new("/x/PixelOS"), "PixelOS"), Path::new("/x/PixelOS"));
    }
}
