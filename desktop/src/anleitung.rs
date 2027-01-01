//! Pop-up: Schritt für Schritt vom Update auf der Karte bis zur fertigen Kamera, mit den echten Bildschirmen der Kamera.
use crate::pruefen::Art;
use crate::teile::*;
use crate::welt::{GRUEN, LEISE, LINIE, TEXT, rgb};
use eframe::egui::{self, Align2, Color32, ColorImage, Id, Key, Rect, Sense, TextureHandle, TextureOptions, Vec2, pos2, vec2};

/// Welche Taste im Schritt gedrückt wird; das Bild zeigt sie am Steuerkreuz
#[derive(Clone, Copy, PartialEq, Debug)]
enum Taste {
    Keine,
    Hoch,
    Runter,
    Links,
    Ausloeser,
}

struct Schritt {
    titel: &'static str,
    text: &'static str,
    bild: &'static str,
    tasten: &'static [Taste],
}

macro_rules! bilder {
    ($($n:literal),*) => { &[$(($n, include_bytes!(concat!("../assets/anleitung/", $n, ".png")))),*] };
}
const BILDER: &[(&str, &[u8])] = bilder!["usb", "auswerfen", "menue", "update", "ja", "fertig", "recovery", "recovery-ja", "neustart", "spiele"];

fn schritte(art: Art) -> Vec<Schritt> {
    let mut l = vec![
        Schritt {
            titel: "Datei auf die Karte legen",
            text: "Steck die Kamera an, wähle dort „Lesen und schreiben“ und drück den AUSLÖSER. Such dann hier in der App die Datei aus und klick auf „Auf die Karte legen“.",
            bild: "usb",
            tasten: &[Taste::Runter, Taste::Ausloeser],
        },
        Schritt {
            titel: "Auswerfen und USB beenden",
            text: "Klick hier auf „Auswerfen“. Geht die Kamera danach nicht von selbst aus dem USB-Modus, drück dort LINKS und den AUSLÖSER. Steckt die Karte im Kartenleser, kommt sie jetzt zurück in die Kamera.",
            bild: "auswerfen",
            tasten: &[Taste::Links, Taste::Ausloeser],
        },
    ];
    if art == Art::Doom {
        l.push(Schritt { titel: "Spielen", text: "DOOM musst du nicht installieren. Geh an der Kamera auf SPIELE und dann auf DOOM. Die Karte bleibt dabei drin.", bild: "spiele", tasten: &[Taste::Runter, Taste::Ausloeser] });
        return l;
    }
    let recovery = art == Art::Recovery;
    l.extend([
        Schritt {
            titel: "HOCH halten und einschalten",
            text: "Schalte die Kamera aus. Halte dann HOCH gedrückt und schalte sie wieder ein, bis dieses grüne Menü kommt. Hat der Akku mehr als zwei Balken, geht es ohne Kabel, sonst lass es dran. Vor Recovery „Update 8“ muss es immer dran sein.",
            bild: "menue",
            tasten: &[Taste::Hoch],
        },
        Schritt {
            titel: if recovery { "„Recovery-Update“ wählen" } else { "„PixelOS-Update“ wählen" },
            text: "Geh mit RUNTER dorthin und drück den AUSLÖSER. Die Kamera prüft die Datei noch einmal selbst.",
            bild: if recovery { "recovery" } else { "update" },
            tasten: &[Taste::Runter, Taste::Ausloeser],
        },
        Schritt {
            titel: "Mit JA bestätigen",
            text: if recovery {
                "Geh mit RUNTER auf JA und drück den AUSLÖSER. Schalte die Kamera nicht aus und lass die Karte drin, bis „Fertig“ da steht."
            } else {
                "Geh mit RUNTER auf JA und drück den AUSLÖSER. Schalte die Kamera nicht aus und lass die Karte drin, bis „Fertig“ da steht. Deine Fotos und Einstellungen bleiben."
            },
            bild: if recovery { "recovery-ja" } else { "ja" },
            tasten: &[Taste::Runter, Taste::Ausloeser],
        },
    ]);
    l.push(if recovery {
        Schritt { titel: "Fertig", text: "Steht „Fertig“ da, drück LINKS. Geh mit RUNTER auf „Neu starten“ und drück den AUSLÖSER. Hältst du dabei HOCH, siehst du im grünen Menü oben rechts die neue Nummer.", bild: "neustart", tasten: &[Taste::Links, Taste::Runter, Taste::Ausloeser] }
    } else {
        Schritt { titel: "Fertig", text: "Drück LINKS und wähle „PixelOS starten“. Ging etwas schief, mach das Update einfach noch einmal. Das grüne Menü bleibt immer da.", bild: "fertig", tasten: &[Taste::Links, Taste::Ausloeser] }
    });
    l
}

