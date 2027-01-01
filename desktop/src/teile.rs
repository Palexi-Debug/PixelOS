//! Kleine Bausteine der Oberfläche: Knöpfe, Pixelschrift, Texte. Alles eckig, wie auf der Kamera.
use crate::schrift;
use crate::welt::*;
use eframe::egui::{self, Align2, Color32, FontFamily, FontId, Painter, Pos2, Rect, Response, Sense, Stroke, StrokeKind, Ui, Vec2, pos2, vec2};

pub fn fett(g: f32) -> FontId {
    FontId::new(g, FontFamily::Name("fett".into()))
}
pub fn norm(g: f32) -> FontId {
    FontId::proportional(g)
}

pub fn einrichten(ctx: &egui::Context) {
    let mut f = egui::FontDefinitions::empty();
    for (name, daten) in [("noto", &include_bytes!("../assets/NotoSans-Regular.ttf")[..]), ("noto-fett", &include_bytes!("../assets/NotoSans-Bold.ttf")[..])] {
        f.font_data.insert(name.into(), egui::FontData::from_static(daten).into());
    }
    for (familie, name) in [(FontFamily::Proportional, "noto"), (FontFamily::Monospace, "noto"), (FontFamily::Name("fett".into()), "noto-fett")] {
        f.families.insert(familie, vec![name.into()]);
    }
    ctx.set_fonts(f);
    ctx.set_theme(egui::Theme::Dark);
    ctx.all_styles_mut(|s| {
        s.visuals.panel_fill = GRUND;
        s.visuals.extreme_bg_color = GRUND;
        s.visuals.override_text_color = Some(TEXT);
        s.visuals.window_fill = TAFEL;
        s.visuals.menu_corner_radius = 0.into();
        s.visuals.window_corner_radius = 0.into();
        for w in [&mut s.visuals.widgets.inactive, &mut s.visuals.widgets.hovered, &mut s.visuals.widgets.active, &mut s.visuals.widgets.noninteractive, &mut s.visuals.widgets.open] {
            w.corner_radius = 0.into();
        }
        s.interaction.tooltip_delay = 0.3;
        s.spacing.item_spacing = vec2(0.0, 0.0);
    });
}

pub fn pixel(p: &Painter, pos: Pos2, t: &str, g: f32, c: Color32) -> f32 {
    schrift::zeichnen(t, 1, |x, y, w, h| {
        let r = Rect::from_min_size(pos + vec2(x as f32, y as f32) * g, vec2(w as f32, h as f32) * g);
        p.rect_filled(r, 0.0, c);
    });
    schrift::breite(t, 1) as f32 * g
}

/// Eine Zeile, links ausgerichtet, wird bei Bedarf mit … gekürzt. Gibt die Breite zurück.
pub fn zeile(p: &Painter, pos: Pos2, t: impl Into<String>, f: FontId, c: Color32, max: f32) -> f32 {
    let mut job = egui::text::LayoutJob::simple_singleline(t.into(), f, c);
    job.wrap = egui::text::TextWrapping::truncate_at_width(max.max(1.0));
    let g = p.fonts_mut(|x| x.layout_job(job));
    let b = g.size().x;
    p.galley(pos, g, c);
    b
}
pub fn rechts(p: &Painter, pos: Pos2, t: impl ToString, f: FontId, c: Color32) -> Rect {
    p.text(pos, Align2::RIGHT_TOP, t, f, c)
}
/// Mehrere Zeilen mit Umbruch, gibt die Höhe zurück
pub fn absatz(p: &Painter, pos: Pos2, t: &str, g: f32, c: Color32, breite: f32) -> f32 {
    absatz_in(p, pos, t, norm(g), c, breite)
}
pub fn absatz_fett(p: &Painter, pos: Pos2, t: &str, g: f32, c: Color32, breite: f32) -> f32 {
    absatz_in(p, pos, t, fett(g), c, breite)
}
fn absatz_in(p: &Painter, pos: Pos2, t: &str, f: FontId, c: Color32, breite: f32) -> f32 {
    let g = p.layout(t.to_string(), f, c, breite);
    let h = g.size().y;
    p.galley(pos, g, c);
    h
}
pub fn rahmen(p: &Painter, r: Rect, d: f32, c: Color32) {
    p.rect_stroke(r, 0.0, Stroke::new(d, c), StrokeKind::Inside);
}

