//! Claudes Zimmer: ein kleines Bild, das 25-mal pro Sekunde neu gezeichnet und groß angezeigt wird.
use crate::figur::{Auge, DREH, Dreh, Stift, VORNE, Vorne};
use crate::requisiten as req;
use crate::schrift;
use std::collections::VecDeque;

pub type Farbe = eframe::egui::Color32;
pub const fn rgb(r: u8, g: u8, b: u8) -> Farbe {
    Farbe::from_rgb(r, g, b)
}
pub const GRUND: Farbe = rgb(8, 12, 16);
pub const TAFEL: Farbe = rgb(28, 36, 44);
pub const LINIE: Farbe = rgb(51, 64, 76);
pub const TEXT: Farbe = rgb(240, 244, 248);
pub const LEISE: Farbe = rgb(140, 152, 164);
pub const GRUEN: Farbe = rgb(40, 230, 110);
pub const GELB: Farbe = rgb(255, 180, 40);
pub const ROT: Farbe = rgb(255, 98, 87);
pub const BLAU: Farbe = rgb(90, 160, 255);
const HOLZ: Farbe = rgb(140, 100, 60);
const HELL: Farbe = rgb(165, 120, 75);
const TIEF: Farbe = rgb(95, 66, 40);
const DUNKEL: Farbe = rgb(12, 14, 18);

pub const HOCH: usize = 211;
pub const SCHMAL: usize = 640;
const BODEN: i32 = 177;
const LAUF: i32 = 192; // hier stehen Claudes Füße

pub struct Bild {
    pub w: usize,
    pub px: Vec<Farbe>,
    /// Schritte, die nur nachgeholt werden, sieht niemand: dann wird gerechnet, aber nichts gemalt
    blind: bool,
}

impl Bild {
    fn neu(w: usize) -> Bild {
        Bild { w, px: vec![GRUND; w * HOCH], blind: false }
    }
    pub fn r(&mut self, x: i32, y: i32, w: i32, h: i32, c: Farbe) {
        if self.blind {
            return;
        }
        let (x0, x1) = (x.clamp(0, self.w as i32) as usize, (x + w).clamp(0, self.w as i32) as usize);
        for z in y.max(0)..(y + h).min(HOCH as i32) {
            if x1 > x0 {
                self.px[z as usize * self.w + x0..z as usize * self.w + x1].fill(c);
            }
        }
    }
    pub fn text(&mut self, x: i32, y: i32, t: &str, c: Farbe) {
        if !self.blind {
            schrift::zeichnen(t, 1, |a, b, w, h| self.r(x + a, y + b, w, h, c));
        }
    }
    /// Licht: mischt eine Farbe in ein Trapez
    fn licht(&mut self, oben: (i32, i32), unten: (i32, i32), y0: i32, y1: i32, c: Farbe, a: f32) {
        if self.blind {
            return;
        }
        for y in y0..y1 {
            let q = (y - y0) as f32 / (y1 - y0) as f32;
            let an = |o: i32, u: i32| (o as f32 + (u - o) as f32 * q) as i32;
            for x in an(oben.0, unten.0).max(0)..an(oben.1, unten.1).min(self.w as i32) {
                let p = &mut self.px[y as usize * self.w + x as usize];
                *p = p.lerp_to_gamma(c, a);
            }
        }
    }
    fn mini(&mut self, m: &Mini, x: i32, y: i32, w: i32, h: i32) {
        if self.blind {
            return;
        }
        for j in 0..h {
            for i in 0..w {
                self.r(x + i, y + j, 1, 1, m.0[(j * MH / h * MW + i * MW / w) as usize]);
            }
        }
    }
}

const MW: i32 = 28;
const MH: i32 = 20;
/// Sehr kleines Foto für die Szene
#[derive(Clone)]
pub struct Mini(Vec<Farbe>);

impl Mini {
    pub fn aus(bild: &image::RgbImage) -> Mini {
        let k = image::imageops::thumbnail(bild, MW as u32, MH as u32);
        Mini(k.pixels().map(|p| rgb(p[0], p[1], p[2])).collect())
    }
    fn ersatz() -> Mini {
        let mut m = vec![rgb(120, 190, 240); (MW * MH) as usize];
        for y in 0..MH {
            for x in 0..MW {
                if y > 12 - (x - 9).abs().min(8) + 4 || y > 15 {
                    m[(y * MW + x) as usize] = rgb(70, 160, 90);
                }
            }
        }
        Mini(m)
    }
}

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Arbeit {
    Holen,
    Tippen,
    Sichern,
}

#[derive(Clone, Copy, PartialEq, Debug)]
enum Akt {
    Ruhe(u32),
    Schauen(i32),
    Gehen(i32),
    Sausen(i32),
    Fangen(usize),
    Werfen,
    Zwinkern,
    Tippen,
    Wild,
    Schlag,
    Freude,
    Winken,
    Traurig,
    Schlaf,
    Aufwachen,
    Denken,
    Kaffee,
    Knipsen,
    Laptop,
    Katze,
    Flieger,
    Schlange,
    Taschen,
    Tanzen,
    /// hängt an der Maus
    Getragen,
    Fallen,
    Landen,
    Schwindlig,
}

/// So lange ohne Maus und Tasten, dann schläft er ein (60 s, wie auf der Kamera)
const MUEDE: u32 = 1500;
const WORTE: [&str; 6] = ["Grübel...", "Pixel zählen...", "Bugs suchen...", "Tüftel...", "Hmm...", "Träume..."];

struct Teil {
    x: f32,
    y: f32,
    vx: f32,
    vy: f32,
    c: Farbe,
    t: i32,
}

#[derive(Clone, Copy, PartialEq, Debug)]
enum Kante {
    Links,
    Rechts,
    Boden,
    Decke,
}

/// Aufprall: Er wird platt, klebt kurz und schnellt zurück. t zählt die Stufen.
#[derive(Clone, Copy)]
struct Klatsch {
    wo: Kante,
    t: usize,
}
/// (Dicke, Länge) an der Wand und am Boden, von ganz platt bis langgezogen
const AN_WAND: [(i32, i32); 7] = [(5, 25), (5, 26), (6, 24), (8, 20), (12, 15), (20, 10), (22, 9)];
const AM_BODEN: [(i32, i32); 7] = [(4, 28), (4, 29), (5, 26), (7, 22), (10, 18), (15, 13), (17, 11)];
const KLATSCH_ENDE: usize = 7;

struct Flug {
    m: Mini,
    disk: bool,
    von: (f32, f32),
    nach: (f32, f32),
    bogen: f32,
    t: i32,
    dauer: i32,
    /// landet auf dem Kopf statt am Ziel
    kopf: bool,
}

/// Was der Benutzer im Zimmer anklicken kann
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Ding {
    Kamera,
    Monitor,
    Regal,
    Claude,
}

/// Bildschirm der Kamera: geht beim Anstecken an wie die echte und beim Abziehen wieder aus
#[derive(Clone, Copy, PartialEq, Debug)]
enum Schirm {
    Aus,
    /// Startbild, seit so vielen Schritten
    Start(i32),
    An,
    /// fällt zusammen wie ein alter Fernseher
    Zu(i32),
}
const BIOS: [&str; 4] = ["PIXI BIOS", "> CPU  OK", "> USB  OK", "> KARTE"];
const SCHIRM: (i32, i32, i32, i32) = (60, 89, 68, 49);
const TIPPT: i32 = 5; // ab hier kommt der Text
const LAEDT: i32 = TIPPT + 13; // hier wartet der Start auf die Karte
const LOGO_AB: i32 = LAEDT + 4;
const WISCHT: i32 = LOGO_AB + 34;

pub struct Umgebung {
    pub verbunden: bool,
    pub version: String,
    pub neu: usize,
    pub backups: usize,
    pub stunde: f32,
    pub silvester: bool,
    pub foto: Option<Mini>,
}

pub struct Welt {
    grund: Bild,
    grund_fuer: (usize, i32, usize, bool),
    pub bild: Bild,
    pub u: Umgebung,
    x: i32,
    akt: Akt,
    n: u32,
    bis: u32,
    plan: VecDeque<Akt>,
    arbeit: Option<Arbeit>,
    ende: Option<bool>,
    pub sagt: String,
    pub anteil: f32,
    schirm: Schirm,
    /// So viel von der Karte ist gelesen, und wie weit der Balken auf der Kamera schon ist
    pub geladen: f32,
    balken: f32,
    haken: u32,
    post: VecDeque<Mini>,
    stapel: Vec<(Mini, bool)>,
    fluege: Vec<Flug>,
    pub gezeigt: VecDeque<Mini>,
    teile: Vec<Teil>,
    kopf: (i32, i32),
    /// Hier steht sein Laptop
    laptop: Option<i32>,
    t: u32,
    zufall: u32,
    /// Schritte seit der letzten Maus oder Taste
    still: u32,
    wort: usize,
    letzter: u32,
    klicks: (u32, u32),
    /// Genaue Lage und Tempo beim Tragen und Fallen, in seinen Klötzchen
    flug: Teil,
    griff: (f32, f32),
    ziel: (f32, f32),
    geschuettelt: f32,
    klatsch: Klatsch,
    /// so stark wackelt das Zimmer noch
    beben: f32,
    pub lebhaft: bool,
    /// Katze auf dem Heimweg
    katze: Option<i32>,
}

impl Welt {
    pub fn neu(u: Umgebung) -> Welt {
        let an = u.verbunden;
        Welt {
            grund: Bild::neu(SCHMAL), grund_fuer: (0, 0, 0, false), bild: Bild::neu(SCHMAL), u, x: 160, akt: Akt::Winken, n: 0, bis: 32, plan: VecDeque::new(), arbeit: None, ende: None,
            sagt: String::new(), anteil: 0.0, schirm: if an { Schirm::An } else { Schirm::Aus }, geladen: 0.0, balken: 0.0, haken: 0, post: VecDeque::new(), stapel: Vec::new(), fluege: Vec::new(), gezeigt: VecDeque::new(), teile: Vec::new(),
            kopf: (160, 16), laptop: None, t: 0, zufall: 0x9e37_79b9 ^ (u_zeit() | 1), still: 0, wort: 0, letzter: 99, klicks: (0, 0), katze: None,
            flug: Teil { x: 160.0, y: 0.0, vx: 0.0, vy: 0.0, c: TEXT, t: 0 }, griff: (0.0, 0.0), ziel: (0.0, 0.0), geschuettelt: 0.0,
            klatsch: Klatsch { wo: Kante::Boden, t: KLATSCH_ENDE }, beben: 0.0, lebhaft: true,
        }
    }

    fn wuerfel(&mut self, n: u32) -> u32 {
        self.zufall ^= self.zufall << 13;
        self.zufall ^= self.zufall >> 17;
        self.zufall ^= self.zufall << 5;
        self.zufall % n
    }
    fn streu(&mut self, weit: f32) -> f32 {
        (self.wuerfel(1000) as f32 / 500.0 - 1.0) * weit
    }

    // ---------- von außen ----------

    /// Die Kamera steckt, gelesen ist sie noch nicht
    pub fn einschalten(&mut self) {
        if matches!(self.schirm, Schirm::Aus | Schirm::Zu(_)) {
            (self.schirm, self.geladen, self.balken) = (Schirm::Start(0), 0.0, 0.0);
        }
    }