/// Ersetzt das Auswerfen und den Weg mit HOCH, wenn die Kamera auf die App hört
const RETTUNG: Schritt = Schritt {
    titel: "Rettungsmenü öffnen",
    text: "Klick hier auf „Rettungsmenü öffnen“. Die Kamera beendet den USB-Modus selbst und zeigt gleich das grüne Menü. Lass das Kabel und die Karte drin.",
    bild: "menue",
    tasten: &[],
};

/// Ersetzt alle Schritte danach, wenn die Kamera das Update selbst einspielt
const SELBST: Schritt = Schritt {
    titel: "Jetzt installieren",
    text: "Klick hier auf „Jetzt installieren“. Die Kamera macht dann alles allein und meldet sich nach etwa einer Minute wieder. Fass das Kabel nicht an und lass die Karte drin. Deine Fotos und Einstellungen bleiben.",
    bild: "menue",
    tasten: &[],
};
const GESCHAFFT: Schritt = Schritt { titel: "Geschafft!", text: "", bild: "fertig", tasten: &[] };

/// Was die App über die Karte weiß
#[derive(Clone, Copy, Default)]
pub struct Lage {
    /// Es ist eine Karte da, die sich auswerfen lässt
    pub steckt: bool,
    /// Die Kamera nimmt Aufträge an
    pub hoert: bool,
    /// Sie spielt dieses Update selbst ein, und es liegt geprüft auf der Karte
    pub selbst: bool,
    /// Sie ist schon im Rettungsmenü
    pub rettung: bool,
}

pub struct Anleitung {
    pub art: Art,
    schritt: usize,
    /// Die Kamera ist gerade auf dem Weg ins Rettungsmenü
    unterwegs: bool,
    /// Sie spielt das Update gerade selbst ein
    installiert: bool,
    /// Diese Version läuft jetzt
    fertig: Option<String>,
    fehler: Option<String>,
    bilder: Vec<(&'static str, TextureHandle)>,
}

/// Was das Fenster danach tun soll
#[derive(PartialEq, Debug)]
pub enum Tun {
    Nichts,
    Auswerfen,
    Rettung,
    Update,
    Schliessen,
}

const AUSWERFEN: usize = 1; // Schritt mit dem Knopf dafür
const HOCH: usize = 2; // von Hand ins Rettungsmenü
/// Die Kamera zeigt das grüne Menü schon, sie braucht nur die Karte zurück
const KARTE_ZURUECK: Schritt = Schritt {
    titel: "Auswerfen",
    text: "Deine Kamera ist schon im grünen Menü. Klick hier auf „Auswerfen“, dann bekommt sie ihre Karte zurück. Lass das Kabel dran.",
    bild: "menue",
    tasten: &[],
};
const GROSS: Vec2 = vec2(900.0, 470.0);

impl Anleitung {
    /// ab: erster Schritt, der noch zu tun ist
    pub fn neu(ctx: &egui::Context, art: Art, ab: usize) -> Anleitung {
        let bilder = BILDER
            .iter()
            .filter_map(|(n, d)| {
                let b = image::load_from_memory_with_format(d, image::ImageFormat::Png).ok()?.into_rgb8();
                let b = ColorImage::from_rgb([b.width() as usize, b.height() as usize], b.as_raw());
                Some((*n, ctx.load_texture(*n, b, TextureOptions::NEAREST)))
            })
            .collect();
        Anleitung { art, schritt: ab, unterwegs: false, installiert: false, fertig: None, fehler: None, bilder }
    }

    /// Wie das Update ausging, das die Kamera selbst eingespielt hat
    pub fn aktualisiert(&mut self, erg: Result<String, crate::auftrag::Panne>) {
        self.installiert = false;
        match erg {
            Ok(v) => self.fertig = Some(v),
            Err(p) => {
                self.schritt = if p.im_menue { HOCH + 1 } else { HOCH };
                self.fehler = Some(p.text);
            }
        }
    }

    /// Wie der Auftrag ausging: im Rettungsmenü weitermachen oder den Weg von Hand zeigen
    pub fn im_rettungsmenue(&mut self, erg: Result<(), String>) {
        self.unterwegs = false;
        self.schritt = if erg.is_ok() { HOCH + 1 } else { HOCH };
        self.fehler = erg.err();
    }

