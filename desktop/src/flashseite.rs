//! Seite „Kamera flashen“ (Beta): führt durch Prüfen, Backup, Schreiben und Fehler.
use crate::flash::{Inhalt, Nachricht, Offen, Paket, Schritt, Vorgang, Ziel, laden};
use crate::karte::Sicherung;
use crate::leitung::{Geraet, gesehen};
use crate::teile::*;
use crate::welt::{GELB, GRUEN, GRUND, LEISE, LINIE, ROT, TAFEL, TEXT, rgb};
use eframe::egui::{self, Align2, Color32, Pos2, Rect, Sense, Ui, Vec2, pos2, vec2};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

enum Lage {
    Start,
    Laeuft(Schritt),
    Bereit(PathBuf, Inhalt),
    Fertig(Inhalt),
    /// Text, und ob die Kamera schon halb beschrieben ist
    Fehler(String, bool),
}

/// Was die Seite von der App möchte
#[derive(PartialEq, Debug)]
pub enum Wunsch {
    Nichts,
    Zurueck,
    PaketWaehlen,
}

pub struct Flashseite {
    paket: Option<Paket>,
    paket_fehler: Option<String>,
    /// false = PixelOS drauf, true = zurück auf Original
    heim: bool,
    backup: Option<PathBuf>,
    lage: Lage,
    vorgang: Option<Vorgang>,
    haken: [bool; 2],
    da: Vec<(String, Geraet)>,
    geschaut: Option<Instant>,
    offen: bool,
}

impl Flashseite {
    pub fn neu() -> Flashseite {
        Flashseite { paket: None, paket_fehler: None, heim: false, backup: None, lage: Lage::Start, vorgang: None, haken: [false; 2], da: Vec::new(), geschaut: None, offen: false }
    }

    /// Hier darf das Fenster nicht zugehen
    pub fn schreibt(&self) -> bool {
        matches!(self.lage, Lage::Laeuft(Schritt::Schreiben(..) | Schritt::Nachlesen(_) | Schritt::Warten(_)))
    }

    pub fn paket_laden(&mut self, p: &Path) {
        match laden(p) {
            Ok(k) => (self.paket, self.paket_fehler) = (Some(k), None),
            Err(e) => self.paket_fehler = Some(e),
        }
    }

    pub fn zuhoeren(&mut self) {
        while let Some(n) = self.vorgang.as_ref().and_then(|v| v.nachricht.try_recv().ok()) {
            self.lage = match n {
                Nachricht::Schritt(s) => Lage::Laeuft(s),
                Nachricht::Bereit(p, i) => {
                    self.haken = [false; 2];
                    Lage::Bereit(p, i)
                }
                Nachricht::Fertig(i) => Lage::Fertig(i),
                Nachricht::Fehler(t, g) => Lage::Fehler(t, g),
            };
            if matches!(self.lage, Lage::Fertig(_) | Lage::Fehler(..)) {
                self.vorgang = None;
                self.geschaut = None;
            }
        }
    }

    fn schauen(&mut self, ctx: &egui::Context) {
        ctx.request_repaint_after(Duration::from_millis(1000));
        if self.geschaut.is_some_and(|t| t.elapsed() < Duration::from_millis(900)) {
            return;
        }
        if self.geschaut.is_none() {
            self.offen = Offen::hier().is_some_and(|o| o.lesen().is_some());
            if self.paket.is_none() {
                self.paket = Paket::finden().map(|p| p.1);
            }
        }
        (self.da, self.geschaut) = (gesehen(), Some(Instant::now()));
        #[cfg(debug_assertions)]
        if std::env::var_os("PIXELOS_FLASH_HELFER").is_some() {
            self.da = vec![("nachbau".into(), Geraet::Original)];
        }
    }

    fn starten(&mut self, ctx: &egui::Context, ziel: Ziel, backups: &Path) {
        if let Some(p) = &self.paket {
            self.lage = Lage::Laeuft(Schritt::Suchen);
            self.vorgang = Some(Vorgang::starten(ctx.clone(), ziel, p.clone(), backups.into()));
        }
    }