    pub fn verbunden(&mut self, an: bool) {
        if an {
            self.einschalten();
        } else if matches!(self.schirm, Schirm::Start(_) | Schirm::An) {
            self.schirm = Schirm::Zu(0);
        }
        if an != self.u.verbunden {
            self.u.verbunden = an;
            if self.arbeit.is_none() {
                self.plan.clear();
                self.still = 0;
                if self.in_der_luft() {
                    self.plan.push_back(if an { Akt::Freude } else { Akt::Taschen });
                } else if an && self.akt == Akt::Schlaf {
                    self.plan.push_back(Akt::Freude);
                    self.los(Akt::Aufwachen);
                } else if an {
                    self.los(Akt::Freude);
                } else {
                    self.plan.push_back(Akt::Taschen);
                    self.los(Akt::Traurig);
                }
            }
        }
    }

    pub fn anfangen(&mut self, a: Arbeit, post: Vec<Mini>) {
        (self.arbeit, self.ende, self.anteil, self.haken) = (Some(a), None, 0.0, 0);
        self.post = post.into();
        self.plan.clear();
        if self.akt == Akt::Schlaf {
            self.los(Akt::Aufwachen);
        } else if !self.in_der_luft() && !matches!(self.akt, Akt::Freude | Akt::Traurig | Akt::Wild | Akt::Schlag | Akt::Aufwachen) {
            self.los(Akt::Ruhe(1));
        }
    }

    pub fn fertig(&mut self, gut: bool) {
        self.ende = Some(gut);
        if gut {
            self.anteil = 1.0;
        }
    }

    pub fn beschaeftigt(&self) -> bool {
        self.arbeit.is_some()
    }

    pub fn schlaeft(&self) -> bool {
        self.akt == Akt::Schlaf
    }

    /// Maus oder Taste: er wacht auf oder bleibt wach
    pub fn wach(&mut self) {
        self.still = 0;
        if self.akt == Akt::Schlaf {
            self.los(Akt::Aufwachen);
        }
    }

    // ---------- Herumtragen ----------

    fn in_der_luft(&self) -> bool {
        matches!(self.akt, Akt::Getragen | Akt::Fallen | Akt::Landen)
    }
    #[cfg(debug_assertions)]
    pub fn mitte(&self) -> (i32, i32) {
        (self.kopf.0 * 2, LAUF - self.kopf.1 * 2 + 12)
    }
    pub fn getragen(&self) -> bool {
        self.akt == Akt::Getragen
    }

    /// Maus in Punkten des Zimmers. Er bleibt genau dort hängen, wo er gepackt wurde.
    pub fn greifen(&mut self, x: f32, y: f32) {
        let (mx, my) = (x / 2.0, (LAUF as f32 - y) / 2.0);
        let hoch = if self.akt == Akt::Fallen { self.flug.y } else { 0.0 };
        (self.flug.x, self.flug.y) = (self.x as f32, hoch);
        self.griff = (self.flug.x - mx, hoch - my);
        (self.flug.vx, self.flug.vy, self.geschuettelt, self.still) = (0.0, 0.0, 0.0, 0);
        self.laptop = None;
        if self.arbeit.is_none() {
            self.plan.clear();
        }
        self.los(Akt::Getragen);
        self.halten(x, y);
    }

    pub fn halten(&mut self, x: f32, y: f32) {
        self.still = 0;
        self.ziel = (x / 2.0 + self.griff.0, (LAUF as f32 - y) / 2.0 + self.griff.1);
    }

    pub fn loslassen(&mut self) {
        if self.getragen() {
            // Was er der Maus noch hinterherhinkt, zählt als Schwung mit, sonst geht ein schneller Wurf verloren
            let mehr = |v: f32, rest: f32| if rest.abs() * 0.55 > v.abs() { rest * 0.55 } else { v };
            let f = &mut self.flug;
            f.vx = mehr(f.vx, self.ziel.0 - f.x).clamp(-15.0, 15.0);
            f.vy = mehr(f.vy, self.ziel.1 - f.y).clamp(-10.0, 8.0);
            self.klatsch.t = KLATSCH_ENDE;
            self.los(Akt::Fallen);
        }
    }

    fn aufprall(&mut self, wo: Kante, wucht: f32) {
        // Je fester, desto platter und länger
        self.klatsch = Klatsch { wo, t: if wucht > 6.0 { 0 } else if wucht > 3.5 { 2 } else { 3 } };
        self.beben = self.beben.max((wucht * 0.45).min(5.0));
        self.geschuettelt += if wucht > 6.0 { 1.5 } else { 0.5 };
        let (x, y) = (self.flug.x, self.flug.y);
        for i in 0..(wucht * 1.6) as i32 {
            let (a, b) = (self.streu(1.3), self.wuerfel(100) as f32 / 40.0);
            let c = [TEXT, GELB, rgb(150, 128, 112)][i as usize % 3];
            let (px, py, vx, vy) = match wo {
                Kante::Links => (1.0, y + 8.0, b, a + 1.0),
                Kante::Rechts => (self.bild.w as f32 / 2.0 - 2.0, y + 8.0, -b, a + 1.0),
                Kante::Boden => (x, 1.0, a * 2.0, b + 0.6),
                Kante::Decke => (x, y + 14.0, a * 2.0, -b),
            };
            self.teile.push(Teil { x: px, y: py, vx, vy, c, t: 0 });
        }
    }

    /// Nach einem Aufprall verrutscht das ganze Bild kurz
    fn wackeln(&mut self) {
        if self.beben < 0.8 {
            self.beben = 0.0;
            return;
        }
        if self.bild.blind {
            self.beben *= 0.72;
            return;
        }
        let g = self.beben.round() as i32;
        let (dx, dy) = [(g, g / 2), (-g, 0), (g / 2, -g / 2), (-g / 2, g / 2)][self.t as usize % 4];
        let (w, h, alt) = (self.bild.w as i32, HOCH as i32, self.bild.px.clone());
        for y in 0..h {
            for x in 0..w {
                self.bild.px[(y * w + x) as usize] = alt[((y + dy).clamp(0, h - 1) * w + (x + dx).clamp(0, w - 1)) as usize];
            }
        }
        self.beben *= 0.72;
    }

    fn bewegen(&mut self) {
        let (rand, decke) = (self.bild.w as f32 / 2.0 - 13.0, LAUF as f32 / 2.0 - 17.0);
        let f = &mut self.flug;
        match self.akt {
            Akt::Getragen => {
                // Er hinkt der Maus etwas nach, daraus entsteht der Schwung beim Loslassen
                let (x, y) = (f.x + (self.ziel.0 - f.x) * 0.55, f.y + (self.ziel.1 - f.y) * 0.55);
                let (x, y) = (x.clamp(13.0, rand), y.clamp(0.0, decke));
                if (x - f.x) * f.vx < -2.0 {
                    self.geschuettelt += 1.0;
                }
                (f.vx, f.vy, f.x, f.y) = (x - f.x, y - f.y, x, y);
            }
            Akt::Fallen => {
                if self.klatsch.t < KLATSCH_ENDE {
                    // Klebt fest; an der Wand rutscht er ein Stück
                    self.klatsch.t += 1;
                    if matches!(self.klatsch.wo, Kante::Links | Kante::Rechts) {
                        f.y = (f.y - 0.5).max(0.0);
                    }
                    self.x = f.x.round() as i32;
                    return;
                }
                f.vy -= 0.5;
                f.x += f.vx;
                f.y += f.vy;
                let aussen = rand + 4.0;
                if !(9.0..=aussen).contains(&f.x) {
                    let wucht = f.vx.abs();
                    let wo = if f.x < 9.0 { Kante::Links } else { Kante::Rechts };
                    f.x = f.x.clamp(9.0, aussen);
                    f.vx *= -0.72;
                    f.vy = f.vy.max(0.0) * 0.6 + (wucht * 0.18).min(2.0);
                    f.y = f.y.max(0.0);
                    self.x = f.x.round() as i32;
                    if wucht > 1.5 {
                        self.aufprall(wo, wucht);
                    }
                    return;
                }
                if f.y > decke {
                    let wucht = f.vy;
                    (f.y, f.vy) = (decke, -wucht * 0.4);
                    self.x = f.x.round() as i32;
                    if wucht > 2.0 {
                        self.aufprall(Kante::Decke, wucht);
                    }
                    return;
                }
                if f.y <= 0.0 {
                    f.y = 0.0;
                    let wucht = -f.vy;
                    if wucht > 3.2 {
                        (f.vy, f.vx) = (wucht * 0.48, f.vx * 0.7);
                        self.x = f.x.round() as i32;
                        self.aufprall(Kante::Boden, wucht);
                        return;
                    } else {
                        (f.vx, f.vy) = (0.0, 0.0);
                        f.x = f.x.clamp(13.0, rand);
                        self.x = f.x.round() as i32;
                        if self.geschuettelt >= 3.0 {
                            self.plan.push_front(Akt::Schwindlig);
                        }
                        let (l, r) = (self.links(), self.rechts());
                        if self.arbeit.is_none() && !(l..=r).contains(&self.x) {
                            let i = self.plan.len().min((self.geschuettelt >= 3.0) as usize);
                            self.plan.insert(i, Akt::Gehen(self.x.clamp(l + 8, r - 8)));
                        }
                        return self.los(Akt::Landen);
                    }
                }
            }
            _ => return,
        }
        self.x = self.flug.x.round() as i32;
    }

    pub fn stups(&mut self) {
        self.still = 0;
        if self.in_der_luft() {
            return;
        }
        self.klicks = if self.t - self.klicks.1 < 20 { (self.klicks.0 + 1, self.t) } else { (1, self.t) };
        if self.klicks.0 == 5 && self.arbeit.is_none() {
            self.klicks.0 = 0;
            self.plan.clear();
            return self.los(Akt::Tanzen); // geheim
        }
        if self.arbeit.is_none() && !matches!(self.akt, Akt::Freude | Akt::Winken | Akt::Aufwachen | Akt::Tanzen) {
            let a = if self.akt == Akt::Schlaf { Akt::Aufwachen } else if self.wuerfel(2) == 0 { Akt::Winken } else { Akt::Freude };
            self.plan.clear();
            self.los(a);
        }
    }

    pub fn wo(&self, x: i32, y: i32) -> Option<Ding> {
        let (c, r) = self.versatz();
        let in_ = |a: i32, b: i32, w: i32, h: i32| (a..a + w).contains(&x) && (b..b + h).contains(&y);
        let (kx, ky) = (self.kopf.0 * 2, LAUF - self.kopf.1 * 2);
        if in_(kx - 24, ky, 48, (LAUF - ky).min(38)) {
            Some(Ding::Claude)
        } else if in_(48, 70, 120, 80) {
            Some(Ding::Kamera)
        } else if in_(458 + r, 45, 122, 98) {
            Some(Ding::Monitor)
        } else if in_(346 + c, 14, 92, 84) {
            Some(Ding::Regal)
        } else {
            None
        }
    }

    fn versatz(&self) -> (i32, i32) {
        let r = self.bild.w as i32 - SCHMAL as i32;
        (r / 2, r)
    }
    fn links(&self) -> i32 {
        110
    }
    fn rechts(&self) -> i32 {
        196 + self.versatz().1 / 2
    }

    // ---------- Ablauf ----------

    fn los(&mut self, a: Akt) {
        // Die Katze geht nach Hause, egal warum er aufhört
        match self.akt {
            Akt::Katze if self.n > 0 => self.katze = Some(self.katze_x()),
            Akt::Schlaf if self.n > 200 => self.katze = Some(self.x * 2 + 26),
            _ => {}
        }
        self.wort = self.wuerfel(6) as usize;
        (self.akt, self.n) = (a, 0);
        self.bis = self.dauer(); // vorher festlegen: Beim Werfen wird der Stapel kleiner
        if a == Akt::Freude {
            self.konfetti(if self.ende.is_some() || self.haken > 0 { 34 } else { 0 });
        }
    }