    pub fn zeigen(&mut self, ctx: &egui::Context, lage: Lage) -> Tun {
        let Lage { steckt, hoert, rettung, .. } = lage;
        let l = schritte(self.art);
        let letzter = l.len() - 1;
        let (mut zu, mut auswerfen) = (false, false);
        ctx.input(|i| {
            if i.key_pressed(Key::ArrowRight) {
                self.schritt += 1;
            }
            if i.key_pressed(Key::ArrowLeft) {
                self.schritt = self.schritt.saturating_sub(1);
            }
        });
        self.schritt = self.schritt.min(letzter);
        if self.schritt != HOCH && self.schritt != HOCH + 1 {
            self.fehler = None;
        }
        let allein = self.installiert || self.fertig.is_some() || self.schritt == AUSWERFEN && self.art != Art::Doom && lage.selbst && !self.unterwegs;
        let selbst = allein || self.schritt == AUSWERFEN && self.art != Art::Doom && (hoert || self.unterwegs);
        let s = if self.fertig.is_some() { &GESCHAFFT } else if allein { &SELBST } else if selbst { &RETTUNG } else if self.schritt == AUSWERFEN && self.art != Art::Doom && rettung { &KARTE_ZURUECK } else { &l[self.schritt] };
        let (mut rettung, mut update) = (false, false);
        let bildname = if self.fertig.is_some() && self.art == Art::Recovery { "menue" } else { s.bild };
        let modal = egui::Modal::new(Id::unique("anleitung")).frame(egui::Frame::NONE).backdrop_color(Color32::from_black_alpha(190)).show(ctx, |ui| {
            let (r, _) = ui.allocate_exact_size(GROSS, Sense::hover());
            let p = ui.painter().clone();
            p.rect_filled(r, 0.0, rgb(17, 23, 29));
            rahmen(&p, r, 2.0, GRUEN);
            let titel = format!("{} installieren", self.art.name());
            zeile(&p, r.min + vec2(28.0, 20.0), if self.art == Art::Doom { "DOOM auf die Kamera bringen".into() } else { titel }, fett(20.0), TEXT, r.width() - 200.0);
            let kb = knopf_breite(ui, "Schließen");
            zu |= knopf(ui, Rect::from_min_size(pos2(r.right() - 20.0 - kb, r.top() + 14.0), vec2(kb, 34.0)), "Schließen", false, true);

            // Bildschirm der Kamera, genau doppelt so groß
            let bild = Rect::from_min_size(r.min + vec2(28.0, 68.0), vec2(440.0, 352.0));
            rahmen(&p, bild.expand(4.0), 4.0, rgb(82, 148, 226));
            if let Some((_, t)) = self.bilder.iter().find(|b| b.0 == bildname) {
                p.image(t.id(), bild, Rect::from_min_max(pos2(0.0, 0.0), pos2(1.0, 1.0)), Color32::WHITE);
            }

            let (x, w) = (bild.right() + 32.0, r.right() - bild.right() - 60.0);
            let mut y = bild.top() - 4.0;
            if !allein {
                p.text(pos2(x, y), Align2::LEFT_TOP, format!("Schritt {} von {}", self.schritt + 1, l.len()), norm(14.0), GRUEN);
                y += 24.0;
            }
            y += absatz_fett(&p, pos2(x, y), s.titel, 20.0, TEXT, w) + 10.0;
            if let Some(f) = &self.fehler {
                y += absatz(&p, pos2(x, y), f, 14.0, rgb(255, 180, 40), w) + 10.0;
            }
            let text = match &self.fertig {
                Some(v) if self.art == Art::PixelOs => format!("Auf deiner Kamera läuft jetzt PixelOS {v}. Viel Spaß damit!"),
                Some(_) => "Das neue Rettungsmenü ist drauf. Es kommt, wenn du beim Einschalten HOCH drückst.".into(),
                None => s.text.to_string(),
            };
            y += absatz(&p, pos2(x, y), &text, if self.fehler.is_some() { 14.0 } else { 16.0 }, TEXT, w) + 14.0;
            if allein {
                if self.fertig.is_none() {
                    let t = if self.installiert { "Kamera installiert …" } else { "Jetzt installieren" };
                    let b = knopf_breite(ui, t);
                    update = knopf(ui, Rect::from_min_size(pos2(x, y), vec2(b, 36.0)), t, true, !self.installiert && steckt);
                    if self.installiert {
                        absatz(&p, pos2(x, y + 48.0), "Kabel nicht berühren! Auf der Kamera siehst du, wie weit sie ist.", 14.0, rgb(255, 180, 40), w);
                    }
                }
            } else if selbst {
                let t = if self.unterwegs { "Kamera startet …" } else { "Rettungsmenü öffnen" };
                let b = knopf_breite(ui, t);
                rettung = knopf(ui, Rect::from_min_size(pos2(x, y), vec2(b, 36.0)), t, true, !self.unterwegs && steckt);
            } else if self.schritt == AUSWERFEN {
                let t = if steckt { "Auswerfen" } else { "Ist ausgeworfen" };
                let b = knopf_breite(ui, t);
                auswerfen = knopf(ui, Rect::from_min_size(pos2(x, y), vec2(b, 36.0)), t, false, steckt);
            }
            if !s.tasten.is_empty() {
                tasten(&p, pos2(x, bild.bottom() - 124.0), s.tasten);
            }

            let y = bild.bottom() - 32.0;
            if self.installiert {
                return; // jetzt gibt es nichts zu blättern
            }
            let weiter = if self.fertig.is_some() || self.schritt == letzter { "Alles klar" } else if allein { "Von Hand" } else { "Weiter" };
            let wb = knopf_breite(ui, "Alles klar");
            if knopf(ui, Rect::from_min_size(pos2(r.right() - 28.0 - wb, y), vec2(wb, 36.0)), weiter, !selbst, true) {
                if self.fertig.is_some() || self.schritt == letzter {
                    zu = true;
                } else {
                    self.schritt += 1;
                }
            }
            if self.fertig.is_some() {
                return;
            }
            let zb = knopf_breite(ui, "Zurück");
            if knopf(ui, Rect::from_min_size(pos2(x, y), vec2(zb, 36.0)), "Zurück", false, self.schritt > 0) {
                self.schritt -= 1;
            }
            // Punkte zum Springen
            for i in 0..l.len() {
                let m = pos2(r.center().x - (l.len() as f32 - 1.0) * 11.0 + i as f32 * 22.0, r.bottom() - 22.0);
                let k = Rect::from_center_size(m, Vec2::splat(20.0));
                let a = ui.interact(k, ui.scope_id().with(("punkt", i)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
                a.widget_info(|| egui::WidgetInfo::selected(egui::Role::Button, true, i == self.schritt, l[i].titel));
                p.rect_filled(Rect::from_center_size(m, Vec2::splat(10.0)), 0.0, if i == self.schritt { GRUEN } else if a.hovered() { LEISE } else { LINIE });
                hat_fokus(ui, &a);
                if a.clicked() {
                    self.schritt = i;
                }
            }
        });
        if zu || modal.should_close() {
            Tun::Schliessen
        } else if update {
            self.installiert = true;
            Tun::Update
        } else if rettung {
            self.unterwegs = true;
            Tun::Rettung
        } else if auswerfen {
            Tun::Auswerfen
        } else {
            Tun::Nichts
        }
    }
}

/// Steuerkreuz und Auslöser, die gebrauchten Tasten leuchten
fn tasten(p: &egui::Painter, o: egui::Pos2, an: &[Taste]) {
    let farbe = |t| if an.contains(&t) { GRUEN } else { LINIE };
    let feld = |x: f32, y: f32| Rect::from_min_size(o + vec2(x * 24.0, y * 24.0), Vec2::splat(22.0));
    p.rect_filled(feld(1.0, 1.0), 0.0, LINIE);
    for (t, x, y) in [(Taste::Hoch, 1.0, 0.0), (Taste::Links, 0.0, 1.0), (Taste::Keine, 2.0, 1.0), (Taste::Runter, 1.0, 2.0)] {
        p.rect_filled(feld(x, y), 0.0, farbe(t));
    }
    let a = Rect::from_min_size(o + vec2(96.0, 24.0), vec2(56.0, 22.0));
    p.rect_filled(a, 0.0, farbe(Taste::Ausloeser));
    let namen: Vec<&str> = an.iter().map(|t| match t { Taste::Hoch => "HOCH halten", Taste::Runter => "RUNTER", Taste::Links => "LINKS", Taste::Ausloeser => "AUSLÖSER", Taste::Keine => "" }).collect();
    p.text(o + vec2(168.0, 35.0), Align2::LEFT_CENTER, namen.join(if an.len() > 2 { ", " } else { ", dann " }), fett(14.0), GRUEN);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn bilder_und_schritte_passen() {
        for a in Art::ALLE {
            let l = schritte(a);
            assert_eq!(l[AUSWERFEN].bild, "auswerfen");
            assert_eq!(l.len(), if a == Art::Doom { 3 } else { 6 });
            for s in l {
                let (_, d) = BILDER.iter().find(|b| b.0 == s.bild).unwrap();
                let b = image::load_from_memory(d).unwrap();
                assert_eq!((b.width(), b.height()), (220, 176), "{}", s.bild);
                assert!(s.text.contains("Auswerfen") == (s.bild == "auswerfen"));
                assert!(!s.tasten.is_empty() && !s.text.is_empty());
            }
        }
    }
}