    pub fn zeigen(&mut self, ui: &mut Ui, r: Rect, backups: &[Sicherung], ordner: &Path, frei: bool) -> Wunsch {
        let ctx = ui.ctx().clone();
        let mut wunsch = Wunsch::Nichts;
        let b = r.width().min(1040.0);
        let f = Rect::from_min_size(pos2(r.center().x - b / 2.0 + 28.0, r.top() + 32.0), vec2(b - 56.0, r.height() - 56.0));
        let p = ui.painter().clone();
        let t = p.text(f.min, Align2::LEFT_TOP, "Kamera flashen", fett(24.0), TEXT);
        let beta = Rect::from_min_size(pos2(t.right() + 14.0, t.top() + 6.0), vec2(52.0, 22.0));
        p.rect_filled(beta, 0.0, GELB);
        p.text(beta.center(), Align2::CENTER_CENTER, "BETA", fett(13.0), GRUND);
        let kb = knopf_breite(ui, "Zu den Backups");
        if knopf(ui, Rect::from_min_size(pos2(f.right() - kb, f.top()), vec2(kb, 36.0)), "Zu den Backups", false, true) {
            wunsch = Wunsch::Zurueck;
        }
        let k = Rect::from_min_max(f.min + vec2(0.0, 56.0), f.max);
        p.rect_filled(k, 0.0, rgb(17, 23, 29));
        let i = k.shrink(24.0);
        match &self.lage {
            Lage::Start => {
                self.schauen(&ctx);
                self.start(ui, i, backups, ordner, frei, &mut wunsch);
            }
            Lage::Laeuft(s) => {
                let s = s.clone();
                self.laeuft(ui, i, &s);
            }
            Lage::Bereit(p, was) => {
                let (p, was) = (p.clone(), *was);
                self.bereit(ui, i, &p, was);
            }
            Lage::Fertig(was) => {
                let heim = *was != Inhalt::PixelOs;
                self.fertig(ui, i, heim);
            }
            Lage::Fehler(t, g) => {
                let (t, g) = (t.clone(), *g);
                self.fehler(ui, i, &t, g, ordner);
            }
        }
        wunsch
    }