    fn konfetti(&mut self, n: usize) {
        for i in 0..n {
            let (vx, vy) = (self.streu(2.6), 2.8 + self.streu(1.2));
            let c = [GRUEN, GELB, ROT, BLAU, TEXT][i % 5];
            self.teile.push(Teil { x: self.x as f32, y: 6.0, vx, vy, c, t: 0 });
        }
    }

    fn dauer(&self) -> u32 {
        match self.akt {
            Akt::Ruhe(n) => n,
            Akt::Schauen(_) => 40,
            Akt::Gehen(_) => 9998,
            Akt::Sausen(_) => 20,
            Akt::Fangen(k) => 6 * k as u32 + 12,
            Akt::Werfen => 8 * self.stapel.len().max(1) as u32 + 4,
            Akt::Zwinkern => 13,
            Akt::Tippen => 36,
            Akt::Wild => 40,
            Akt::Schlag => 16,
            Akt::Freude => 27,
            Akt::Winken => 32,
            Akt::Traurig => 50,
            Akt::Schlaf => u32::MAX,
            Akt::Aufwachen => if self.arbeit.is_some() { 12 } else { 50 },
            Akt::Denken => 135,
            Akt::Kaffee => 125,
            Akt::Knipsen => 115,
            Akt::Laptop => 150,
            Akt::Katze => self.katze_an() as u32 + 62,
            Akt::Flieger => 130,
            Akt::Schlange => (self.x * 2 - 30) as u32 * 2 / 3 + 36,
            Akt::Taschen => 60,
            Akt::Tanzen => 150,
            Akt::Getragen | Akt::Fallen => u32::MAX,
            Akt::Landen => 10,
            Akt::Schwindlig => 55,
        }
    }

    fn weiter(&mut self) {
        if let Some(a) = self.plan.pop_front() {
            return self.los(a);
        }
        let (l, r) = (self.links(), self.rechts());
        if let Some(a) = self.arbeit {
            let am_pc = (self.x - r).abs() < 3;
            // Erst mindestens eine Runde zeigen, dann das Ergebnis
            if let (Some(gut), true) = (self.ende, self.haken > 0) {
                (self.arbeit, self.ende) = (None, None);
                self.sagt.clear();
                if gut && a == Arbeit::Tippen {
                    self.plan.extend([Akt::Wild, Akt::Schlag, Akt::Freude, Akt::Ruhe(30)]);
                } else {
                    self.plan.extend(if gut { [Akt::Freude, Akt::Ruhe(30)] } else { [Akt::Traurig, Akt::Ruhe(30)] });
                }
                self.haken = 2;
                return self.weiter();
            }
            self.haken = 1;
            match a {
                Arbeit::Tippen if self.laptop.is_none() => {
                    if !am_pc {
                        self.plan.push_back(Akt::Sausen(r));
                    }
                    self.plan.push_back(Akt::Zwinkern);
                    self.plan.push_back(Akt::Tippen);
                }
                Arbeit::Tippen => self.plan.push_back(Akt::Tippen),
                _ => {
                    if (self.x - l).abs() > 2 {
                        self.plan.push_back(Akt::Sausen(l));
                    }
                    let k = if a == Arbeit::Sichern { 1 } else { self.post.len().clamp(1, 3) };
                    self.plan.extend([Akt::Fangen(k), Akt::Sausen(r), Akt::Werfen]);
                }
            }
            return self.weiter();
        }
        self.haken = 0;
        self.laptop = None;
        if self.still > MUEDE {
            return self.los(Akt::Schlaf);
        }
        // Nach jeder Sache erst etwas Ruhe, und nie zweimal dasselbe
        if !matches!(self.akt, Akt::Ruhe(_)) {
            let n = 60 + self.wuerfel(110);
            return self.los(Akt::Ruhe(n));
        }
        if !self.lebhaft {
            return self.los(Akt::Ruhe(200));
        }
        let mut k = self.wuerfel(12);
        if k == self.letzter {
            k = (k + 1) % 12;
        }
        self.letzter = k;
        let a = match k {
            0 | 1 => Akt::Gehen(l + self.wuerfel((r - l).max(1) as u32) as i32),
            2 => Akt::Schauen(1),
            3 => Akt::Schauen(-1),
            4 => Akt::Winken,
            5 => Akt::Denken,
            6 => Akt::Kaffee,
            7 => Akt::Knipsen,
            8 => Akt::Laptop,
            9 => Akt::Katze,
            10 => Akt::Flieger,
            _ => Akt::Schlange,
        };
        self.los(a);
    }

    /// Ein Schritt, 25-mal pro Sekunde
    #[cfg(test)]
    fn schritt(&mut self, w: usize) {
        self.schritte(w, 1);
    }
    /// Mehrere Schritte auf einmal: gemalt wird nur der letzte
    pub fn schritte(&mut self, w: usize, n: u32) {
        for i in (0..n).rev() {
            self.ein_schritt(w, i == 0);
        }
    }

    fn ein_schritt(&mut self, w: usize, malen: bool) {
        if w.max(SCHMAL) != self.bild.w {
            self.bild = Bild::neu(w.max(SCHMAL));
            self.x = self.x.clamp(self.links(), self.rechts());
        }
        self.t += 1;
        self.n += 1;
        self.still += 1;
        if self.still > MUEDE && matches!(self.akt, Akt::Ruhe(_)) && self.arbeit.is_none() && self.plan.is_empty() {
            self.los(Akt::Schlaf);
        }
        if self.n > self.bis {
            self.weiter();
        }
        self.schirm_weiter();
        self.bewegen();
        self.bild.blind = !malen;
        if malen {
            self.grund_malen();
            self.bild.px.copy_from_slice(&self.grund.px);
            self.beleben();
        }
        self.claude();
        self.fliegen();
        self.wackeln();
        self.bild.blind = false;
    }

    fn schirm_weiter(&mut self) {
        self.schirm = match self.schirm {
            Schirm::Start(LAEDT) => {
                // Der Balken zeigt, was wirklich gelesen ist, läuft aber weich hinterher
                let ziel = if self.u.verbunden { 1.0 } else { self.geladen.min(0.95) };
                self.balken += (ziel - self.balken).clamp(0.0, 0.08);
                Schirm::Start(LAEDT + (self.balken >= 1.0) as i32)
            }
            // Gibt es schon Arbeit, wird das Logo übersprungen
            Schirm::Start(n) if n > LAEDT && n < WISCHT && self.arbeit.is_some() => Schirm::Start(WISCHT),
            Schirm::Start(n) if n * 4 >= (WISCHT * 4 + SCHIRM.3) => Schirm::An,
            Schirm::Start(n) => Schirm::Start(n + 1),
            Schirm::Zu(n) if n >= 12 => Schirm::Aus,
            Schirm::Zu(n) => Schirm::Zu(n + 1),
            s => s,
        };
    }

    /// Das Startbild, klein wie auf der Kamera: Text, Balken, Logo
    fn startbild(b: &mut Bild, n: i32, balken: f32) {
        let (sx, sy, sw, sh) = SCHIRM;
        let ab = ((n - WISCHT) * 4).clamp(0, sh); // von oben kommt schon das richtige Bild
        if n < TIPPT {
            // Die Röhre geht auf
            b.r(sx, sy, sw, sh, DUNKEL);
            let h = (n * n * 2 + 1).min(sh);
            b.r(sx, sy + (sh - h) / 2, sw, h, if n < 3 { TEXT } else { rgb(70, 110, 90) });
            return;
        }
        let mut r = |x: i32, y: i32, w: i32, h: i32, c: Farbe| {
            let (x0, x1, y0, y1) = (x.max(0), (x + w).min(sw), y.max(ab), (y + h).min(sh));
            if x1 > x0 && y1 > y0 {
                b.r(sx + x0, sy + y0, x1 - x0, y1 - y0, c);
            }
        };
        r(0, 0, sw, sh, DUNKEL);
        if n < LOGO_AB {
            let mut zeichen = ((n - TIPPT) * 3) as usize;
            for (i, z) in BIOS.iter().enumerate() {
                let da = &z[..zeichen.min(z.len())];
                schrift::zeichnen(da, 1, |x, y, w, h| r(3 + x, 3 + i as i32 * 9 + y, w, h, if i == 0 { LEISE } else { GRUEN }));
                zeichen = zeichen.saturating_sub(z.len());
            }
            if n >= LAEDT {
                r(3, 40, 62, 6, LINIE);
                for i in 0..10 {
                    if (i as f32) < balken * 10.0 {
                        r(4 + i * 6, 41, 5, 4, GRUEN);
                    }
                }
            }
        } else {
            let t = n - LOGO_AB;
            for (y, z) in crate::teile::LOGO.iter().enumerate().take(t as usize + 1) {
                let y = y as i32;
                // Die Zeilen fliegen von links und rechts ein
                let weg = (6 - (t - y)).clamp(0, 6) * 12 * if y % 2 == 1 { 1 } else { -1 };
                for x in (0..16).filter(|x| z & (0x8000 >> x) != 0) {
                    r(18 + x * 2 + weg, 7 + y * 2, 2, 2, GRUEN);
                }
            }
            if t >= 12 {
                let name = "PIXELOS";
                schrift::zeichnen(&name[..((t - 11) as usize).min(name.len())], 1, |x, y, w, h| r(14 + x, 36 + y, w, h, TEXT));
            }
        }
    }

    fn katze_x(&self) -> i32 {
        (self.n as i32 * 3 - 26).min(self.x * 2 - 33)
    }
    fn katze_an(&self) -> i32 {
        (self.x * 2 - 33 + 26) / 3 + 1
    }

    // ---------- Claude ----------

