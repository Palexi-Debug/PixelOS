//! Die Lizenzen aller Bausteine zum Nachlesen. Die Liste baut lizenzen.py.
use crate::teile::*;
use crate::welt::{LINIE, TEXT, rgb};
use eframe::egui::{self, Align2, Color32, Id, Key, Rect, Sense, pos2, vec2};

const LISTE: &str = include_str!("../assets/LIZENZEN.txt");

/// Zeichnet das Pop-up. true: schließen
pub fn zeigen(ctx: &egui::Context) -> bool {
    let alles = ctx.content_rect();
    let mut zu = ctx.input_mut(|i| i.consume_key(egui::Modifiers::NONE, Key::Escape));
    egui::Area::new(Id::unique("lizenzen")).order(egui::Order::Foreground).fixed_pos(alles.min).show(ctx, |ui| {
        // Fängt auch die Klicks neben dem Kasten
        let hinten = ui.allocate_rect(alles, Sense::click());
        let k = Rect::from_center_size(alles.center(), vec2(alles.width().min(920.0) - 48.0, alles.height() - 64.0));
        let p = ui.painter().clone();
        p.rect_filled(alles, 0.0, Color32::from_black_alpha(190));
        p.rect_filled(k, 0.0, rgb(17, 23, 29));
        rahmen(&p, k, 1.0, LINIE);
        p.text(k.min + vec2(24.0, 24.0), Align2::LEFT_TOP, "Lizenzen", fett(24.0), TEXT);
        let b = knopf_breite(ui, "Schließen");
        zu |= knopf(ui, Rect::from_min_size(pos2(k.right() - 24.0 - b, k.top() + 20.0), vec2(b, 36.0)), "Schließen", false, true);
        zu |= hinten.clicked() && hinten.interact_pointer_pos().is_some_and(|m| !k.contains(m));
        let innen = Rect::from_min_max(k.min + vec2(24.0, 76.0), k.max - vec2(12.0, 20.0));
        let mut kind = ui.new_child(egui::UiBuilder::new().max_rect(innen));
        kind.set_clip_rect(innen);
        egui::ScrollArea::vertical().auto_shrink(false).id_salt("lizenztext").show(&mut kind, |ui| {
            let w = innen.width() - 24.0;
            let g = ui.painter().layout(LISTE.into(), norm(13.0), TEXT, w);
            let (r, _) = ui.allocate_exact_size(vec2(w, g.size().y), Sense::hover());
            ui.painter().galley(r.min, g, TEXT);
        });
    });
    zu
}

#[cfg(test)]
mod tests {
    use super::*;
    use sha2::{Digest, Sha256};

    #[test]
    fn liste_ist_aktuell() {
        let lock = include_str!("../Cargo.lock").replace("\r\n", "\n");
        let wert = |b: &str, n: &str| b.lines().find_map(|z| z.strip_prefix(n)?.strip_prefix(" = \"")?.strip_suffix('"').map(String::from));
        let fremd: String = lock.split("[[package]]").filter(|b| wert(b, "source").is_some()).map(|b| format!("{} {}\n", wert(b, "name").unwrap(), wert(b, "version").unwrap())).collect();
        let stand: String = Sha256::digest(fremd.as_bytes()).iter().take(8).map(|b| format!("{b:02x}")).collect();
        assert!(LISTE.contains(&format!("Stand der Bausteine: {stand}")), "Cargo.lock ist neuer als assets/LIZENZEN.txt, bitte lizenzen.py laufen lassen");
        for n in ["ureq ", "ring ", "rustls ", "serde_json ", "flate2 ", "webpki-roots ", "egui ", "windows-sys ", "objc2 "] {
            assert!(LISTE.lines().any(|z| z.starts_with(n) && z.contains(" | ")), "{n} fehlt");
        }
    }
}