    fn start(&mut self, ui: &mut Ui, r: Rect, backups: &[Sicherung], ordner: &Path, frei: bool, wunsch: &mut Wunsch) {
        let p = ui.painter().clone();
        let (x, w) = (r.left(), r.width());
        let mut y = r.top();
        if self.offen {
            y += ueberschrift(&p, pos2(x, y), "Hier ist noch etwas offen", w);
            y += punkt(&p, pos2(x, y), "Beim letzten Mal wurde das Flashen unterbrochen. Die Kamera startet erst wieder, wenn es zu Ende ist.", GELB, w);
            y += punkt(&p, pos2(x, y), "Steck die Kamera an und klick auf „Weitermachen“. Es geht genau dort weiter, wo es aufgehört hat.", TEXT, w);
            y += self.kamera_zeile(&p, pos2(x, y), w);
            y += self.paket_zeile(&p, pos2(x, y), w);
            let l = [("Weitermachen", true, self.paket.is_some() && frei), ("Paket auswählen", false, true), ("Andere Kamera", false, true)];
            match knoepfe(ui, pos2(x, y + 14.0), w, &l) {
                Some(0) => self.starten(&ui.ctx().clone(), Ziel::Weiter, ordner),
                Some(2) => self.offen = false, // beim nächsten Öffnen der App ist es wieder da
                Some(_) => *wunsch = Wunsch::PaketWaehlen,
                None => {}
            }
            return;
        }
        match knoepfe(ui, pos2(x, y), w, &[("PixelOS auf die Kamera", !self.heim, true), ("Zurück auf Original", self.heim, true)]) {
            Some(0) => self.heim = false,
            Some(_) => self.heim = true,
            None => {}
        }
        y += 58.0;
        let text = if self.heim { "Schreibt ein Backup mit der Original-Firmware zurück. Es muss von genau dieser Kamera sein." } else { "Für eine Kamera, auf der noch die Original-Firmware läuft. Für neue Versionen brauchst du das nicht, dafür gibt es die Seite „Update“." };
        y += absatz(&p, pos2(x, y), text, 15.0, LEISE, w.min(760.0)) + 16.0;
        y += self.kamera_zeile(&p, pos2(x, y), w);
        y += self.paket_zeile(&p, pos2(x, y), w);
        let mut bereit = self.paket.is_some() && !self.da.is_empty() && frei;
        if self.heim {
            let l: Vec<&Sicherung> = backups.iter().filter(|b| b.inhalt == "Original").collect();
            if !l.iter().any(|b| Some(&b.ort) == self.backup.as_ref()) {
                self.backup = if l.len() == 1 { Some(l[0].ort.clone()) } else { None };
            }
            bereit &= self.backup.is_some();
            if l.is_empty() {
                y += punkt(&p, pos2(x, y), "An diesem PC liegt kein Backup mit Original-Firmware.", ROT, w);
            } else {
                y += punkt(&p, pos2(x, y), if l.len() > 1 { "Welches Backup gehört zu dieser Kamera?" } else { "Dieses Backup kommt drauf:" }, TEXT, w);
                for b in l.iter().rev().take(4) {
                    let z = Rect::from_min_size(pos2(x + 16.0, y), vec2(w - 16.0, 28.0));
                    let a = ui.interact(z, ui.scope_id().with(&b.ort), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                    let an = self.backup.as_ref() == Some(&b.ort);
                    a.widget_info(|| egui::WidgetInfo::selected(egui::Role::RadioButton, true, an, &b.name));
                    let q = Rect::from_min_size(z.min + vec2(0.0, 6.0), Vec2::splat(16.0));
                    rahmen(&p, q, 2.0, if an { GRUEN } else { LEISE });
                    if an {
                        p.rect_filled(q.shrink(4.0), 0.0, GRUEN);
                    }
                    zeile(&p, z.min + vec2(28.0, 4.0), &b.name, norm(14.0), if an || a.hovered() { TEXT } else { LEISE }, w - 60.0);
                    hat_fokus(ui, &a);
                    if a.clicked() {
                        self.backup = Some(b.ort.clone());
                    }
                    y += 30.0;
                }
            }
        }
        y += punkt(&p, pos2(x, y + 4.0), "Zuerst wird nur gelesen und ein Backup gemacht. Geschrieben wird erst, wenn du danach noch einmal Ja sagst.", TEXT, w) + 4.0;
        y += punkt(&p, pos2(x, y), if cfg!(windows) { "Windows fragt gleich, ob die App Änderungen vornehmen darf. Ohne dein Ja kommt sie nicht direkt an die Kamera." } else { "Das System fragt gleich nach deinem Passwort. Ohne kommt die App nicht direkt an die Kamera." }, TEXT, w);
        match knoepfe(ui, pos2(x, y + 14.0), w, &[("Prüfen und sichern", true, bereit), ("Paket auswählen", false, true)]) {
            Some(0) => {
                let ziel = if self.heim { Ziel::Original(self.backup.clone().unwrap_or_default()) } else { Ziel::PixelOs };
                self.starten(&ui.ctx().clone(), ziel, ordner);
            }
            Some(_) => *wunsch = Wunsch::PaketWaehlen,
            None => {}
        }
    }

    fn kamera_zeile(&self, p: &egui::Painter, o: Pos2, w: f32) -> f32 {
        let (t, c) = match self.da.as_slice() {
            _ if !cfg!(any(target_os = "linux", windows)) => ("Das geht nur unter Linux und Windows.", ROT),
            [(_, Geraet::Original)] => ("Kamera gefunden, mit Original-Firmware.", GRUEN),
            [(_, Geraet::Lader)] => ("Kamera gefunden, sie wartet im Flash-Modus.", GRUEN),
            [] if self.heim || self.offen => ("Keine Kamera im Flash-Modus. Schalte sie aus, halte den AUSLÖSER, schalte sie ein und steck sie an.", GELB),
            [] => ("Keine passende Kamera gefunden. Schalte sie ein und steck sie mit einem Datenkabel an.", GELB),
            _ => ("Es stecken mehrere Kameras. Bitte nur eine anstecken.", ROT),
        };
        punkt(p, o, t, c, w)
    }

    fn paket_zeile(&self, p: &egui::Painter, o: Pos2, w: f32) -> f32 {
        let (t, c) = match (&self.paket_fehler, &self.paket) {
            (Some(e), _) => (e.clone(), ROT),
            (_, Some(k)) => (format!("Flash-Paket {}: PixelOS {}, Recovery {}", k.version, k.pixelos, k.recovery.replace("Update ", "")), GRUEN),
            _ => ("Das Flash-Paket fehlt noch. Leg die Datei „PixelOS-….PXF“ neben die App oder wähle sie aus.".into(), GELB),
        };
        punkt(p, o, &t, c, w)
    }

    fn laeuft(&mut self, ui: &mut Ui, r: Rect, s: &Schritt) {
        let p = ui.painter().clone();
        let (x, w) = (r.left(), r.width());
        let (titel, anteil, text) = match s {
            Schritt::Suchen => ("Verbinde mit der Kamera", None, "Der Bildschirm der Kamera darf dabei dunkel werden.".to_string()),
            Schritt::Lesen(n, a) => ("Lese die Kamera aus", Some((*n as f32 - 1.0 + a) / 2.0), format!("Durchgang {n} von 2. Dabei wird nichts verändert.")),
            Schritt::Schreiben(i, n) => ("Schreibe", Some(*i as f32 / (*n).max(1) as f32), format!("Teil {i} von {n}. Jeder wird gleich nachgelesen.")),
            Schritt::Nachlesen(a) => ("Prüfe alles noch einmal", Some(*a), "Gleich fertig.".into()),
            Schritt::Warten(t) => ("Verbindung verloren", None, format!("Lass die Kamera angesteckt oder steck sie wieder an. Ich mache von selbst weiter.\nGrund: {t}")),
        };
        let mut y = r.top();
        y += ueberschrift(&p, pos2(x, y), titel, w);
        y += absatz(&p, pos2(x, y), &text, 15.0, LEISE, w) + 22.0;
        let balken = Rect::from_min_size(pos2(x, y), vec2(w, 34.0));
        p.rect_filled(balken, 0.0, TAFEL);
        match anteil {
            Some(a) => {
                p.rect_filled(Rect::from_min_size(balken.min, vec2(w * a.clamp(0.0, 1.0), 34.0)), 0.0, GRUEN);
                pixel(&p, balken.max + vec2(-90.0, 16.0), &format!("{:3.0}%", (a * 100.0).floor()), 4.0, TEXT);
            }
            None => {
                let t = ui.input(|i| i.time) as f32;
                let q = (t * 6.0).floor() / 6.0 * 0.5 % 1.0;
                p.rect_filled(Rect::from_min_size(balken.min + vec2((w - 120.0) * q, 0.0), vec2(120.0, 34.0)), 0.0, if matches!(s, Schritt::Warten(_)) { GELB } else { GRUEN });
                ui.ctx().request_repaint_after(Duration::from_millis(80));
            }
        }
        y += 90.0;
        if matches!(s, Schritt::Schreiben(..) | Schritt::Nachlesen(_)) {
            y += punkt(&p, pos2(x, y), "Kabel dran lassen und die Kamera nicht ausschalten.", ROT, w);
            y += punkt(&p, pos2(x, y), "Reißt die Verbindung doch ab, macht die App danach dort weiter, wo sie war.", TEXT, w);
        }
        if matches!(s, Schritt::Suchen | Schritt::Warten(_)) && knoepfe(ui, pos2(x, y + 14.0), w, &[("Abbrechen", false, true)]).is_some() && let Some(v) = &self.vorgang {
            v.stopp();
        }
    }

    fn bereit(&mut self, ui: &mut Ui, r: Rect, backup: &Path, was: Inhalt) {
        let p = ui.painter().clone();
        let (x, w) = (r.left(), r.width());
        let mut y = r.top();
        y += ueberschrift(&p, pos2(x, y), "Backup ist sicher. Jetzt schreiben?", w);
        y += punkt(&p, pos2(x, y), &format!("Zweimal gelesen, beide gleich. Gespeichert als {}", backup.file_name().unwrap_or_default().to_string_lossy()), GRUEN, w);
        y += match was {
            Inhalt::Original(true) => punkt(&p, pos2(x, y), "Die Kamera hat genau die Firmware, die wir kennen.", GRUEN, w),
            Inhalt::Original(false) => punkt(&p, pos2(x, y), "Platine und Display passen, aber die Firmware ist eine andere als bei unserer Kamera. Das hat noch niemand ausprobiert.", GELB, w),
            Inhalt::PixelOs => punkt(&p, pos2(x, y), "Auf der Kamera ist PixelOS. Fotos im Speicher der Kamera sind danach nur noch in diesem Backup.", TEXT, w),
            _ => punkt(&p, pos2(x, y), "Die Kamera ist gerade nicht startfähig. Das Backup oben ist deshalb kein vollständiges.", GELB, w),
        };
        y += punkt(&p, pos2(x, y), "Das ist eine Beta. Geht es schief, startet die Kamera im schlimmsten Fall nicht mehr, und man muss sie aufschrauben.", ROT, w) + 8.0;
        for (i, (t, u)) in [("Der Akku ist voll und das Kabel sitzt fest", "Ein paar Minuten lang darf nichts wackeln"), ("Ich habe verstanden, was schiefgehen kann", "Und ich will es trotzdem machen")].into_iter().enumerate() {
            if schalter(ui, Rect::from_min_size(pos2(x, y), vec2(w.min(620.0), 58.0)), t, u, self.haken[i]) {
                self.haken[i] = !self.haken[i];
            }
            y += 62.0;
        }
        let t = if self.heim { "Original zurückschreiben" } else { "Jetzt flashen" };
        match knoepfe(ui, pos2(x, y + 14.0), w, &[(t, true, self.haken == [true; 2]), ("Doch nicht", false, true)]) {
            Some(0) => {
                self.lage = Lage::Laeuft(Schritt::Suchen);
                if let Some(v) = &self.vorgang {
                    v.ja();
                }
            }
            Some(_) => {
                self.vorgang = None; // damit hört der Hintergrund auf, geschrieben ist nichts
                self.geschaut = None;
                self.lage = Lage::Fehler("Es wurde nichts verändert, das Backup bleibt liegen. Schalte die Kamera aus und wieder ein, dann läuft sie wie vorher.".into(), false);
            }
            None => {}
        }
    }

    fn fertig(&mut self, ui: &mut Ui, r: Rect, heim: bool) {
        let p = ui.painter().clone();
        let (x, w) = (r.left(), r.width());
        let mut y = r.top();
        haken(&p, Rect::from_min_size(pos2(x, y), Vec2::splat(56.0)), GRUEN);
        y += 66.0;
        y += ueberschrift(&p, pos2(x, y), if heim { "Die Original-Firmware ist wieder drauf" } else { "PixelOS ist auf der Kamera" }, w);
        y += punkt(&p, pos2(x, y), "Alles wurde zurückgelesen und stimmt.", GRUEN, w);
        y += punkt(&p, pos2(x, y), "Zieh das Kabel ab. Schalte die Kamera aus und wieder ein.", TEXT, w);
        if !heim {
            y += punkt(&p, pos2(x, y), "Für Updates und DOOM kommen die Dateien auf die Karte: Seite „Update“.", TEXT, w);
        }
        if knoepfe(ui, pos2(x, y + 14.0), w, &[("Alles klar", true, true)]).is_some() {
            (self.lage, self.geschaut) = (Lage::Start, None);
        }
    }

    fn fehler(&mut self, ui: &mut Ui, r: Rect, text: &str, geschrieben: bool, ordner: &Path) {
        let p = ui.painter().clone();
        let (x, w) = (r.left(), r.width());
        let mut y = r.top();
        y += ueberschrift(&p, pos2(x, y), if geschrieben { "Noch nicht fertig" } else { "Hier geht es nicht weiter" }, w);
        y += punkt(&p, pos2(x, y), text, if geschrieben { ROT } else { TEXT }, w);
        let mut l = vec![("Zurück", !geschrieben, true)];
        if geschrieben {
            y += punkt(&p, pos2(x, y), "Die Kamera ist erst zum Teil beschrieben. Das Backup liegt sicher, und die App weiß, was noch fehlt.", TEXT, w);
            y += punkt(&p, pos2(x, y), "Kabel abziehen, kurz warten, wieder anstecken und weitermachen. Wird sie nicht gefunden: ausschalten, AUSLÖSER halten, einschalten.", TEXT, w);
            l.insert(0, ("Weitermachen", true, true));
        }
        match knoepfe(ui, pos2(x, y + 14.0), w, &l) {
            Some(0) if geschrieben => self.starten(&ui.ctx().clone(), Ziel::Weiter, ordner),
            Some(_) => (self.lage, self.geschaut) = (Lage::Start, None),
            None => {}
        }
    }
}

fn ueberschrift(p: &egui::Painter, o: Pos2, t: &str, w: f32) -> f32 {
    absatz_fett(p, o, t, 20.0, TEXT, w) + 12.0
}
fn punkt(p: &egui::Painter, o: Pos2, t: &str, c: Color32, w: f32) -> f32 {
    p.rect_filled(Rect::from_min_size(o + vec2(0.0, 7.0), Vec2::splat(7.0)), 0.0, if c == TEXT { LINIE } else { c });
    absatz(p, o + vec2(18.0, 0.0), t, 15.0, if c == GRUEN { TEXT } else { c }, w - 18.0) + 9.0
}
