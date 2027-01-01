//! Claude aus geraden Klötzchen: keine runden Ecken, keine Drehungen. Schwung kommt aus
//! Stauchen, Treppen-Schlieren und der dunklen Seite, wenn er sich dreht.
use crate::welt::{Bild, Farbe, rgb};

const C: Farbe = rgb(217, 119, 87);
const CD: Farbe = rgb(189, 101, 75);
const K: Farbe = rgb(0, 0, 0);

#[derive(Clone, Copy, PartialEq)]
pub enum Auge {
    Auf,
    Gross,
    Zu,
    Zwinker,
    Froh,
    Eng,
    Traurig,
    Hoch,
    Cool,
    Schwindlig,
}

/// Zeichnet in Klötzchen von 2x2 Punkten; y zählt vom Boden nach oben.
pub struct Stift<'a> {
    pub b: &'a mut Bild,
    pub boden: i32,
}

impl Stift<'_> {
    pub fn r(&mut self, x: i32, y: i32, w: i32, h: i32, c: Farbe) {
        self.b.r(x * 2, self.boden - (y + h) * 2, w * 2, h * 2, c);
    }

    /// Verwischter Arm: Kreisausschnitt auf dem Raster, dadurch bekommt er eine Treppenkante
    pub fn faecher(&mut self, cx: i32, cy: i32, radius: i32, von: f32, bis: f32, c: Farbe) {
        for i in -radius..=radius {
            for j in -radius..=radius {
                let (u, v) = (i as f32 + 0.5, j as f32 + 0.5);
                if u.hypot(v) <= radius as f32 && (von..=bis).contains(&v.atan2(u).to_degrees()) {
                    self.r(cx + i, cy + j, 1, 1, c);
                }
            }
        }
    }

    fn augen(&mut self, xs: [i32; 2], y: i32, art: Auge) {
        for (k, x) in xs.into_iter().enumerate() {
            match art {
                Auge::Gross => self.r(x, y - 1, 2, 3, K),
                Auge::Zu => self.r(x - (k == 0) as i32, y, 3, 1, K),
                Auge::Zwinker if k == 0 => self.r(x - 1, y, 3, 1, K),
                Auge::Schwindlig => {
                    for (i, j) in [(0, 0), (2, 0), (1, 1), (0, 2), (2, 2)] {
                        self.r(x + i - (k == 1) as i32, y - 1 + j, 1, 1, K);
                    }
                }
                Auge::Hoch => self.r(x, y + 1, 2, 2, K),
                Auge::Cool => {
                    self.r(x - 2, y, 6, 2, K);
                    self.r(x - 1, y - 1, 4, 1, K);
                    self.r(x - 1, y + 1, 1, 1, crate::welt::TEXT);
                    if k == 0 {
                        self.r(x + 4, y + 1, xs[1] - x - 6, 1, K);
                    }
                }
                Auge::Auf | Auge::Zwinker => self.r(x, y, 2, 2, K),
                Auge::Froh => {
                    self.r(x, y + 1, 2, 1, K);
                    self.r(x - 1, y, 1, 1, K);
                    self.r(x + 2, y, 1, 1, K);
                }
                Auge::Eng => {
                    let (m, d) = if k == 0 { (x, 1) } else { (x + 1, -1) };
                    self.r(m, y + 2, 1, 1, K);
                    self.r(m + d, y + 1, 1, 1, K);
                    self.r(m, y, 1, 1, K);
                }
                Auge::Traurig => {
                    self.r(x, y - 1, 2, 2, K);
                    self.r(if k == 0 { x - 1 } else { x + 2 }, y - 1, 1, 1, K);
                }
            }
        }
    }

    /// Von vorne. Gibt den Punkt oben auf dem Kopf zurück.
    pub fn vorne(&mut self, x: i32, p: Vorne) -> (i32, i32) {
        let h = if p.duck < 3 { 4 - p.duck } else { 1 };
        let (t, hoch, b, x0) = (p.y + h, 12 - (p.duck - 3).max(0) - (p.breit > 1) as i32, 16 + 2 * p.breit, x - 8 - p.breit);
        for (i, o) in [0, 4, b - 6, b - 2].into_iter().enumerate() {
            self.r(x0 + o, p.y + p.beine[i], 2, (h - p.beine[i]).max(1) + 1, C);
        }
        for (arm, ax) in [(p.links, x0 - 4), (p.rechts, x0 + b)] {
            if let Some(a) = arm {
                self.r(ax, t - 4 + a, 4, 4, C);
            }
        }
        self.r(x0, t, b, hoch, C);
        self.augen([x0 + 2 + p.breit / 2 + p.schau, x0 + b - 4 - p.breit / 2 + p.schau], t + hoch - 4, p.auge);
        (x, t + hoch)
    }

    /// Dreiviertel-Ansicht, s = 1 schaut nach rechts: hinten liegt eine dunkle Seite.
    pub fn dreh(&mut self, x: i32, s: i32, p: Dreh) -> (i32, i32) {
        let (t, hoch) = (p.y + 4 - p.duck, 11);
        let m = |a: i32, w: i32| if s > 0 { x + a } else { x - a - w };
        if let Some(a) = p.fern {
            self.r(m(8, p.fern_lang), t + a, p.fern_lang, 4, CD);
        }
        for (i, o) in [-8, -4, 2, 6].into_iter().enumerate() {
            let (c, (dx, hebt)) = (if i == 0 { CD } else { C }, p.schritt[i]);
            self.r(m(o + dx / 2, 2), p.y + 1 + hebt, 2, (t - p.y - hebt).max(1), c);
            self.r(m(o - p.fuss + dx, 2), p.y + hebt, 2, if p.duck > 0 { 1 } else { 2 }, c);
        }
        self.r(m(-8, 16), t, 16, hoch, C);
        self.r(m(-8, p.tief), t, p.tief, hoch, CD);
        if let Some(a) = p.nah {
            self.r(m(6, 2 + p.nah_lang), t + a, 2 + p.nah_lang, 4, C);
        }
        let (a, b) = (m(-2, 2), m(6, 2));
        self.augen([a.min(b), a.max(b)], t + hoch - 5, p.auge);
        (x + s, t + hoch)
    }

    /// Schliere: Die Reihen ziehen verschieden weit nach, vorne bleibt er scharf.
    pub fn wisch(&mut self, x: i32, lang: i32, s: i32) -> (i32, i32) {
        let m = |a: i32, w: i32| if s > 0 { x + a } else { x - a - w };
        for (y, h, q) in [(3, 2, 30), (5, 2, 62), (7, 2, 100), (9, 2, 72), (11, 2, 92), (13, 1, 45)] {
            let z = lang * q / 100;
            self.r(m(-8 - z, 16 + z), y, 16 + z, h, C);
            self.r(m(-8 - z, z * 3 / 10), y, z * 3 / 10, 1, CD);
            if q > 70 {
                self.r(m(-13 - z - lang / 10, 4), y, 4, 1, C); // abgerissener Streifen
            }
        }
        for o in [-5, 0, 4] {
            self.r(m(o - 3, 3), 2, 3, 1, C);
            self.r(m(o - 6, 3), 1, 3, 1, if o < 0 { CD } else { C });
        }
        self.r(m(8, 3), 7, 3, 3, C);
        self.r(m(11, 1), 8, 1, 2, C);
        let e = 4 + (lang / 12).min(4);
        for (a, c) in [(8, K), (-3, K), (-16, CD), (-27, CD)] {
            if c == K || lang > 20 {
                self.r(m(a - e, e), 9, e, 2, c);
            }
        }
        (x + s * 2, 14)
    }

    /// Verformt: Körper beliebig breit und hoch, x ist die linke Kante, y die untere.
    /// wand: 1 klebt rechts, -1 links, 0 Boden, Luft oder Decke
    pub fn matsch(&mut self, x: i32, y: i32, w: i32, h: i32, wand: i32, auge: Auge) -> (i32, i32) {
        if wand != 0 {
            // Arme und Beine liegen platt an der Wand
            let an = if wand > 0 { x + w - 3 } else { x };
            self.r(an, y + h, 3, 4, C);
            self.r(an, y - 4, 3, 4, C);
            let weg = if wand > 0 { x - 3 } else { x + w };
            self.r(weg, y + 1, 3, 2, C);
            self.r(weg, y + h / 2, 3, 3, C);
            self.r(an.max(x), y, 1, h, CD);
        } else {
            let bein = (h / 3).clamp(1, 4);
            for o in [0, w / 4, w - 2 - w / 4, w - 2] {
                self.r(x + o, y, 2, bein, C);
            }
            let arm = (h / 2).clamp(2, 4);
            self.r(x - 4, y + bein + h / 3, 4, arm, C);
            self.r(x + w, y + bein + h / 3, 4, arm, C);
            self.r(x, y + bein, w, h, C);
            self.augen([x + w / 7, x + w - 2 - w / 7], y + bein + (h - 4).max(1), auge);
            return (x + w / 2, y + bein + h);
        }
        self.r(x, y, w, h, C);
        self.augen([x + (w > 9) as i32, x + w - 2 - (w > 9) as i32], y + h - 6, auge);
        (x + w / 2, y + h)
    }

    /// Überschlag in Vierteldrehungen, so bleiben alle Kanten gerade. x, y ist seine Mitte.
    pub fn purzeln(&mut self, x: i32, y: i32, viertel: i32, hut: bool, auge: Auge) -> (i32, i32) {
        let mut t = vec![(-8, -6, 16, 12, C), (-8, -10, 2, 4, C), (-4, -10, 2, 4, C), (2, -10, 2, 4, C), (6, -10, 2, 4, C), (-12, 1, 4, 4, C), (8, 1, 4, 4, C)];
        for a in [-6, 4] {
            match auge {
                Auge::Schwindlig => t.extend([(0, 0), (2, 0), (1, 1), (0, 2), (2, 2)].map(|(i, j)| (a + i, 1 + j, 1, 1, K))),
                _ => t.push((a, 1, 2, 3, K)),
            }
        }
        if hut {
            t.extend([(-2, 6, 5, 1, crate::welt::GELB), (-1, 7, 3, 2, crate::requisiten::ROSA), (0, 9, 1, 2, crate::welt::BLAU)]);
        }
        for (a, b, w, h, c) in t {
            let (a, b, w, h) = match viertel.rem_euclid(4) {
                0 => (a, b, w, h),
                1 => (b, -a - w, h, w),
                2 => (-a - w, -b - h, w, h),
                _ => (-b - h, a, h, w),
            };
            self.r(x + a, y + b, w, h, c);
        }
        (x, y + 8)
    }

    /// Sein Laptop von der Seite wie in der Claude-App. x: Kante bei seinen Füßen, s = 1 steht rechts von ihm,
    /// offen: 0 zu, 1 halb, 2 auf. Unter dem Boden (y < 0) ist nichts zu sehen.
    pub fn laptop(&mut self, x: i32, y: i32, s: i32, offen: i32) {
        use crate::welt::{LEISE, TEXT};
        let mut r = |a: i32, h: i32, w: i32, c| {
            if y + h >= 0 {
                self.r(if s > 0 { x + a } else { x - a - w }, y + h, w, 1, c);
            }
        };
        r(0, 0, 6, TEXT);
        if offen == 0 {
            return r(0, 1, 6, LEISE);
        }
        for i in 0..5 {
            r(5 + if offen > 1 { i } else { 0 }, 1 + i, if i < 4 || offen < 2 { 2 } else { 1 }, TEXT);
        }
    }

    pub fn arm(&mut self, x: i32, y: i32, w: i32, h: i32, fern: bool) {
        self.r(x, y, w, h, if fern { CD } else { C });
    }
    pub fn arm_wisch(&mut self, x: i32, y: i32, radius: i32, von: f32, bis: f32, fern: bool) {
        self.faecher(x, y, radius, von, bis, if fern { CD } else { C });
    }
}

#[derive(Clone, Copy)]
pub struct Vorne {
    pub y: i32,
    pub duck: i32,
    pub breit: i32,
    pub links: Option<i32>,
    pub rechts: Option<i32>,
    pub auge: Auge,
    pub schau: i32,
    pub beine: [i32; 4],
}
pub const VORNE: Vorne = Vorne { y: 0, duck: 0, breit: 0, links: Some(8), rechts: Some(8), auge: Auge::Auf, schau: 0, beine: [0; 4] };

#[derive(Clone, Copy)]
pub struct Dreh {
    pub y: i32,
    pub duck: i32,
    pub nah: Option<i32>,
    pub fern: Option<i32>,
    pub nah_lang: i32,
    pub fern_lang: i32,
    pub auge: Auge,
    pub tief: i32,
    pub fuss: i32,
    pub schritt: [(i32, i32); 4],
}
pub const DREH: Dreh = Dreh { y: 0, duck: 0, nah: Some(5), fern: Some(4), nah_lang: 3, fern_lang: 4, auge: Auge::Auf, tief: 4, fuss: 1, schritt: [(0, 0); 4] };