    fn claude(&mut self) {
        let (n, x, t) = (self.n as i32, self.x, self.t);
        let blinzelt = t % 97 < 3 || t % 230 < 3;
        let auf = if blinzelt { Auge::Zu } else { Auge::Auf };
        let schatten = if self.akt == Akt::Freude { 14 } else if matches!(self.akt, Akt::Getragen | Akt::Fallen) { (20 - self.flug.y as i32 / 5).max(6) } else { 20 };
        let (fy, fvx, fvy) = (self.flug.y.round() as i32, self.flug.vx, self.flug.vy);
        self.bild.r(x * 2 - schatten, LAUF - 1, schatten * 2, 3, rgb(52, 30, 44));
        let mut wackeln = 0;
        let (silvester, wort) = (self.u.silvester, WORTE[self.wort]);
        let mut purzelt = false;
        let (klatsch, breit_u) = (self.klatsch, self.bild.w as i32 / 2);
        // Wie weit die Maus ihn über den Rand hinaus drückt
        let (druck_x, druck_y) = (self.ziel.0 - self.flug.x, -self.ziel.1);
        // Ecke, von der aus die Kamera ihre Sachen zeichnet
        let ecke = |k: (i32, i32)| (k.0 * 2 - 15, LAUF - k.1 * 2);
        let mut lap: Option<(i32, i32, i32)> = self.laptop.map(|k| (k, 0, 2)); // Kante, Höhe, wie weit offen
        let mut s = Stift { b: &mut self.bild, boden: LAUF };
        self.kopf = match self.akt {
            Akt::Ruhe(_) => s.vorne(x, Vorne { auge: auf, duck: (t / 14 % 4 == 0) as i32, ..VORNE }),
            Akt::Schauen(0) => s.vorne(x, Vorne { auge: if n < 14 { Auge::Zwinker } else { Auge::Auf }, ..VORNE }),
            Akt::Schauen(r) => s.dreh(x, r, Dreh { auge: if n > 14 && n < 24 { Auge::Gross } else { auf }, ..DREH }),
            Akt::Schlaf => {
                let k = s.vorne(x, Vorne { auge: Auge::Zu, duck: 3 + (t / 25 % 2) as i32, links: Some(4), rechts: Some(4), ..VORNE });
                let (kx, ky) = ecke(k);
                req::sache(&mut self.bild, kx + 6, ky - 9, &req::MUETZE, false);
                if n > 200 {
                    // Die Katze legt sich dazu
                    let an = (LAUF - 9 + ((240 - n) / 5).max(0)).min(LAUF);
                    req::sache(&mut self.bild, x * 2 + 26, an + (t / 25 % 2) as i32, &req::KATZE_SCHLAEFT[..((LAUF - an).max(0) as usize).min(9)], false);
                }
                for i in 0..(t / 14 % 4) as i32 {
                    self.bild.text((x + 11 + i * 4) * 2, LAUF - 40 - i * 12, if i == 2 { "Z" } else { "z" }, TEXT);
                }
                k
            }
            Akt::Aufwachen => {
                // geweckt: die Mütze fliegt, dann tut er, als hätte er gearbeitet
                if n < 14 {
                    let h = [0, 1, 2, 3, 3, 2, 1, 0][n.min(7) as usize];
                    let k = s.vorne(x, Vorne { y: h, links: Some(13), rechts: Some(13), auge: Auge::Gross, ..VORNE });
                    let (kx, _) = ecke(k);
                    let ky = LAUF - 32;
                    req::sache(&mut self.bild, kx + 6 + n * 4, ky - 11 - n * 3 + n * n / 3, &req::MUETZE, false);
                    self.bild.r(kx + 14, ky - 24 - h * 2, 3, 8, ROT);
                    self.bild.r(kx + 14, ky - 14 - h * 2, 3, 3, ROT);
                    k
                } else {
                    s.laptop(x - 9, -req::tief(n - 14, 36, 6), -1, if n < 17 { 1 } else { 2 });
                    s.dreh(x, -1, Dreh { nah: Some(if n / 2 % 2 == 0 { 3 } else { 1 }), fern: Some(if n / 2 % 2 == 0 { 1 } else { 3 }), auge: if n % 20 < 6 { Auge::Eng } else { Auge::Auf }, ..DREH })
                }
            }
            Akt::Denken => {
                if n < 98 {
                    let auge = if n < 28 { auf } else if n % 40 < 3 { Auge::Zu } else { Auge::Hoch };
                    let k = s.vorne(x, Vorne { auge, schau: if n / 24 % 2 == 1 { -1 } else { 1 }, ..VORNE });
                    if n >= 28 {
                        req::blase(&mut self.bild, x * 2, ecke(k).1 - 21, wort, Some(n));
                    }
                    k
                } else {
                    let h = [0, 1, 2, 3, 2, 1, 0][(n - 98).min(6) as usize];
                    let k = s.vorne(x, Vorne { y: h, links: Some(13), rechts: Some(13), auge: Auge::Froh, ..VORNE });
                    req::funke(&mut self.bild, x * 2, ecke(k).1 - 14, if n & 2 == 0 { 3 } else { 4 }, GELB);
                    k
                }
            }
            Akt::Kaffee => {
                let trinkt = (40..62).contains(&n) || (78..96).contains(&n);
                let auge = if trinkt { Auge::Zu } else if n >= 62 { Auge::Froh } else { auf };
                let k = s.vorne(x, Vorne { auge, links: Some(if trinkt { 6 } else { 5 }), schau: if trinkt { 0 } else { -1 }, ..VORNE });
                let (kx, ky) = ecke(k);
                if trinkt {
                    req::tasse(&mut self.bild, kx + 8, ky + 11);
                    req::herz(&mut self.bild, kx + 11, ky - 9 - (n - 40) % 38 / 2);
                } else {
                    req::tasse(&mut self.bild, kx - 21, ky + 6);
                    req::dampf(&mut self.bild, kx - 15, ky + 3, n);
                }
                k
            }
            Akt::Knipsen => {
                let hoch = if n < 32 { 0 } else if n < 38 { (n - 32) * 11 / 6 } else if n < 56 { 11 } else if n < 62 { (62 - n) * 11 / 6 } else { 0 };
                let arm = if n < 66 { None } else { Some(8) };
                let k = s.vorne(x, Vorne { auge: if n < 66 { auf } else { Auge::Froh }, links: arm, rechts: arm, ..VORNE });
                let (kx, ky) = ecke(k);
                let b = &mut self.bild;
                req::sache(b, kx + 7, ky + 14 - hoch, &req::KAMERA, false);
                for h in [2, 23] {
                    b.r(kx + h, ky + 17 - hoch, 5, 6, rgb(189, 101, 75));
                }
                if (46..52).contains(&n) {
                    let r = if n < 49 { n - 45 } else { 52 - n } * 9;
                    for i in -r..=r {
                        let d = (r - i.abs()).pow(2) / (r * 3) + 1;
                        b.r(kx + 15 + i, ky + 8 - d, 1, 2 * d, TEXT);
                        b.r(kx + 15 - d, ky + 8 + i, 2 * d, 1, TEXT);
                    }
                }
                if n >= 66 {
                    req::sache(b, kx - 21, ky - 2 - (n >= 74) as i32, &req::POLAROID, false);
                }
                k
            }
            Akt::Laptop => {
                s.laptop(x - 9, -req::tief(n - 14, 116, 2), -1, if (20..26).contains(&n) || (120..124).contains(&n) { 1 } else if (26..120).contains(&n) { 2 } else { 0 });
                let k = if (24..122).contains(&n) {
                    let q = n / 2 % 2 == 0;
                    s.dreh(x, -1, Dreh { duck: 1, nah: Some(if q { 3 } else { 1 }), fern: Some(if q { 1 } else { 3 }), auge: auf, ..DREH })
                } else {
                    s.vorne(x, Vorne { auge: if n >= 122 { Auge::Froh } else { auf }, ..VORNE })
                };
                if (24..122).contains(&n) {
                    req::funke(&mut self.bild, x * 2, ecke(k).1 - 10, [0, 1, 2, 3, 4, 3, 2, 1][(n / 3 & 7) as usize], rgb(217, 119, 87));
                }
                k
            }
            Akt::Katze => {
                let (an, cx) = ((x * 2 - 7) / 3 + 1, (n * 3 - 26).min(x * 2 - 33));
                if n < an + 6 {
                    let k = s.dreh(x, -1, Dreh { auge: auf, nah: Some(5), ..DREH });
                    if n < an {
                        req::katze(&mut self.bild, cx, LAUF, n);
                    } else {
                        req::sache(&mut self.bild, cx, LAUF - 16, &req::KATZE_SITZT, false);
                    }
                    k
                } else {
                    let k = s.vorne(x, Vorne { auge: Auge::Froh, links: None, ..VORNE });
                    let b = &mut self.bild;
                    req::sache(b, cx, LAUF - 16, &req::KATZE_SITZT, false);
                    b.r(cx + 1, LAUF - 12, 11, 2, rgb(136, 136, 156)); // Augen zu, genießt
                    b.r(cx + 2, LAUF - 11, 3, 1, rgb(0, 0, 0));
                    b.r(cx + 8, LAUF - 11, 3, 1, rgb(0, 0, 0));
                    req::herz(b, cx + 2, LAUF - 28 - n % 18);
                    let z = n / 3 % 2;
                    Stift { b, boden: LAUF }.arm(x - 14 - z, 8, 6 + z, 2, false);
                    k
                }
            }
            Akt::Flieger => {
                let (auge, arm) = match n {
                    0..=23 => (auf, None),
                    24..=57 => (Auge::Froh, Some(if n / 4 % 2 == 0 { 12 } else { 10 })),
                    58..=93 => (auf, Some(8)),
                    94..=103 => (Auge::Gross, Some(13)),
                    104..=111 => (Auge::Hoch, Some(8)),
                    _ => (Auge::Froh, Some(8)),
                };
                let k = s.vorne(x, Vorne { auge, links: arm.or(Some(7)), rechts: if n >= 94 { arm } else { Some(8) }, schau: if n < 94 { -1 } else { 0 }, ..VORNE });
                let (kx, ky) = ecke(k);
                let b = &mut self.bild;
                match n {
                    0..=23 => req::sache(b, kx - 20, ky + 4, &req::FLIEGER, false),
                    24..=65 => {
                        let f = n - 24;
                        req::sache(b, kx - 20 - f * 9, ky + 4 - f * 2 + f * f / 60, &req::FLIEGER, false);
                    }
                    66..=93 => {
                        let f = 94 - n;
                        req::sache(b, kx + 7 - f * 14, ky - 6 - f * 2 + f * f / 40, &req::FLIEGER, true);
                    }
                    _ => req::sache(b, kx + 7, ky - 6, &req::FLIEGER, true),
                }
                k
            }
            Akt::Schlange => {
                // die Schlange aus dem Spiel bekommt einen Apfel und wächst
                let ecke_x = x * 2 - 30;
                let da = ecke_x / 3;
                let satt = n >= da + 2;
                let k = s.vorne(x, Vorne { auge: if satt { Auge::Froh } else { auf }, schau: if satt { 0 } else { -1 }, links: Some(if n < da - 28 { 6 } else if satt && n / 4 % 2 == 0 { 12 } else { 8 }), ..VORNE });
                let kopf = if n < da + 2 { n * 3 } else if n < da + 10 { ecke_x + 6 } else { ecke_x + 6 + (n - da - 10) * 3 };
                let b = &mut self.bild;
                for i in (0..if n < da + 6 { 5 } else { 6 }).rev() {
                    let p = kopf - i * 9;
                    let (sx, sy) = if p < ecke_x { (p - 9, LAUF - 8) } else if p < ecke_x + 9 { (ecke_x - 9, LAUF - 8 - (p - ecke_x)) } else { (ecke_x - 9 - (p - ecke_x - 9), LAUF - 17) };
                    b.r(sx, sy, 8, 8, if i > 0 { GRUEN } else { GELB });
                    if i == 0 {
                        b.r(sx + if p < ecke_x + 9 { 5 } else { 1 }, sy + 2, 2, 2, rgb(0, 0, 0));
                    }
                }
                if n < da + 4 {
                    let (ax, ay) = if n < da - 28 { (x * 2 - 30, LAUF - 26) } else { (ecke_x + 2, LAUF - 8) };
                    b.r(ax, ay + 1, 8, 7, ROT);
                    b.r(ax + 4, ay - 1, 2, 2, rgb(70, 170, 80));
                } else if n < da + 26 {
                    req::herz(b, ecke_x - 8, LAUF - 26 - (n - da - 4) / 2);
                }
                k
            }
            Akt::Taschen => {
                let leer = n / 10 % 2 == 1;
                let k = s.vorne(x, Vorne { auge: if leer { Auge::Traurig } else { Auge::Auf }, schau: if leer { 0 } else if n / 20 % 2 == 1 { 1 } else { -1 }, ..VORNE });
                for (seite, lang) in [(-23, leer), (16, !leer)] {
                    self.bild.r(x * 2 + seite, LAUF - 14, 7, if lang { 9 } else { 5 }, TEXT);
                    self.bild.r(x * 2 + seite, LAUF - 15, 7, 1, LEISE);
                }
                req::blase(&mut self.bild, x * 2, ecke(k).1 - 21, "?", None);
                k
            }
            Akt::Tanzen => {
                let b = s.b;
                let w = b.w as i32;
                let runter = n.min(150 - n).clamp(0, 26);
                if runter > 16 {
                    for i in 0..26 {
                        let (lx, c) = ((i * 47 + if i % 2 == 1 { n * 3 } else { 3 * (400 - n) }) % w, [GELB, req::ROSA, BLAU, GRUEN][i as usize % 4]);
                        b.licht((lx, lx + 10), (lx, lx + 10), 8 + i * 37 % 160, 15 + i * 37 % 160, c, 0.5);
                    }
                }
                req::discokugel(b, x * 2, runter, n);
                for i in 0..3 {
                    req::noten(b, x * 2 - 70 + i * 62, LAUF - 46 - (n + i * 13) % 40);
                }
                let q = n / 5 % 2 == 0;
                let mut s = Stift { b, boden: LAUF };
                s.vorne(x + if n / 10 % 2 == 0 { 1 } else { -1 }, Vorne { y: [0, 1, 2, 2, 1][(n % 5) as usize], auge: Auge::Cool, links: Some(if q { 13 } else { 6 }), rechts: Some(if q { 6 } else { 13 }), ..VORNE })
            }
            Akt::Getragen => {
                // Die Beine baumeln, bei Tempo wehen sie hinterher
                let zapp = |i: i32| ((n / 3 + i) % 4 == 0) as i32;
                if druck_x.abs() > 5.0 && (x <= 14 || x >= breit_u - 14) {
                    // an die Wand gedrückt
                    let d = (druck_x.abs() as i32 / 3).min(10);
                    let (w, h) = (16 - d, 12 + d);
                    s.matsch(if druck_x > 0.0 { breit_u - w } else { 0 }, fy + 4, w, h, druck_x.signum() as i32, Auge::Eng)
                } else if druck_y > 5.0 && fy <= 1 {
                    // auf den Boden gedrückt
                    let d = (druck_y as i32 / 3).min(8);
                    s.matsch(x - 8 - d / 2, 0, 16 + d / 2 * 2, 12 - d, 0, Auge::Eng)
                } else if fvx.abs() > 1.6 {
                    let w = -(fvx.abs().min(6.0) as i32);
                    s.dreh(x, if fvx > 0.0 { 1 } else { -1 }, Dreh { y: fy, nah: Some(8), fern: Some(7), auge: if fvx.abs() > 5.0 { Auge::Eng } else { Auge::Gross }, fuss: 0, schritt: [(w, zapp(0)), (w, zapp(2)), (w, zapp(1)), (w, zapp(3))], ..DREH })
                } else {
                    let arm = if n / 4 % 2 == 0 { (13, 11) } else { (11, 13) };
                    s.vorne(x, Vorne { y: fy, links: Some(arm.0), rechts: Some(arm.1), auge: if self.geschuettelt >= 3.0 { Auge::Schwindlig } else if n < 14 { Auge::Gross } else if blinzelt { Auge::Zu } else { Auge::Froh }, beine: [zapp(0), zapp(2), zapp(1), zapp(3)], ..VORNE })
                }
            }
            Akt::Fallen if klatsch.t < KLATSCH_ENDE => {
                let auge = if klatsch.t < 4 { Auge::Eng } else { Auge::Gross };
                let ((d, l), wand) = match klatsch.wo {
                    Kante::Links => (AN_WAND[klatsch.t], -1),
                    Kante::Rechts => (AN_WAND[klatsch.t], 1),
                    _ => (AM_BODEN[klatsch.t], 0),
                };
                let mitte = fy + 10;
                let k = match klatsch.wo {
                    // ab Stufe 5 löst er sich und ist langgezogen
                    Kante::Links | Kante::Rechts if klatsch.t >= 5 => s.matsch(if wand > 0 { breit_u - d - 2 } else { 2 }, mitte - l / 2 - 3, d, l, 0, auge),
                    Kante::Links => s.matsch(0, (mitte - l / 2).max(4), d, l, -1, auge),
                    Kante::Rechts => s.matsch(breit_u - d, (mitte - l / 2).max(4), d, l, 1, auge),
                    Kante::Boden => s.matsch(x - l / 2, 0, l, d, 0, auge),
                    Kante::Decke => s.matsch(x - l / 2, fy + 16 - d, l, d, 0, auge),
                };
                if klatsch.t < 3 {
                    // Aufprallstern
                    let (cx, cy) = match klatsch.wo {
                        Kante::Links => (d + 5, mitte),
                        Kante::Rechts => (breit_u - d - 5, mitte),
                        Kante::Boden => (x, 12),
                        Kante::Decke => (x, fy + 4),
                    };
                    let r = 9 + klatsch.t as i32 * 3;
                    for (i, j) in [(1, 1), (-1, 1), (1, -1), (-1, -1), (0, 1), (1, 0), (-1, 0), (0, -1)] {
                        for q in r - 4..r {
                            let schraeg = if i != 0 && j != 0 { 7 } else { 10 };
                            s.r(cx + i * q * schraeg / 10, cy + j * q * schraeg / 10, 1, 1, if q % 2 == 0 { TEXT } else { GELB });
                        }
                    }
                }
                k
            }
            Akt::Fallen if fvx.abs().max(fvy.abs() * 0.8) > 4.5 => {
                // Schnell: überschlägt sich und zieht Streifen hinter sich her
                purzelt = true;
                let (cx, cy) = (x, fy + 10);
                for i in 0..5 {
                    let (o, l) = (i * 3 - 7, [7, 12, 9, 14, 6][i as usize]);
                    let v = fvx.abs().max(fvy.abs()) / 10.0;
                    if fvx.abs() > fvy.abs() {
                        let l = (l as f32 * v) as i32;
                        s.arm(if fvx > 0.0 { cx - 9 - l } else { cx + 9 }, cy + o, l, 2, i % 2 == 0);
                    } else {
                        let l = (l as f32 * v) as i32;
                        s.arm(cx + o, if fvy > 0.0 { cy - 9 - l } else { cy + 9 }, 2, l, i % 2 == 0);
                    }
                }
                s.purzeln(cx, cy, if fvx >= 0.0 { n / 2 } else { -n / 2 }, silvester, if self.geschuettelt >= 3.0 { Auge::Schwindlig } else { Auge::Gross })
            }
            Akt::Fallen => {
                if fvy < -4.0 {
                    // Schlieren nach oben, die Reihen verschieden lang
                    for (i, l) in [5, 9, 3, 8, 6].into_iter().enumerate() {
                        s.arm(x - 7 + i as i32 * 3, fy + 15, 2, l * (-fvy as i32) / 6, i % 2 == 0);
                    }
                }
                s.vorne(x, Vorne { y: fy, links: Some(13), rechts: Some(13), auge: if fvy > 0.0 { Auge::Zu } else { Auge::Gross }, beine: [1, 0, 0, 1], ..VORNE })
            }
            Akt::Landen => {
                for i in 0..4 {
                    let g = 3 - n / 3;
                    if g > 0 {
                        s.r(x + 11 + i * 2 + n, i % 2 + n / 3, g, g, rgb(150, 128, 112));
                        s.r(x - 11 - i * 2 - n - g, i % 2 + n / 3, g, g, rgb(150, 128, 112));
                    }
                }
                let (duck, breit) = [(4, 2), (4, 2), (3, 1), (2, 1), (1, 0)].get(n as usize / 2).copied().unwrap_or((0, 0));
                s.vorne(x, Vorne { duck, breit, links: Some(if n < 5 { 3 } else { 8 }), rechts: Some(if n < 5 { 3 } else { 8 }), auge: if n < 6 { Auge::Zu } else { Auge::Auf }, ..VORNE })
            }
            Akt::Schwindlig => {
                let sx = x + [0, 1, 1, 1, 0, -1, -1, -1][(n / 2 % 8) as usize];
                let k = s.vorne(sx, Vorne { auge: Auge::Schwindlig, ..VORNE });
                for i in 0..3 {
                    let q = (n + i * 5) % 16;
                    let vorn = q < 8;
                    req::funke(&mut self.bild, sx * 2 - 16 + if vorn { q * 4 } else { (16 - q) * 4 }, ecke(k).1 - if vorn { 5 } else { 9 }, if vorn { 2 } else { 1 }, GELB);
                }
                k
            }
            Akt::Traurig => s.vorne(x, Vorne { auge: Auge::Traurig, duck: 2, links: Some(4), rechts: Some(4), schau: if n / 10 % 2 == 0 { -1 } else { 1 }, ..VORNE }),
            Akt::Winken => {
                let k = s.vorne(x, Vorne { auge: Auge::Froh, rechts: None, ..VORNE });
                match n / 2 % 4 {
                    0 => s.arm(x + 8, 14, 4, 5, false),
                    1 => s.arm_wisch(x + 7, 10, 9, 15.0, 80.0, false),
                    2 => s.arm(x + 8, 10, 5, 4, false),
                    _ => s.arm_wisch(x + 7, 10, 9, 20.0, 75.0, false),
                }
                k
            }
            Akt::Freude => {
                let q = n % 9;
                let y = [0, 4, 7, 8, 8, 7, 4, 0, 0][q as usize];
                let unten = q == 0 || q == 8;
                let arm = Some(if y > 2 { 13 } else { 8 });
                s.vorne(x, Vorne { y, duck: if unten { 3 } else { 0 }, breit: unten as i32, links: arm, rechts: arm, auge: Auge::Froh, beine: if y > 3 { [1, 0, 0, 1] } else { [0; 4] }, ..VORNE })
            }
            Akt::Gehen(z) => {
                let r = (z - x).signum();
                let f = n / 3;
                let bein = |o: i32| match (f + o) % 4 {
                    0 => (2, 0),
                    1 => (0, 0),
                    2 => (-2, 0),
                    _ => (0, 1),
                };
                if n % 3 == 0 {
                    self.x += r;
                }
                if self.x == z {
                    self.n = 9999;
                }
                s.dreh(x, if r == 0 { 1 } else { r }, Dreh { y: (f % 2 == 1) as i32, auge: auf, fuss: 0, nah: Some(4 + (f % 4 == 0) as i32), fern: Some(4 + (f % 4 == 2) as i32), schritt: [bein(0), bein(2), bein(1), bein(3)], ..DREH })
            }
            Akt::Sausen(z) => {
                let r = if z >= x { 1 } else { -1 };
                if n <= 4 {
                    s.dreh(x - r * n, r, Dreh { duck: 2 + (n > 2) as i32, nah: Some(1), fern: Some(0), tief: 6, fuss: 0, auge: Auge::Eng, ..DREH })
                } else if n <= 11 {
                    const WEG: [i32; 8] = [0, 8, 28, 54, 77, 91, 97, 100];
                    let i = (n - 4) as usize;
                    let (weg, tempo) = ((z - x) * WEG[i] / 100, (z - x).abs() * (WEG[i] - WEG[i - 1]) / 100);
                    wackeln = -r * (1 + tempo / 9).min(3);
                    if n == 11 {
                        self.x = z;
                    }
                    s.wisch(x + weg, (tempo * 3 / 2).min(44), r)
                } else {
                    let i = (n - 12) / 2;
                    wackeln = r * [3, 2, -1, 1, 0][i.min(4) as usize];
                    for j in 0..4 {
                        let g = 3 - (n - 12) / 3 - j % 2;
                        if g > 0 {
                            s.r(x + r * (12 + j * 4 + n - 12), j % 3 + (n - 12) / 2, g, g, rgb(150, 128, 112));
                        }
                    }
                    let p = [(5, 3, 8, -3, 2), (3, 2, 8, -2, 3), (-1, 0, 7, 1, 4), (0, 0, 5, 1, 4)][i.clamp(0, 3) as usize];
                    let arm = if self.stapel.is_empty() { 4 } else { p.2 };
                    s.dreh(x + r * p.0, r, Dreh { duck: p.1, nah: Some(arm), fern: Some(arm), fuss: p.3, tief: p.4, auge: if i < 2 { Auge::Gross } else { Auge::Auf }, ..DREH })
                }
            }
            Akt::Fangen(k) => {
                let k = k as i32;
                if n % 6 == 1 && n / 6 < k {
                    let disk = self.arbeit == Some(Arbeit::Sichern);
                    let m = self.post.pop_front().unwrap_or_else(Mini::ersatz);
                    self.fluege.push(Flug { m, disk, von: (94.0, 112.0), nach: (0.0, 0.0), bogen: 46.0, t: 0, dauer: 9, kopf: true });
                }
                let d = (0..k).map(|i| n - (i * 6 + 10)).filter(|d| *d >= 0).min().unwrap_or(9);
                let duck = [3, 3, 2, 1].get(d as usize).copied().unwrap_or(0);
                s.dreh(x, -1, Dreh { duck, nah: Some(8), fern: Some(8), auge: if d < 2 { Auge::Zu } else { Auge::Gross }, ..DREH })
            }
            Akt::Werfen => {
                let q = n % 8;
                let k = s.dreh(x - (q < 3) as i32, 1, Dreh { duck: (q < 3) as i32, nah: None, ..DREH });
                if q == 3 && let Some((m, disk)) = self.stapel.pop() {
                    let r = self.grund.w as i32 - SCHMAL as i32;
                    let platz = (self.gezeigt.len() + self.fluege.len()).min(11) as i32;
                    let nach = if disk { (352 + r / 2 + 17 * (self.u.backups.min(3) as i32), 46) } else { (478 + r + platz % 4 * 28, 70 + platz / 4 * 20) };
                    self.fluege.push(Flug { m, disk, von: ((x + 14) as f32 * 2.0, 150.0), nach: (nach.0 as f32, nach.1 as f32), bogen: 22.0, t: 0, dauer: 7, kopf: false });
                }
                let mut s = Stift { b: &mut self.bild, boden: LAUF };
                match q {
                    0..=2 => s.arm(x - 1, 13, 4, 5, false),
                    3 => s.arm_wisch(x + 6, 8, 10, 8.0, 88.0, false),
                    4 => s.arm_wisch(x + 6, 8, 10, -20.0, 52.0, false),
                    _ => s.arm(x + 6, 6, 7, 4, false),
                }
                k
            }
            Akt::Zwinkern => match n {
                0..=5 => s.vorne(x, Vorne { duck: 1, links: Some(9), rechts: Some(5), auge: Auge::Zwinker, ..VORNE }),
                6 | 7 => {
                    let k = s.vorne(x, Vorne { rechts: None, ..VORNE });
                    s.arm_wisch(x + 7, 11, 9, 20.0, 120.0, false);
                    lap = Some((x + 1, 22, 0));
                    k
                }
                8 | 9 => {
                    let k = s.vorne(x, Vorne { rechts: None, auge: Auge::Gross, ..VORNE });
                    s.arm(x + 8, 14, 5, 4, false);
                    for i in 0..9 {
                        s.r(x + 10 + i, 20 - i, 3, 1, TEXT);
                        s.r(x + 10 + i, 19 - i, 3, 1, LEISE);
                    }
                    k
                }
                _ => {
                    self.laptop = Some(x + 9);
                    lap = Some((x + 9, 0, (n - 10).clamp(0, 2)));
                    s.vorne(x, Vorne { duck: if n < 12 { 2 } else { 1 }, rechts: Some(3), ..VORNE })
                }
            },
            Akt::Tippen => {
                let (na, fe) = [(2, 1), (0, 3), (1, 0)][(n / 2 % 3) as usize];
                s.dreh(x, 1, Dreh { duck: 1, nah: Some(na), fern: Some(fe), auge: auf, ..DREH })
            }
            Akt::Wild => {
                let z = n / 2 % 2;
                lap = Some((x + 9, z, 2));
                if n % 7 == 3 {
                    self.teile.push(Teil { x: (x + 13) as f32, y: 3.0, vx: (n % 5 - 2) as f32 * 0.7, vy: 2.6 + (n % 3) as f32 * 0.5, c: TEXT, t: 0 });
                }
                let k = s.dreh(x + z, 1, Dreh { duck: 1 + z, nah: Some([4, 2, 0][(n % 3) as usize]), fern: Some([0, 2, 5][(n % 3) as usize]), auge: Auge::Eng, ..DREH });
                s.arm(x + 10, 2 + (n * 3 + 4) % 8, 3, 2, true);
                s.arm(x + 8, 2 + n * 5 % 7, 4, 2, false);
                k
            }
            Akt::Schlag => match n {
                0..=8 => {
                    let k = s.dreh(x - 1, 1, Dreh { y: (n > 2) as i32, nah: None, fern: None, auge: Auge::Eng, ..DREH });
                    let h = if n > 2 { 13 } else { 10 };
                    s.arm(x + 1, h + 1, 4, 8, true);
                    s.arm(x + 5, h, 4, 9, false);
                    k
                }
                9 | 10 => {
                    let k = s.dreh(x + 1, 1, Dreh { duck: 2, nah: None, fern: None, auge: Auge::Eng, ..DREH });
                    s.arm_wisch(x + 6, 5, 15, -15.0, 95.0, true);
                    s.arm_wisch(x + 6, 5, 13, -25.0, 85.0, false);
                    k
                }
                _ => {
                    if n == 11 {
                        self.haken = 3;
                        for i in 0..14 {
                            self.teile.push(Teil { x: (x + 18) as f32, y: 5.0, vx: (i % 7 - 3) as f32 * 0.7, vy: 2.4 + (i % 4) as f32 * 0.7, c: if i % 3 == 0 { GRUEN } else { TEXT }, t: 0 });
                        }
                    }
                    lap = Some((x + 9, [0, 0, 2, 1, 0][(n - 11).clamp(0, 4) as usize], 2));
                    let mut s = Stift { b: &mut self.bild, boden: LAUF };
                    s.dreh(x + 2, 1, Dreh { duck: 3, nah: Some(0), fern: Some(1), nah_lang: 4, fern_lang: 5, tief: 3, fuss: 2, auge: Auge::Eng, ..DREH })
                }
            },
        };
        // An Silvester trägt er Partyhut, solange der Kopf frei ist
        let frei = matches!(self.akt, Akt::Ruhe(_) | Akt::Schauen(_) | Akt::Gehen(_) | Akt::Winken | Akt::Freude | Akt::Kaffee | Akt::Knipsen | Akt::Katze | Akt::Schlange | Akt::Tippen | Akt::Tanzen | Akt::Getragen | Akt::Fallen | Akt::Landen | Akt::Schwindlig);
        if silvester && frei && !purzelt && self.stapel.is_empty() {
            let (kx, ky) = ecke(self.kopf);
            req::sache(&mut self.bild, kx + 10, ky - 8, &req::PARTYHUT, false);
        }
        if let Some(cx) = &mut self.katze {
            *cx += 4;
            req::katze(&mut self.bild, *cx, LAUF, self.t as i32);
            if *cx > self.bild.w as i32 {
                self.katze = None;
            }
        }
        if let Some((x, y, offen)) = lap {
            Stift { b: &mut self.bild, boden: LAUF }.laptop(x, y, 1, offen);
        }
        for i in 0..self.stapel.len() {
            let (k, m) = (i as i32, &self.stapel[i]);
            let versatz = wackeln * (k + 1) * 2 + if k % 2 == 0 { 2 } else { -2 };
            blatt(&mut self.bild, &m.0, m.1, self.kopf.0 * 2 + versatz, LAUF - self.kopf.1 * 2 - 9 - k * 17, 0);
        }
        if !self.sagt.is_empty() {
            let b = schrift::breite(&self.sagt, 1);
            let sx = (self.kopf.0 * 2 + 30).min(self.bild.w as i32 - b - 14);
            let sy = LAUF - self.kopf.1 * 2 - 26;
            self.bild.r(sx, sy, b + 10, 17, TEXT);
            self.bild.r(sx - 3, sy + 13, 6, 4, TEXT);
            let t = self.sagt.clone();
            self.bild.text(sx + 5, sy + 5, &t, GRUND);
        }
    }

