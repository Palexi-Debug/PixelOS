//! Sachen, die Claude in die Hand nimmt oder aufsetzt. Dieselben Zeichnungen wie auf der Kamera (genesis/src/figure.h).
use crate::schrift;
use crate::welt::*;

fn tinte(c: u8) -> Farbe {
    match c {
        b'w' => TEXT,
        b'g' => LEISE,
        b'd' => rgb(90, 96, 108),
        b'a' => GELB,
        b'r' => ROT,
        b'b' => BLAU,
        b'n' => rgb(60, 110, 200),
        b'f' => rgb(136, 136, 156),
        b'F' => rgb(96, 96, 116),
        b'y' => rgb(190, 240, 110),
        b'm' => ROSA,
        b'c' => rgb(217, 119, 87),
        b'e' => rgb(70, 170, 80),
        _ => rgb(0, 0, 0),
    }
}
pub const ROSA: Farbe = rgb(240, 130, 180);

pub const KATZE_GEHT: [&str; 11] = [
    "................f.....f.",
    "ff..............ff...ff.",
    "ff..............fffffff.",
    ".ff............fffffffff",
    ".ff............ffyfffyff",
    "..ff...........ffyfffyff",
    "..fffffffffffffffffmffff",
    "...ffFffFffFfffffffffff.",
    "...ffFffFffFffffffffff..",
    "...fffffffffffffffff....",
    "...fffffffffffffffff....",
];
pub const KATZE_SITZT: [&str; 16] = [
    "..f.......f.....",
    "..ff.....ff.....",
    "..fffffffff.....",
    ".fffffffffff....",
    ".ffyfffffyff....",
    ".ffyfffffyff....",
    ".fffffmfffff....",
    "..fffffffff.....",
    "...fffffff......",
    "..fffffffff..ff.",
    "..fFfffffFf...ff",
    "..fFfffffFf...ff",
    "..fffffffff..fff",
    "..ffffffffffFff.",
    "..ffffffffffff..",
    "..ff.fff.ff.....",
];
pub const KATZE_SCHLAEFT: [&str; 9] = [
    ".f...f..............",
    ".ff.ff....fffff.....",
    ".fffff..fffFffFff...",
    "fffffffffffFffFffff.",
    "fFFfFFffffffffFfffff",
    "fffmffffffffffffffff",
    "ffffffffffffffffffff",
    ".ffffffFFFFFFFFffff.",
    "..ffffffffffffffff..",
];
pub const FLIEGER: [&str; 7] = [
    ".............www",
    "..........wwwwww",
    ".......wwwwwwgw.",
    "....wwwwwwwggw..",
    ".wwwwwwwwggww...",
    "....gggwwwww....",
    ".......gww......",
];
pub const POLAROID: [&str; 15] = [
    "wwwwwwwwwwwwwwww",
    "wbbbbbbbbbbbbbbw",
    "wbbbbbbbbbbaaabw",
    "wbbbbbbbbbbaaabw",
    "wbbbbbbbbbbbbbbw",
    "wbbbccccccccbbbw",
    "wbbbckcccckcbbbw",
    "wbbccccccccccbbw",
    "wbbbccccccccbbbw",
    "weeeceeeeeeceeew",
    "weeeeeeeeeeeeeew",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
    "wwwwwwwwwwwwwwww",
];
pub const MUETZE: [&str; 13] = [
    ".........bbbb.........",
    ".......bbbbbbbb.......",
    "......bbbbbbbbbbb.....",
    ".....bbbbbbbbbbbbb....",
    ".....nnnnnnnnbbbbbb...",
    "....bbbbbbbbb..bbbb...",
    "....bbbbbbbbbb..bbb...",
    "...nnnnnnnnnnn..wwww..",
    "...bbbbbbbbbbb.wwwwww.",
    "..bbbbbbbbbbbbbwwwwww.",
    ".wwwwwwwwwwwwwwwwwww..",
    "wwwwwwwwwwwwwwwww.....",
    ".wwwwwwwwwwwwwww......",
];
pub const PARTYHUT: [&str; 9] = [
    "....ww....",
    "....aa....",
    "...mmmm...",
    "...bbmm...",
    "..mmbbmm..",
    "..mmmmbb..",
    ".bbmmmmmm.",
    ".mmbbmmmm.",
    "aaaaaaaaaa",
];
pub const KAMERA: [&str; 11] = [
    "....gggggg......",
    "...gggggggg.....",
    "dddddddddddddddd",
    "dggggwwwwggggrrd",
    "dgggwkkkkwgggrrd",
    "dggwkkbbkkwggggd",
    "dggwkbwbkkwggggd",
    "dggwkkbbkkwggggd",
    "dgggwkkkkwgggggd",
    "dggggwwwwggggggd",
    "dddddddddddddddd",
];