pub fn hat_fokus(ui: &Ui, r: &Response) {
    if r.has_focus() {
        rahmen(ui.painter(), r.rect.expand(4.0), 2.0, GELB);
    }
}

pub fn knopf_breite(ui: &Ui, t: &str) -> f32 {
    ui.painter().layout_no_wrap(t.into(), fett(15.0), TEXT).size().x + 36.0
}

pub fn knopf(ui: &mut Ui, r: Rect, t: &str, haupt: bool, an: bool) -> bool {
    let a = ui.interact(r, ui.scope_id().with(("knopf", t, r.min.x as i32, r.min.y as i32)), if an { Sense::click() } else { Sense::hover() });
    a.widget_info(|| egui::WidgetInfo::labeled(egui::Role::Button, an, t));
    let heiss = an && a.hovered();
    let p = ui.painter();
    let gruen = if heiss { GRUEN.lerp_to_gamma(TEXT, 0.35) } else { GRUEN };
    let farbe = match (haupt, an) {
        (_, false) => {
            rahmen(p, r, 2.0, TAFEL);
            LINIE.lerp_to_gamma(LEISE, 0.5)
        }
        (true, _) => {
            p.rect_filled(r, 0.0, gruen);
            GRUND
        }
        _ => {
            rahmen(p, r, 2.0, if heiss { TEXT } else { LINIE });
            TEXT
        }
    };
    let schub = if a.is_pointer_button_down_on() { 1.0 } else { 0.0 };
    p.text(r.center() + vec2(0.0, schub), Align2::CENTER_CENTER, t, fett(15.0), farbe);
    hat_fokus(ui, &a);
    if heiss {
        ui.ctx().set_cursor_icon(egui::CursorIcon::PointingHand);
    }
    a.clicked()
}

/// Knöpfe nebeneinander; gibt zurück, welcher gedrückt wurde. (Text, wichtig, an)
pub fn knoepfe(ui: &mut Ui, pos: Pos2, max: f32, l: &[(&str, bool, bool)]) -> Option<usize> {
    let (mut x, mut y, mut wahl) = (pos.x, pos.y, None);
    // Wird es eng, rücken die Ränder zusammen, bevor umgebrochen wird
    let ganz: f32 = l.iter().map(|k| knopf_breite(ui, k.0) + 12.0).sum::<f32>() - 12.0;
    let enger = ((ganz - max) / l.len() as f32).clamp(0.0, 20.0);
    for (i, (t, haupt, an)) in l.iter().enumerate() {
        let b = knopf_breite(ui, t) - enger;
        if x > pos.x && x + b > pos.x + max + 1.0 {
            (x, y) = (pos.x, y + 44.0);
        }
        if knopf(ui, Rect::from_min_size(pos2(x, y), vec2(b, 36.0)), t, *haupt, *an) {
            wahl = Some(i);
        }
        x += b + 12.0;
    }
    wahl
}

/// Zeile mit Schalter rechts; gibt true zurück, wenn umgeschaltet wurde
pub fn schalter(ui: &mut Ui, r: Rect, titel: &str, text: &str, an: bool) -> bool {
    let a = ui.interact(r, ui.scope_id().with(("schalter", titel)), Sense::click()).on_hover_cursor(egui::CursorIcon::PointingHand);
    a.widget_info(|| egui::WidgetInfo::selected(egui::Role::CheckBox, true, an, titel));
    let p = ui.painter();
    p.text(r.min + vec2(0.0, 8.0), Align2::LEFT_TOP, titel, fett(15.0), TEXT);
    zeile(p, r.min + vec2(0.0, 30.0), text, norm(14.0), LEISE, r.width() - 80.0);
    let k = Rect::from_min_size(pos2(r.right() - 52.0, r.top() + 14.0), vec2(52.0, 28.0));
    p.rect_filled(k, 0.0, if an { GRUEN } else { TAFEL });
    if !an {
        rahmen(p, k, 2.0, if a.hovered() { TEXT } else { LINIE });
    }
    let x = if an { k.right() - 24.0 } else { k.left() + 4.0 };
    p.rect_filled(Rect::from_min_size(pos2(x, k.top() + 4.0), vec2(20.0, 20.0)), 0.0, if an { GRUND } else { LEISE });
    hat_fokus(ui, &a);
    a.clicked()
}