    fn fliegen(&mut self) {
        for f in &mut self.fluege {
            f.t += 1;
            let u = f.t as f32 / f.dauer as f32;
            let nach = if f.kopf { ((self.kopf.0 * 2) as f32, (LAUF - self.kopf.1 * 2 - 9) as f32 - self.stapel.len() as f32 * 17.0) } else { f.nach };
            let (x, y) = (f.von.0 + (nach.0 - f.von.0) * u, f.von.1 + (nach.1 - f.von.1) * u - f.bogen * 4.0 * u * (1.0 - u));
            blatt(&mut self.bild, &f.m, f.disk, x as i32, y as i32, if f.kopf { 0 } else { (14.0 * (std::f32::consts::PI * u).sin()) as i32 });
        }
        let (da, unterwegs) = std::mem::take(&mut self.fluege).into_iter().partition(|f| f.t >= f.dauer);
        self.fluege = unterwegs;
        let da: Vec<Flug> = da;
        for f in da {
            if f.kopf {
                self.stapel.push((f.m, f.disk));
            } else if !f.disk {
                if self.gezeigt.len() == 12 {
                    self.gezeigt.clear();
                }
                self.gezeigt.push_back(f.m);
            }
        }
        let mut s = Stift { b: &mut self.bild, boden: LAUF };
        self.teile.retain_mut(|p| {
            p.t += 1;
            let t = p.t as f32;
            let y = p.y + p.vy * t * 0.8 - 0.13 * t * t;
            s.r((p.x + p.vx * t) as i32, y as i32, if p.t < 14 { 2 } else { 1 }, if p.t % 4 < 2 { 2 } else { 1 }, p.c);
            y > 0.0
        });
    }