/// Bild aus Buchstaben, Punkt = frei
pub fn sache(b: &mut Bild, x: i32, y: i32, bild: &[&str], gespiegelt: bool) {
    for (j, zeile) in bild.iter().enumerate() {
        for (i, c) in zeile.bytes().enumerate().filter(|c| c.1 != b'.') {
            let i = if gespiegelt { zeile.len() - 1 - i } else { i };
            b.r(x + i as i32, y + j as i32, 1, 1, tinte(c));
        }
    }
}

pub fn katze(b: &mut Bild, x: i32, boden: i32, t: i32) {
    sache(b, x, boden - 14, &KATZE_GEHT, false);
    for (i, o) in [4, 8, 14, 18].into_iter().enumerate() {
        b.r(x + o, boden - 3, 2, if (t / 3 ^ i as i32) & 1 == 1 { 2 } else { 3 }, tinte(b'f'));
    }
}

pub fn tasse(b: &mut Bild, x: i32, y: i32) {
    for (i, j, w, h) in [(3, 0, 11, 11), (0, 3, 2, 6), (2, 3, 1, 2), (2, 7, 1, 2)] {
        b.r(x + i, y + j, w, h, TEXT);
    }
    b.r(x + 5, y, 7, 3, rgb(110, 66, 36));
}
pub fn dampf(b: &mut Bild, x: i32, y: i32, t: i32) {
    for k in 0..2 {
        for j in 0..3 {
            b.r(x + k * 4 + (t / 5 + j + k & 1), y - j * 2, 1, 2, LEISE);
        }
    }
}
pub fn herz(b: &mut Bild, x: i32, y: i32) {
    for (i, j, w, h) in [(1, 0, 2, 1), (5, 0, 2, 1), (0, 1, 8, 2), (1, 3, 6, 1), (2, 4, 4, 1), (3, 5, 2, 1)] {
        b.r(x + i, y + j, w, h, ROT);
    }
}

/// Sein Funke, Größe 0 bis 4
pub fn funke(b: &mut Bild, x: i32, y: i32, g: usize, c: Farbe) {
    let (kreuz, schraeg) = ([0, 2, 3, 4, 5][g], [0, 0, 2, 3, 3][g]);
    b.r(x - 1, y - 1, 3, 3, c);
    b.r(x - kreuz, y, 2 * kreuz + 1, 1, c);
    b.r(x, y - kreuz, 1, 2 * kreuz + 1, c);
    for k in 1..=schraeg {
        for (i, j) in [(-k, -k), (k, -k), (-k, k), (k, k)] {
            b.r(x + i, y + j, 1, 1, c);
        }
    }
}

/// Sprechblase über mitte; mit denkt: davor arbeitet der Funke
pub fn blase(b: &mut Bild, mitte: i32, y: i32, t: &str, denkt: Option<i32>) {
    let vor = if denkt.is_some() { 14 } else { 0 };
    let w = schrift::breite(t, 1) + 8 + vor;
    let x = (mitte - w / 2).clamp(3, b.w as i32 - 3 - w);
    b.r(x + 1, y, w - 2, 13, TEXT);
    b.r(x, y + 1, w, 11, TEXT);
    for k in 0..3 {
        b.r(mitte - 2 + k, y + 13 + k, 5 - 2 * k, 1, TEXT);
    }
    if let Some(n) = denkt {
        funke(b, x + 9, y + 6, [0, 1, 2, 3, 4, 3, 2, 1][(n / 3 & 7) as usize], rgb(217, 119, 87));
    }
    b.text(x + 4 + vor, y + 3, t, GRUND);
}

/// Taucht am Anfang aus dem Boden auf und verschwindet am Ende
pub fn tief(t: i32, lang: i32, hoch: i32) -> i32 {
    ((8 - t) * hoch / 8).max((t - lang + 8) * hoch / 8).clamp(0, hoch)
}

pub fn discokugel(b: &mut Bild, x: i32, oben: i32, t: i32) {
    b.r(x, 0, 1, oben, LEISE);
    for (r, h) in [2, 4, 5, 6, 6, 6, 6, 6, 6, 6, 5, 4, 2].into_iter().enumerate() {
        for i in -h..=h {
            let r = r as i32;
            let c = if r % 3 == 2 || (i + 12) % 3 == 2 { rgb(90, 96, 108) } else if ((i + 12) / 3 + r / 3 + t / 3) % 4 != 0 { LEISE } else { TEXT };
            b.r(x + i, oben + r, 1, 1, c);
        }
    }
}
pub fn noten(b: &mut Bild, x: i32, y: i32) {
    for (i, j, w, h) in [(0, 0, 4, 3), (3, -8, 1, 9), (7, -1, 4, 3), (10, -9, 1, 9), (3, -9, 8, 2)] {
        b.r(x + i, y + j, w, h, TEXT);
    }
}