/// Bild so zuschneiden, dass es die Fläche füllt
pub fn fuellen(bild: Vec2, flaeche: Vec2) -> Rect {
    let (a, b) = (bild.x / bild.y.max(1.0), flaeche.x / flaeche.y.max(1.0));
    let (u, v) = if a > b { (b / a / 2.0, 0.5) } else { (0.5, a / b / 2.0) };
    Rect::from_min_max(pos2(0.5 - u, 0.5 - v), pos2(0.5 + u, 0.5 + v))
}
/// Bild ganz in die Fläche einpassen
pub fn einpassen(bild: Vec2, flaeche: Rect) -> Rect {
    let k = (flaeche.width() / bild.x.max(1.0)).min(flaeche.height() / bild.y.max(1.0));
    Rect::from_center_size(flaeche.center(), bild * k)
}

pub fn haken(p: &Painter, r: Rect, c: Color32) {
    let q = |x: f32, y: f32| r.min + vec2(x, y) * r.size();
    p.line_segment([q(0.2, 0.52), q(0.42, 0.74)], Stroke::new(3.0, c));
    p.line_segment([q(0.42, 0.74), q(0.8, 0.28)], Stroke::new(3.0, c));
}
pub fn dreieck(p: &Painter, r: Rect, c: Color32) {
    p.add(egui::Shape::convex_polygon(vec![r.left_top(), r.left_bottom(), r.right_center()], c, Stroke::NONE));
}

pub fn groesse(b: u64) -> String {
    let k = |t: f64, e: &str| format!("{t:.1} {e}").replace('.', ",");
    match b {
        0 => "0 KB".into(),
        b if b >= 1_000_000_000 => k(b as f64 / 1e9, "GB"),
        b if b >= 10_000_000 => format!("{} MB", (b as f64 / 1e6).round()),
        b if b >= 1_000_000 => k(b as f64 / 1e6, "MB"),
        b => format!("{} KB", (b as f64 / 1e3).ceil()),
    }
}
pub fn viele(n: usize, eins: &str, mehr: &str) -> String {
    format!("{n} {}", if n == 1 { eins } else { mehr })
}

/// Logo von PixelOS, Bild für Bild wie auf der Kamera (px_logo in genesis/src/app.h)
pub const LOGO: [u16; 11] = [0x07e0, 0x0ff0, 0xffff, 0x8001, 0x83c1, 0x8661, 0x8421, 0x8661, 0x83c1, 0x8001, 0xffff];

pub fn logo(p: &Painter, wo: Pos2, g: f32, c: Color32) {
    for (y, z) in LOGO.iter().enumerate() {
        for x in (0..16).filter(|x| z & (0x8000 >> x) != 0) {
            p.rect_filled(Rect::from_min_size(wo + vec2(x as f32, y as f32) * g, Vec2::splat(g)), 0.0, c);
        }
    }
}

/// Balken aus Klötzchen wie beim Start der Kamera. Ohne Anteil läuft ein Stück hin und her: Es passiert etwas, aber niemand weiß, wie lange noch.
pub fn ladebalken(ui: &Ui, r: Rect, anteil: Option<f32>) {
    let p = ui.painter();
    p.rect_filled(r, 0.0, LINIE);
    let n = (r.width() / 10.0).floor().max(1.0);
    let lauf = {
        let t = ui.input(|i| i.time) as f32 * 1.2 % 2.0;
        (if t > 1.0 { 2.0 - t } else { t }) * (n - 3.0)
    };
    for i in 0..n as usize {
        let an = match anteil {
            Some(q) => (i as f32) < (q * n).max(1.0),
            None => (lauf..lauf + 3.0).contains(&(i as f32)),
        };
        if an {
            let b = r.width() / n;
            p.rect_filled(Rect::from_min_size(pos2(r.left() + i as f32 * b, r.top()), vec2(b - 2.0, r.height())), 0.0, GRUEN);
        }
    }
    ui.ctx().request_repaint_after(std::time::Duration::from_millis(50));
}