    // ---------- Zimmer ----------

    /// Alles, was sich selten ändert
    fn grund_malen(&mut self) {
        let strom = self.schirm != Schirm::Aus;
        let fuer = (self.bild.w, (self.u.stunde * 6.0) as i32, self.u.backups, strom);
        if fuer == self.grund_fuer {
            return;
        }
        self.grund_fuer = fuer;
        let (c, r) = self.versatz();
        let w = self.bild.w as i32;
        let mut b = Bild::neu(self.bild.w);
        b.r(0, 0, w, BODEN, rgb(20, 27, 38));
        for y in (6..BODEN).step_by(16) {
            for x in (y / 16 % 2 * 14 - 14..w).step_by(28) {
                let h = (x as u32).wrapping_mul(2_654_435_761) ^ (y as u32).wrapping_mul(40_503_271);
                if (h ^ h >> 13).wrapping_mul(0x5bd1_e995) >> 24 < 40 {
                    b.r(x, y, 26, 14, rgb(23, 31, 43));
                }
            }
        }
        b.r(0, BODEN - 5, w, 5, rgb(33, 43, 57));
        b.r(0, BODEN, w, 40, rgb(58, 42, 34));
        for y in (BODEN..HOCH as i32).step_by(8) {
            b.r(0, y, w, 1, rgb(47, 34, 28));
            for x in (y * 7 % 60..w).step_by(90) {
                b.r(x, y, 1, 8, rgb(47, 34, 28));
            }
        }
        // Fenster
        let (fx, fy) = (214 + c, 17);
        b.r(fx - 4, fy - 4, 112, 84, HOLZ);
        let (oben, unten) = himmel(self.u.stunde);
        for y in 0..76 {
            b.r(fx, fy + y, 104, 1, oben.lerp_to_gamma(unten, (y / 6 * 6) as f32 / 76.0));
        }
        let nacht = nacht(self.u.stunde);
        if nacht {
            for i in 1..30u32 {
                let h = i.wrapping_mul(2_654_435_761) ^ i.wrapping_mul(i).wrapping_mul(0x5bd1_e995);
                b.r(fx + (h >> 8 & 0xffff) as i32 % 103, fy + (h >> 20) as i32 % 41, 1, 1, rgb(200, 210, 240));
            }
            b.r(fx + 84, fy + 7, 9, 9, rgb(250, 240, 200));
            b.r(fx + 81, fy + 6, 8, 7, oben);
        } else {
            let h = (self.u.stunde - 6.0) / 14.0;
            b.r(fx + 6 + (h.clamp(0.0, 1.0) * 80.0) as i32, fy + 10 + ((h - 0.5).abs() * 44.0) as i32, 10, 10, rgb(255, 220, 90));
            for (x, y, l) in [(12, 26, 22), (58, 18, 28), (74, 34, 18)] {
                b.r(fx + x, fy + y, l, 4, TEXT);
                b.r(fx + x + 4, fy + y - 3, l - 10, 3, TEXT);
            }
        }
        for (x, h) in [(0, 18), (14, 26), (26, 14), (38, 22), (50, 30), (62, 16), (76, 24), (90, 19)] {
            b.r(fx + x, fy + 76 - h, 13, h, if nacht { rgb(6, 9, 22) } else { rgb(70, 84, 110) });
            for q in (3..h - 3).step_by(5) {
                b.r(fx + x + 3 + q % 2 * 4, fy + 76 - h + q, 2, 2, if nacht { rgb(255, 205, 110) } else { rgb(130, 150, 180) });
            }
        }
        b.r(fx + 51, fy, 2, 76, HOLZ);
        b.r(fx, fy + 42, 104, 2, HOLZ);
        b.r(fx - 8, fy + 80, 120, 5, HELL);
        // Regal: eine Diskette für jedes Backup
        for y in [57, 95] {
            b.r(346 + c, y, 92, 4, HELL);
            b.r(346 + c, y + 4, 92, 1, TIEF);
        }
        for k in 0..self.u.backups.min(3) as i32 {
            diskette(&mut b, 352 + c + k * 17, 38);
        }
        for (k, (f, h)) in [(rgb(217, 119, 87), 24), (GRUEN, 28), (ROT, 22), (GELB, 26), (BLAU, 27), (rgb(180, 140, 220), 23)].into_iter().enumerate() {
            b.r(352 + c + k as i32 * 8, 95 - h, 7, h, f);
            b.r(353 + c + k as i32 * 8, 99 - h, 5, 1, TEXT);
        }
        b.r(416 + c, 79, 14, 16, rgb(176, 98, 62));
        for (x, y) in [(-6, 5), (-2, 0), (2, 3), (6, 7)] {
            b.r(422 + c + x, 65 + y, 3, 14 - y, rgb(48, 140, 80));
        }
        // Lampe, Tisch
        b.r(120, 0, 1, 18, LINIE);
        b.r(108, 18, 25, 8, GELB);
        b.r(24, 149, 170, 6, HELL);
        b.r(24, 155, 170, 2, TIEF);
        b.r(32, 157, 7, 34, HOLZ);
        b.r(178, 157, 7, 34, HOLZ);
        b.licht((108, 133), (46, 196), 26, BODEN, rgb(255, 214, 130), 0.09);
        // Kabel zum Rechner
        let kabel = rgb(16, 18, 24);
        if strom {
            b.r(168, 143, 34, 3, kabel);
            b.r(200, 143, 3, 55, kabel);
            b.r(200, 195, 254 + r, 3, kabel);
            b.r(452 + r, 163, 3, 35, kabel);
        }
        // Schreibtisch, Bildschirm, Rechner
        b.r(444 + r, 143, 184, 6, HELL);
        b.r(444 + r, 149, 184, 2, TIEF);
        b.r(452 + r, 151, 7, 40, HOLZ);
        b.r(612 + r, 151, 7, 40, HOLZ);
        b.r(458 + r, 45, 122, 82, LINIE);
        b.r(462 + r, 49, 114, 74, DUNKEL);
        b.r(513 + r, 127, 12, 12, LINIE);
        b.r(497 + r, 139, 44, 4, LINIE);
        b.r(462 + r, 49, 114, 9, TAFEL);
        b.text(465 + r, 50, "BILDER", GRUEN);
        b.r(588 + r, 91, 32, 52, rgb(38, 48, 60));
        b.r(592 + r, 96, 24, 3, DUNKEL);
        b.r(592 + r, 103, 24, 3, DUNKEL);
        b.r(470 + r, 139, 22, 4, rgb(200, 210, 222));
        b.licht((462 + r, 576 + r), (436 + r, 606 + r), 123, BODEN, rgb(120, 190, 255), 0.05);
        // Teppich
        b.r(236 + c, 185, 196, 14, rgb(92, 52, 78));
        b.r(242 + c, 188, 184, 8, rgb(120, 68, 98));
        // Kamera
        let blau = if strom { rgb(84, 150, 222) } else { rgb(66, 92, 122) };
        let (kx, ky) = (48, 77);
        b.r(kx + 14, ky - 7, 20, 7, ROT);
        b.r(kx + 4, ky, 112, 72, blau);
        b.r(kx, ky + 4, 120, 64, blau);
        b.r(kx + 4, ky + 66, 112, 6, blau.lerp_to_gamma(GRUND, 0.25));
        b.r(kx + 4, ky, 112, 3, blau.lerp_to_gamma(TEXT, 0.35));
        b.r(kx + 8, ky + 8, 76, 57, DUNKEL);
        for (x, y) in [(0, -9), (0, 9), (-9, 0), (9, 0)] {
            b.r(kx + 98 + x, ky + 26 + y, 8, 8, TEXT);
        }
        b.r(kx + 98, ky + 26, 8, 8, rgb(200, 210, 222));
        b.r(kx + 92, ky + 50, 20, 8, GELB);
        self.grund = b;
    }

    /// Alles, was sich bewegt, außer Claude
    fn beleben(&mut self) {
        let (c, r) = self.versatz();
        let t = self.t as i32;
        let b = &mut self.bild;
        // Feuerwerk hinter dem Fensterkreuz
        if self.u.silvester && nacht(self.u.stunde) {
            for (k, (x, y, f)) in [(28, 24, rgb(255, 120, 130)), (76, 19, GELB), (56, 34, rgb(90, 220, 255)), (18, 36, GRUEN), (90, 30, rgb(200, 150, 255))].into_iter().enumerate() {
                let q = (t + k as i32 * 31) % 75;
                if q < 12 {
                    b.r(214 + c + x, 17 + 60 - q * (60 - y) / 12, 1, 3, f);
                } else if q < 40 {
                    let (a, z) = ((q - 12).min(16), (q - 24).max(0));
                    for i in 0..12 {
                        let w = i as f32 * std::f32::consts::TAU / 12.0;
                        for d in (z.max(2)..a).step_by(3) {
                            let (px, py) = (x + (w.cos() * d as f32) as i32, y + (w.sin() * d as f32) as i32 + z / 3);
                            if (0..104).contains(&px) && (0..52).contains(&py) && !(51..53).contains(&px) && !(42..44).contains(&py) {
                                b.r(214 + c + px, 17 + py, 1, 1, f);
                            }
                        }
                    }
                }
            }
        }
        // Silicon schaut manchmal vorbei
        let besuch = t % 3000;
        if besuch > 2200 {
            let hoch = (besuch - 2200).min(3000 - besuch).min(32);
            silicon(b, 402 + c, 57, hoch, t % 90 < 4, t / 60 % 4 == 1);
        }
        // Kamera
        let liest = self.arbeit.is_some() || self.schirm == Schirm::Start(LAEDT);
        if self.schirm != Schirm::Aus {
            let an = !matches!(self.schirm, Schirm::Start(n) if n < WISCHT);
            b.r(159, 84, 3, 3, if !an || t / 12 % 2 == 0 { GRUEN } else { rgb(24, 110, 60) });
            // Daten im Kabel
            if liest {
                for x in ((212 + t * 2 % 22)..(450 + r)).step_by(22) {
                    b.r(x, 195, 6, 3, GRUEN);
                }
            }
            b.r(612 + r, 133, 4, 4, if liest && t / 3 % 2 == 0 { GELB } else { GRUEN });
        }
        if self.schirm == Schirm::An || matches!(self.schirm, Schirm::Start(n) if n >= WISCHT) {
            match &self.u.foto {
                Some(m) => b.mini(m, 60, 89, 68, 49),
                None => b.r(60, 89, 68, 49, TAFEL),
            }
            if matches!(self.akt, Akt::Fangen(_)) && self.n % 6 < 2 && self.n < 14 {
                b.r(60, 89, 68, 49, TEXT);
            }
            b.r(60, 129, 68, 9, DUNKEL);
            let unten = if self.u.neu > 0 { format!("{} NEU", self.u.neu) } else if self.u.version.is_empty() { "BEREIT".into() } else { self.u.version.clone() };
            b.text(63, 130, &unten, GRUEN);
        }
        match self.schirm {
            Schirm::Start(n) => Self::startbild(b, n, self.balken),
            Schirm::Zu(n) => {
                // Erst ein Strich, dann ein Punkt
                let (sx, sy, sw, sh) = SCHIRM;
                let (w, h) = if n < 5 { (sw, (sh - n * 12).max(2)) } else { ((sw - (n - 4) * 10).max(2), 2) };
                b.r(sx + (sw - w) / 2, sy + (sh - h) / 2, w, h, TEXT);
            }
            _ => {}
        }
        // Bildschirm
        if self.haken >= 2 && self.arbeit.is_none() && !matches!(self.akt, Akt::Wild | Akt::Traurig) && (self.haken == 3 || self.gezeigt.is_empty()) {
            for i in 0..4 {
                b.r(500 + r + i * 3, 86 + i * 3, 4, 6, GRUEN);
            }
            for i in 0..8 {
                b.r(509 + r + i * 3, 95 - i * 3, 4, 6, GRUEN);
            }
        } else if self.arbeit == Some(Arbeit::Tippen) || self.akt == Akt::Wild {
            let q = if self.akt == Akt::Wild { 1.0 } else { self.anteil.clamp(0.0, 1.0) };
            b.r(470 + r, 88, 98, 12, TAFEL);
            b.r(470 + r, 88, (98.0 * q) as i32, 12, GRUEN);
        } else {
            for (i, m) in self.gezeigt.iter().enumerate() {
                b.mini(m, 465 + r + i as i32 % 4 * 28, 61 + i as i32 / 4 * 20, 26, 18);
            }
        }
    }
}

fn u_zeit() -> u32 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(1, |d| d.subsec_nanos())
}

fn nacht(h: f32) -> bool {
    !(6.5..20.0).contains(&h)
}

fn himmel(h: f32) -> (Farbe, Farbe) {
    match h {
        h if nacht(h) => (rgb(10, 16, 40), rgb(22, 32, 70)),
        h if h < 8.5 => (rgb(90, 120, 180), rgb(255, 190, 140)),
        h if h > 17.0 => (rgb(70, 80, 150), rgb(255, 150, 100)),
        _ => (rgb(90, 165, 235), rgb(190, 225, 250)),
    }
}

fn diskette(b: &mut Bild, x: i32, y: i32) {
    b.r(x, y, 14, 19, BLAU);
    b.r(x + 3, y + 3, 8, 2, TEXT);
    b.r(x + 3, y + 11, 8, 5, rgb(20, 27, 38));
}

/// Foto mit Rand oder Diskette, Mitte bei x, y. `dehn` zieht es in Flugrichtung lang.
fn blatt(b: &mut Bild, m: &Mini, disk: bool, x: i32, y: i32, dehn: i32) {
    if disk {
        return diskette(b, x - 7, y - 10);
    }
    let (w, h) = (26 + dehn, 17 - dehn / 2);
    b.r(x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, TEXT);
    b.mini(m, x - w / 2, y - h / 2, w, h);
}

/// Der Gast aus DamageAI (wie px_silicon auf der Kamera), taucht hinter dem Brett auf
fn silicon(b: &mut Bild, x: i32, brett: i32, hoch: i32, blinzelt: bool, froh: bool) {
    const F: Farbe = rgb(239, 68, 68);
    let y = brett - hoch;
    let mut z = |x0: i32, j: i32, w: i32, h: i32| {
        for k in j..(j + h).min(hoch) {
            b.r(x + x0, y + k, w, 1, F);
        }
    };
    for j in 0..32 {
        let (a, e) = ((j - 18).max(0), if j < 13 { j + 19 } else { 32 });
        if !(7..25).contains(&j) {
            z(a, j, e - a, 1);
            continue;
        }
        let (c, d) = (if j > 15 { j - 8 } else { 7 }, if j < 16 { j + 9 } else { 25 });
        z(a, j, c - a, 1);
        z(d, j, e - d, 1);
    }
    if blinzelt {
        z(12, 15, 8, 2);
    } else if froh {
        for (k, h) in [3, 2, 1, 0, 0, 1, 2, 3].into_iter().enumerate() {
            z(12 + k as i32, 13 + h, 1, 3);
        }
    } else {
        z(13, 13, 6, 6);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn umgebung(verbunden: bool) -> Umgebung {
        Umgebung { verbunden, version: "0.9.8".into(), neu: 8, backups: 2, stunde: 21.0, silvester: true, foto: None }
    }

    /// Mit PIXELOS_BILDER=ordner legt der Test Bilder zum Ansehen ab.
    fn ablegen(w: &Welt, name: &str) {
        if let Some(o) = std::env::var_os("PIXELOS_BILDER") {
            let d: Vec<u8> = w.bild.px.iter().flat_map(|p| [p.r(), p.g(), p.b()]).collect();
            image::RgbImage::from_raw(w.bild.w as u32, HOCH as u32, d).unwrap().save(std::path::Path::new(&o).join(name)).unwrap();
        }
    }

    #[test]
    fn jede_arbeit_wird_fertig() {
        for (k, a) in [Arbeit::Holen, Arbeit::Tippen, Arbeit::Sichern].into_iter().enumerate() {
            for (gut, breit) in [(true, 640), (false, 640), (true, 1003)] {
                let mut w = Welt::neu(umgebung(true));
                for _ in 0..100 {
                    w.schritt(breit);
                }
                w.anfangen(a, vec![Mini::ersatz(); 5]);
                w.sagt = "3 VON 8 DA".into();
                let (mut n, mut freude, mut traurig) = (0, false, false);
                while n < 1200 {
                    w.schritt(breit);
                    if n == 150 {
                        w.fertig(gut);
                    }
                    freude |= w.akt == Akt::Freude;
                    traurig |= w.akt == Akt::Traurig;
                    assert!((w.links()..=w.rechts()).contains(&w.x), "{a:?} {n} {}", w.x);
                    if gut && breit == 640 && n % 3 == 0 && n < 400 {
                        ablegen(&w, &format!("{k}-{n:03}.png"));
                    }
                    n += 1;
                }
                assert_eq!((w.beschaeftigt(), freude, traurig, w.stapel.len(), w.fluege.len()), (false, gut, !gut, 0, 0), "{a:?}");
            }
        }
    }

    #[test]
    fn leerlauf() {
        let alle = [Akt::Schlaf, Akt::Aufwachen, Akt::Denken, Akt::Kaffee, Akt::Knipsen, Akt::Laptop, Akt::Katze, Akt::Flieger, Akt::Schlange, Akt::Taschen, Akt::Tanzen];
        for x in [160, 110, 196] {
            for (k, a) in alle.into_iter().enumerate() {
                let mut w = Welt::neu(umgebung(true));
                w.x = x;
                w.u.silvester = k % 2 == 0;
                w.los(a);
                let mut n = 0;
                while w.akt == a && n < 400 {
                    w.schritt(640);
                    if x == 160 && n % 4 == 0 {
                        ablegen(&w, &format!("l{k:02}-{n:03}.png"));
                    }
                    n += 1;
                }
                assert!(n > 30 && (n < 400 || a == Akt::Schlaf), "{a:?} {n}");
            }
        }
    }

    #[test]
    fn herumtragen() {
        for (k, arbeitet) in [(0, false), (1, true), (2, false)] {
            let mut w = Welt::neu(umgebung(true));
            for _ in 0..60 {
                w.schritt(640);
            }
            if arbeitet {
                w.anfangen(Arbeit::Holen, vec![Mini::ersatz(); 4]);
                for _ in 0..30 {
                    w.schritt(640);
                }
            }
            let (x, y) = (w.x as f32 * 2.0, LAUF as f32 - 20.0);
            assert_eq!(w.wo(x as i32, y as i32), Some(Ding::Claude));
            w.greifen(x, y);
            w.schritt(640);
            assert!(w.flug.y < 1.0, "kein Sprung beim Packen");
            for n in 0..60 {
                // hoch über die Lampe hinaus, dann schütteln oder werfen
                let z = if k == 2 { (300.0 + if n / 4 % 2 == 0 { 90.0 } else { -90.0 }, 60.0) } else { (x + n as f32 * 4.0, y - n as f32 * 5.0) };
                w.halten(z.0, z.1);
                w.schritt(640);
                if n % 5 == 0 {
                    ablegen(&w, &format!("t{k}-{n:03}.png"));
                }
            }
            assert!(w.getragen() && w.flug.y > 20.0);
            if k == 0 {
                w.ziel.0 += 60.0;
            }
            w.verbunden(false);
            w.loslassen();
            let (mut n, mut schwindlig, mut platt) = (0, false, 0);
            while n < 500 {
                w.schritt(640);
                schwindlig |= w.akt == Akt::Schwindlig;
                platt += (w.akt == Akt::Fallen && w.klatsch.t == 0) as u32;
                assert!(w.x >= 9 && w.x <= 311 && w.kopf.1 >= 5);
                if n < 60 {
                    ablegen(&w, &format!("t{k}-w{n:03}.png"));
                }
                if n == 200 {
                    w.fertig(true);
                }
                n += 1;
            }
            assert!(!w.in_der_luft() && w.stapel.len() <= 6);
            if k != 1 {
                assert!(schwindlig && platt > 0, "{k} {schwindlig} {platt}");
            }
            assert!(w.beben == 0.0);
            if !arbeitet {
                assert!((w.links()..=w.rechts()).contains(&w.x), "{}", w.x);
            } else {
                for _ in 0..600 {
                    w.schritt(640);
                }
                assert!(!w.beschaeftigt() && w.stapel.is_empty());
            }
        }
    }

    #[test]
    fn schlafen_und_wecken() {
        let mut w = Welt::neu(umgebung(true));
        let mut gesehen = Vec::new();
        for n in 0..20_000 {
            w.schritt(640);
            if n % 500 == 0 {
                w.wach();
            }
            if !gesehen.iter().any(|a| std::mem::discriminant(a) == std::mem::discriminant(&w.akt)) {
                gesehen.push(w.akt);
            }
            assert!(w.akt != Akt::Schlaf);
        }
        assert!(gesehen.len() >= 11, "{gesehen:?}");
        for _ in 0..MUEDE + 400 {
            w.schritt(640);
        }
        assert_eq!(w.akt, Akt::Schlaf);
        w.wach();
        assert_eq!(w.akt, Akt::Aufwachen);
        for _ in 0..200 {
            w.schritt(640);
        }
        for _ in 0..5 {
            w.stups();
            w.schritt(640);
        }
        assert_eq!(w.akt, Akt::Tanzen);
        assert!(w.katze.is_none() || w.katze.unwrap() < 640);
    }

    /// Anstecken, lesen, fertig, abziehen: Das Startbild wartet auf die Karte und bleibt nie hängen
    #[test]
    fn kamera_geht_an_und_aus() {
        let mut w = Welt::neu(umgebung(false));
        let laufen = |w: &mut Welt, n| (0..n).for_each(|_| w.schritt(SCHMAL));
        laufen(&mut w, 20);
        assert_eq!(w.schirm, Schirm::Aus);
        w.einschalten();
        laufen(&mut w, 60);
        assert_eq!((w.schirm, w.balken), (Schirm::Start(LAEDT), 0.0));
        w.geladen = 0.5;
        laufen(&mut w, 60);
        assert_eq!((w.schirm, w.balken), (Schirm::Start(LAEDT), 0.5));
        w.verbunden(true);
        laufen(&mut w, 120);
        assert_eq!(w.schirm, Schirm::An);
        w.verbunden(true); // jeder neue Stand meldet das noch einmal
        assert_eq!(w.schirm, Schirm::An);
        w.verbunden(false);
        laufen(&mut w, 20);
        assert_eq!(w.schirm, Schirm::Aus);
        w.verbunden(false);
        assert_eq!(w.schirm, Schirm::Aus);
        // Beim Lesen abgezogen, gleich wieder angesteckt, und sofort Arbeit
        w.einschalten();
        laufen(&mut w, 10);
        w.verbunden(false);
        laufen(&mut w, 3);
        assert!(matches!(w.schirm, Schirm::Zu(_)));
        w.verbunden(true);
        w.anfangen(Arbeit::Holen, Vec::new());
        laufen(&mut w, 60);
        assert_eq!(w.schirm, Schirm::An);
    }

    /// Nachgeholte Schritte rechnen dasselbe wie gemalte
    #[test]
    fn ungemalt_ist_gleich() {
        let (mut a, mut b) = (Welt::neu(umgebung(true)), Welt::neu(umgebung(true)));
        (a.zufall, b.zufall) = (77, 77);
        for n in 0..3000 {
            if n % 400 == 50 {
                for w in [&mut a, &mut b] {
                    w.anfangen(Arbeit::Holen, vec![Mini::ersatz(); 4]);
                    w.fertig(true);
                }
            }
            (0..4).for_each(|_| a.schritte(SCHMAL, 1));
            b.schritte(SCHMAL, 4);
            assert!((a.akt, a.n, a.x, a.zufall, a.teile.len()) == (b.akt, b.n, b.x, b.zufall, b.teile.len()) && a.bild.px == b.bild.px, "{n}");
        }
    }

    #[test]
    fn karte_rein_und_raus() {
        let mut w = Welt::neu(umgebung(false));
        for n in 0..6000 {
            w.schritt(640 + n / 40);
            if n % 700 == 300 {
                w.verbunden(true);
            }
            if n % 700 == 650 {
                w.verbunden(false);
            }
            if n % 90 == 0 {
                w.stups();
                w.u.stunde = (n / 90 % 24) as f32;
            }
            if n % 211 == 0 {
                w.anfangen(Arbeit::Holen, Vec::new());
                w.fertig(n % 2 == 0);
            }
            if n % 97 == 0 {
                ablegen(&w, &format!("r-{n:04}.png"));
            }
        }
        assert!(w.wo(60, 100) == Some(Ding::Kamera) && w.wo(2, 2).is_none());
    }
}
