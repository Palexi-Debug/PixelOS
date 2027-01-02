//! Das Fenster: Start (Claudes Zimmer), Fotos, Update und Backups.
use crate::anleitung::{Anleitung, Lage, Tun};
use crate::auftrag;
use crate::arbeit::{Auftrag, Film, Helfer, Lader, Meldung, Stand};
use crate::flashseite::{Flashseite, Wunsch};
use crate::karte::{self, Aufnahme, Karte, Ordner, Vergleich};
use crate::neues::Ausgabe;
use crate::optionen::{Optionen, eigener};
use crate::pruefen::{self, Apx, Art};
use crate::teile::*;
use crate::welt::*;
use chrono::{Datelike, Local, NaiveDate, Timelike};
use eframe::egui::{self, Align2, Color32, ColorImage, CursorIcon, Key, Painter, Rect, Sense, TextureHandle, TextureOptions, Ui, Vec2, pos2, vec2};
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant, SystemTime};

const TAKT: Duration = Duration::from_millis(40);
const KOPF: f32 = 55.0;
const VOLL: Rect = Rect { min: pos2(0.0, 0.0), max: pos2(1.0, 1.0) };
const SEITEN: [&str; 5] = ["Start", "Fotos", "Update", "Backups", "Optionen"];
/// Kein eigener Reiter: geht von den Backups aus
const FLASHEN: usize = 5;
const FILTER: [&str; 4] = ["Alle", "Neu", "Fotos", "Videos"];

struct Vorschau {
    tex: Option<TextureHandle>,
    mini: Option<Mini>,
    gebraucht: u64,
}

struct Gross {
    ort: PathBuf,
    tex: Option<TextureHandle>,
    mass: (u32, u32),
    film: Option<Film>,
    start: Instant,
    bild: usize,
    laeuft: bool,
}

/// Eine gewählte Update-Datei
enum Datei {
    Keine,
    Schlecht(String, String),
    Gut(Apx, Vec<u8>),
    Liegt(Apx, Option<String>),
}

/// Aus welchem Stand GitHub dieses Programm gebaut hat. So sieht man bei Fragen gleich, welches wirklich läuft.
pub fn bau() -> String {
    option_env!("GITHUB_SHA").and_then(|s| s.get(..7)).map_or("selbst gebaut".into(), |s| format!("Bau {s}"))
}

pub struct App {
    helfer: Helfer,
    lader: Lader,
    ordner: Ordner,
    stand: Stand,
    geladen: bool,
    seite: usize,
    welt: Welt,
    /// Das Zimmer, wie es die Grafik zuletzt bekommen hat
    gemalt: Vec<Color32>,
    szene: TextureHandle,
    takt: Instant,
    bilder: HashMap<PathBuf, Vorschau>,
    zaehler: u64,
    gross: Option<Gross>,
    filter: usize,
    tag: Option<NaiveDate>,
    wahl: HashSet<PathBuf>,
    kachel: f32,
    datei: Datei,
    laeuft: Option<Arbeit>,
    /// Die Kamera macht gerade ein Backup von sich
    kamera_sichert: bool,
    /// Die Kamera spielt gerade selbst ein Update ein
    kamera_installiert: bool,
    schritt: (usize, usize),
    meldung: Option<(String, bool, Instant)>,
    dialog: Option<(Wofuer, std::sync::mpsc::Receiver<Option<PathBuf>>)>,
    opt: Optionen,
    /// Karte, von der schon von selbst geholt wurde
    geholt_von: Option<PathBuf>,
    /// Name der Karte, die gerade geöffnet und gelesen wird
    kommt: Option<String>,
    /// So viel von Karte oder Backups ist gelesen
    gelesen: Option<f32>,
    anleitung: Option<Anleitung>,
    /// Die Lizenzen sind aufgeklappt
    lizenzen: bool,
    flash: Flashseite,
    /// PixelOS neben der App
    update: [Option<(Apx, Vec<u8>)>; 3],
    /// Davon der offizielle Bau von GitHub
    amtlich: [bool; 3],
    /// Der Nutzer wartet auf die Antwort von GitHub
    fragt: bool,
    neues: Vec<Ausgabe>,
    /// Was gerade aktualisiert werden soll
    art: Art,
    /// Wackelkontakt bemerkt
    wackelt: Option<Instant>,
    #[cfg(debug_assertions)]
    claude_ort: egui::Pos2,
    #[cfg(debug_assertions)]
    maus: Vec<(f32, f32, Option<bool>)>,
}

#[derive(Clone, Copy, PartialEq)]
enum Wofuer {
    Update,
    Bilder,
    Backups,
    Paket,
}

pub fn symbol() -> egui::IconData {
    // Das Logo von PixelOS auf einer dunklen Kachel mit abgeschnittenen Ecken
    const K: usize = 20;
    let farbe = |x: usize, y: usize| {
        let rand = x.min(K - 1 - x) + y.min(K - 1 - y);
        let logo = (2..18).contains(&x) && (4..15).contains(&y) && LOGO[y - 4] & (0x8000 >> (x - 2)) != 0;
        if rand < 2 { Color32::TRANSPARENT } else if logo { GRUEN } else { TAFEL }
    };
    let rgba = (0..240 * 240).flat_map(|i| farbe(i % 240 / 12, i / 240 / 12).to_array()).collect();
    egui::IconData { rgba, width: 240, height: 240 }
}

fn tag(z: SystemTime) -> Option<NaiveDate> {
    // Karten ohne gestellte Uhr liefern Fantasiedaten
    Some(chrono::DateTime::<Local>::from(z).date_naive()).filter(|d| d.year() >= 2015)
}
fn tag_name(d: Option<NaiveDate>) -> String {
    const MONATE: [&str; 12] = ["Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"];
    let Some(d) = d else { return "Ohne Datum".into() };
    let heute = Local::now().date_naive();
    match (heute - d).num_days() {
        0 => "Heute".into(),
        1 => "Gestern".into(),
        _ => format!("{}. {}{}", d.day(), MONATE[d.month0() as usize], if d.year() == heute.year() { String::new() } else { format!(" {}", d.year()) }),
    }
}
fn wann(z: SystemTime) -> String {
    match tag(z) {
        None => "unbekannt".into(),
        t => format!("{}, {}", tag_name(t), chrono::DateTime::<Local>::from(z).format("%H:%M")),
    }
}
fn kurz(p: &Path) -> String {
    let t = p.display().to_string();
    match std::env::home_dir().and_then(|h| Some(p.strip_prefix(h).ok()?.display().to_string())) {
        Some(r) if !cfg!(windows) => format!("~/{r}"),
        _ => t,
    }
}
fn farbbild(b: &image::RgbImage) -> ColorImage {
    ColorImage::from_rgb([b.width() as usize, b.height() as usize], b.as_raw())
}

impl App {
    pub fn neu(cc: &eframe::CreationContext) -> App {
        let ctx = &cc.egui_ctx;
        einrichten(ctx);
        let opt = Optionen::laden();
        let ordner = opt.ordner();
        let u = Umgebung { verbunden: false, version: String::new(), neu: 0, backups: 0, stunde: 12.0, silvester: false, foto: None };
        let mut app = App {
            helfer: Helfer::neu(ctx.clone(), ordner.clone()),
            lader: Lader::neu(ctx),
            ordner,
            stand: Stand::default(),
            geladen: false,
            seite: 0,
            welt: Welt::neu(u),
            gemalt: Vec::new(),
            szene: ctx.load_texture("szene", ColorImage::filled([1, 1], GRUND), TextureOptions::NEAREST),
            takt: Instant::now(),
            bilder: HashMap::new(),
            zaehler: 0,
            gross: None,
            filter: 0,
            tag: None,
            wahl: HashSet::new(),
            kachel: opt.kachel,
            datei: Datei::Keine,
            laeuft: None,
            kamera_sichert: false,
            kamera_installiert: false,
            schritt: (0, 0),
            meldung: None,
            dialog: None,
            opt,
            geholt_von: None,
            kommt: None,
            gelesen: None,
            anleitung: None,
            lizenzen: false,
            flash: Flashseite::neu(),
            update: [None, None, None],
            amtlich: [false; 3],
            fragt: false,
            neues: crate::neues::laden(&[]),
            art: Art::PixelOs,
            wackelt: None,
            #[cfg(debug_assertions)]
            claude_ort: pos2(0.0, 0.0),
            #[cfg(debug_assertions)]
            maus: Vec::new(),
        };
        app.welt.lebhaft = app.opt.lebhaft;
        app.uhr();
        // Bei Versuchen ohne Kamera nur auf Knopfdruck
        if app.opt.online && std::env::var_os("PIXELOS_DEMO").is_none() {
            app.helfer.online(false);
        }
        app
    }

    fn uhr(&mut self) {
        let j = Local::now();
        self.welt.u.stunde = j.hour() as f32 + j.minute() as f32 / 60.0;
        self.welt.u.silvester = (j.month(), j.day()) == (12, 31) || (j.month(), j.day()) == (1, 1) && j.hour() < 6;
    }

    fn sag(&mut self, t: impl Into<String>, gut: bool) {
        self.meldung = Some((t.into(), gut, Instant::now()));
    }

    // ---------- Neues aus dem Hintergrund ----------

    fn zuhoeren(&mut self, ctx: &egui::Context) {
        while let Ok(m) = self.helfer.meldung.try_recv() {
            match m {
                Meldung::Gefunden(name) => {
                    (self.kommt, self.gelesen) = (Some(name), None);
                    self.welt.einschalten();
                }
                Meldung::Gelesen(q) => {
                    self.gelesen = Some(q);
                    if self.kommt.is_some() {
                        self.welt.geladen = q;
                    }
                }
                Meldung::Wackelt => {
                    self.wackelt = Some(Instant::now());
                    self.sag("Die Kamera war kurz weg. Wackelt das Kabel? Leg es ruhig hin oder nimm ein anderes.", false);
                }
                Meldung::Neues(l) => self.neues = l,
                Meldung::Liegt(a, d, amtlich) => {
                    let art = a.art as usize;
                    self.amtlich[art] = amtlich;
                    self.update[art] = Some((a, d));
                    self.vorschlagen();
                }
                Meldung::Online(Ok((_, false)), false) | Meldung::Online(Err(_), false) => {}
                Meldung::Online(Ok((v, _)), false) => {
                    let text = format!("PixelOS {} von GitHub geholt. Auf der Seite Update siehst du, ob etwas neu ist.", v.trim_start_matches('v'));
                    self.sag(text, true);
                }
                m @ (Meldung::Gesucht | Meldung::Online(_, true)) => {
                    self.fragt = false;
                    let online = match m {
                        Meldung::Online(e, _) => e.map(|_| ()),
                        _ => Ok(()),
                    };
                    if !matches!(self.datei, Datei::Gut(..)) {
                        self.datei = Datei::Keine;
                    }
                    let neu: Vec<Art> = Art::ALLE.into_iter().filter(|a| self.bereit(*a).is_some()).collect();
                    if let (false, Some(a)) = (neu.contains(&self.art), neu.first()) {
                        (self.art, self.datei) = (*a, Datei::Keine);
                    }
                    // Auch eine schon vorgeschlagene Datei kann inzwischen überholt sein
                    if let (Datei::Gut(a, _), Some((b, _))) = (&self.datei, self.bereit(self.art)) {
                        if a.art == b.art && pruefen::zahlen(&b.version) > pruefen::zahlen(&a.version) {
                            self.datei = Datei::Keine;
                        }
                    }
                    self.vorschlagen();
                    let namen: Vec<String> = neu.iter().filter_map(|a| self.bereit(*a)).map(|u| format!("{} {}", u.0.art.name(), u.0.version)).collect();
                    if let Err(e) = online {
                        self.sag(e, false);
                    } else if self.stand.karte.is_none() {
                        self.sag("Steck zuerst die Karte ein, dann sieht die App, was neu ist.", false);
                    } else if namen.is_empty() {
                        self.sag("Alles aktuell.", true);
                    } else {
                        self.sag(format!("Gefunden: {}", namen.join(", ")), true);
                    }
                }
                Meldung::Stand(s) => {
                    (self.kommt, self.gelesen) = (None, None);
                    self.neuer_stand(*s);
                }
                Meldung::Backups(ort, l, fehlen) => {
                    if let Some(k) = self.stand.karte.as_mut().filter(|k| k.ort == ort) {
                        (k.backups, k.fehlen) = (l, fehlen);
                    }
                    if fehlen == 0 {
                        self.gelesen = None;
                    }
                }
                Meldung::Schritt(i, n) => {
                    self.schritt = (i, n);
                    self.welt.sagt = format!("{i} VON {n} DA");
                    self.welt.anteil = i as f32 / n.max(1) as f32;
                }
                Meldung::Geholt(gut, fehler) => {
                    self.laeuft = None;
                    self.wahl.clear();
                    self.welt.fertig(fehler.is_none());
                    match fehler {
                        None => self.sag(format!("{} geholt.", viele(gut, "Aufnahme", "Aufnahmen")), true),
                        Some(e) => self.sag(format!("{} geholt, dann ging es nicht weiter. {e}", viele(gut, "Aufnahme", "Aufnahmen")), false),
                    }
                }
                Meldung::Geprueft(_, Ok((a, d))) => {
                    self.art = a.art;
                    self.datei = Datei::Gut(a, d);
                }
                Meldung::Geprueft(n, Err(e)) => self.datei = Datei::Schlecht(n, e),
                Meldung::Installiert(erg) => {
                    self.laeuft = None;
                    self.welt.fertig(erg.is_ok());
                    match erg {
                        Ok((a, reserve)) => {
                            self.sag(format!("{} {} liegt auf der Karte.", a.art.name(), a.version), true);
                            if self.opt.anleitung {
                                self.anleitung = Some(Anleitung::neu(ctx, a.art, 1)); // der erste Schritt ist schon getan
                            }
                            self.datei = Datei::Liegt(a, reserve);
                        }
                        Err(e) => self.sag(e, false),
                    }
                }
                Meldung::Gesichert(erg) => {
                    (self.laeuft, self.gelesen) = (None, None);
                    self.welt.fertig(erg.is_ok());
                    match erg {
                        Ok(n) => self.sag(format!("{} am PC gesichert.", viele(n, "Backup ist", "Backups sind")), true),
                        Err(e) => self.sag(e, false),
                    }
                }
                Meldung::BackupDa => self.kamera_sichert = false,
                Meldung::Backup(erg) => {
                    (self.laeuft, self.gelesen, self.kamera_sichert) = (None, None, false);
                    self.welt.fertig(erg.is_ok());
                    match erg {
                        Ok(n) => self.sag(format!("Backup fertig: {n}"), true),
                        Err(e) => self.sag(e, false),
                    }
                }
                Meldung::Rettung(erg) => {
                    match &erg {
                        Ok(()) => self.sag("Deine Kamera ist im Rettungsmenü.", true),
                        Err(e) => self.sag(e.clone(), false),
                    }
                    if let Some(a) = &mut self.anleitung {
                        a.im_rettungsmenue(erg);
                    }
                }
                Meldung::Aktualisiert(art, erg) => {
                    (self.laeuft, self.kamera_installiert) = (None, false);
                    self.welt.fertig(erg.is_ok());
                    match &erg {
                        Ok(v) if art == Art::PixelOs => self.sag(format!("Fertig! Auf deiner Kamera läuft jetzt PixelOS {v}."), true),
                        Ok(_) => self.sag("Fertig! Das neue Rettungsmenü ist drauf.", true),
                        Err(p) => self.sag(p.text.clone(), false),
                    }
                    if erg.is_ok() {
                        self.datei = Datei::Keine;
                    }
                    if let Some(a) = &mut self.anleitung {
                        a.aktualisiert(erg);
                    }
                }
                Meldung::Ausgeworfen(Ok(())) => {
                    let rettung = self.stand.karte.as_ref().is_some_and(|k| k.rettung);
                    self.sag(if rettung { "Die Kamera hat ihre Karte zurück." } else { "Du kannst die Karte jetzt herausziehen." }, true);
                    if let Some(a) = self.anleitung.as_mut().filter(|_| rettung) {
                        a.im_rettungsmenue(Ok(()));
                    }
                }
                Meldung::Ausgeworfen(Err(e)) => self.sag(e, false),
                Meldung::Fehler(e) => {
                    (self.kommt, self.gelesen) = (None, None);
                    self.welt.verbunden(self.stand.karte.is_some());
                    self.sag(e, false);
                }
            }
        }
        while let Ok(g) = self.lader.fertig.try_recv() {
            let opt = TextureOptions::LINEAR;
            if g.gross {
                if let Some(x) = self.gross.as_mut().filter(|x| x.ort == g.ort) {
                    x.tex = g.bild.map(|(b, _)| ctx.load_texture("gross", farbbild(&b), opt));
                    (x.mass, x.film) = (g.mass, g.film);
                }
                continue;
            }
            let (tex, mini) = g.bild.map_or((None, None), |(b, m)| (Some(ctx.load_texture("vorschau", farbbild(&b), opt)), Some(m)));
            if let Some(v) = self.bilder.get_mut(&g.ort) {
                (v.tex, v.mini) = (tex, mini);
            }
            if !self.welt.beschaeftigt() {
                self.szene_bilder();
            }
        }
        if let Some((wofuer, d)) = &self.dialog {
            let wofuer = *wofuer;
            match d.try_recv() {
                Ok(p) => {
                    self.dialog = None;
                    match p {
                        Some(p) if wofuer == Wofuer::Update => self.helfer.tu(Auftrag::Pruefen(p)),
                        Some(p) if wofuer == Wofuer::Paket => self.flash.paket_laden(&p),
                        Some(p) => self.ordner_setzen(wofuer, Some(p)),
                        None => {}
                    }
                }
                Err(std::sync::mpsc::TryRecvError::Disconnected) => self.dialog = None,
                _ => {}
            }
        }
        let gezogen = ctx.input(|i| i.raw.dropped_files.first().map(|f| f.path().to_path_buf()));
        if let Some(p) = gezogen {
            self.seite = if self.seite == 0 { 0 } else { 2 };
            self.helfer.tu(Auftrag::Pruefen(p));
        }
    }

    fn neuer_stand(&mut self, s: Stand) {
        let vorher = self.stand.karte.as_ref().map(|k| k.ort.clone());
        let jetzt = s.karte.as_ref().map(|k| k.ort.clone());
        self.stand = s;
        self.welt.verbunden(jetzt.is_some());
        if vorher != jetzt || !self.geladen {
            if let (true, Datei::Liegt(..)) = (jetzt.is_some(), &self.datei) {
                self.datei = Datei::Keine;
            }
        }
        self.geladen = true;
        self.vorschlagen();
        let da: HashSet<&Path> = self.stand.aufnahmen.iter().map(Aufnahme::ort).collect();
        if self.gross.as_ref().is_some_and(|g| !da.contains(g.ort.as_path())) {
            self.gross = None;
        }
        let neu: HashSet<PathBuf> = self.stand.aufnahmen.iter().filter(|a| a.neu()).map(|a| a.ort().into()).collect();
        self.wahl.retain(|w| neu.contains(w));
        let u = &mut self.welt.u;
        u.neu = neu.len();
        u.backups = self.stand.backups.len();
        u.version = self.stand.karte.as_ref().and_then(|k| Some(k.programme[0].as_ref()?.as_ref().ok()?.version.clone())).unwrap_or_default();
        if jetzt.is_none() {
            self.geholt_von = None;
        } else if self.opt.gleich_holen && self.geholt_von != jetzt && self.laeuft.is_none() {
            self.geholt_von = jetzt;
            self.holen(neu.iter().cloned().collect());
        }
        // Vorschau für die Startseite
        let orte: Vec<PathBuf> = self.neue().take(5).chain(self.stand.aufnahmen.iter().filter(|a| !a.neu()).take(8)).map(|a| a.ort().into()).collect();
        for o in orte {
            self.vorschau(&o);
        }
        if !self.welt.beschaeftigt() {
            self.szene_bilder();
        }
    }

    /// Liegt neben der App etwas Neueres als auf der Karte?
    fn bereit(&self, art: Art) -> Option<&(Apx, Vec<u8>)> {
        let (k, u) = (self.stand.karte.as_ref()?, self.update[art as usize].as_ref()?);
        let da = k.programme[art as usize].as_ref();
        (!matches!(da, Some(Ok(_))) || match karte::vergleich(da, &u.0) {
            Vergleich::Neuer => true,
            // Gleiche Nummer, anderer Bau: Es gilt der von GitHub
            Vergleich::Unklar => self.amtlich[art as usize] && !u.0.version.is_empty() && matches!(da, Some(Ok(a)) if a.version == u.0.version),
            _ => false,
        }).then_some(u)
    }

    /// Spielt die Kamera dieses Update selbst ein? Dann liegt es heil auf ihrer Karte, und ihr PixelOS kennt den Auftrag.
    fn selbst(&self, art: Art) -> bool {
        self.stand.karte.as_ref().is_some_and(|k| art != Art::Doom && k.hoert && auftrag::installiert_selbst(&k.system) && matches!(k.programme[art as usize], Some(Ok(_))))
    }

    /// Dann steht es gleich zur Wahl: ein Klick statt Datei suchen
    fn vorschlagen(&mut self) {
        if let (Datei::Keine, Some((a, d))) = (&self.datei, self.bereit(self.art)) {
            self.datei = Datei::Gut(a.clone(), d.clone());
        }
    }

    /// PixelOS, Recovery oder DOOM: eine Zeile zum Umschalten, ein Punkt heißt "etwas Neues liegt bereit". Gibt das Ende rechts zurück.
    fn arten(&mut self, ui: &mut Ui, pos: egui::Pos2) -> f32 {
        let p = ui.painter().clone();
        let mut x = pos.x;
        for art in Art::ALLE {
            let hier = self.art == art;
            if !hier && self.laeuft.is_some() {
                continue;
            }
            let b = p.layout_no_wrap(art.name().into(), fett(17.0), TEXT).size().x;
            let punkt = !hier && self.bereit(art).is_some();
            let k = Rect::from_min_size(pos2(x - 4.0, pos.y - 2.0), vec2(b + 8.0 + if punkt { 11.0 } else { 0.0 }, 30.0));
            let a = ui.interact(k, ui.scope_id().with(("art", art as usize)), Sense::click()).on_hover_cursor(CursorIcon::PointingHand);
            a.widget_info(|| egui::WidgetInfo::selected(egui::Role::Button, true, hier, format!("{} updaten", art.name())));
            p.text(pos2(x, pos.y), Align2::LEFT_TOP, art.name(), fett(17.0), if hier || a.hovered() { TEXT } else { LEISE });
            if hier {
                p.rect_filled(Rect::from_min_size(pos2(x, pos.y + 25.0), vec2(b, 3.0)), 0.0, GRUEN);
            }
            if punkt {
                p.rect_filled(Rect::from_min_size(pos2(x + b + 4.0, pos.y + 4.0), Vec2::splat(7.0)), 0.0, GELB);
            }
            hat_fokus(ui, &a);
            if a.clicked() && !hier {
                self.art = art;
                self.datei = Datei::Keine;
                self.vorschlagen();
            }
            x = k.right() + 12.0;
        }
        x
    }

    /// Kamera und Bildschirm im Zimmer zeigen echte Bilder.
    fn szene_bilder(&mut self) {
        let mini = |a: &Aufnahme| self.bilder.get(a.ort()).and_then(|v| v.mini.clone());
        let foto = self.stand.aufnahmen.iter().filter(|a| a.karte.is_some()).find_map(mini);
        let am_pc = self.stand.aufnahmen.iter().filter(|a| !a.neu()).take(8).filter_map(mini).collect();
        self.welt.u.foto = foto;
        self.welt.gezeigt = am_pc;
    }

    fn neue(&self) -> impl Iterator<Item = &Aufnahme> {
        self.stand.aufnahmen.iter().filter(|a| a.neu())
    }

    /// Vorschaubild, wird bei Bedarf im Hintergrund geladen
    fn vorschau(&mut self, ort: &Path) -> Option<(egui::TextureId, Vec2)> {
        self.zaehler += 1;
        if let Some(v) = self.bilder.get_mut(ort) {
            v.gebraucht = self.zaehler;
            return v.tex.as_ref().map(|t| (t.id(), t.resolution_vec2()));
        }
        if self.bilder.len() > 400 {
            let mut alt: Vec<_> = self.bilder.iter().map(|(p, v)| (v.gebraucht, p.clone())).collect();
            alt.sort();
            for (_, p) in alt.into_iter().take(100) {
                self.bilder.remove(&p);
            }
        }
        self.bilder.insert(ort.into(), Vorschau { tex: None, mini: None, gebraucht: self.zaehler });
        self.lader.lade(ort, false);
        None
    }

    // ---------- Aufträge ----------

    fn holen(&mut self, l: Vec<PathBuf>) {
        if self.laeuft.is_some() || l.is_empty() {
            return;
        }
        let post = l.iter().filter_map(|p| self.bilder.get(p)?.mini.clone()).collect();
        self.laeuft = Some(Arbeit::Holen);
        self.schritt = (0, l.len());
        self.welt.gezeigt.clear();
        self.welt.anfangen(Arbeit::Holen, post);
        self.helfer.tu(Auftrag::Holen(l));
    }

    fn installieren(&mut self) {
        let (None, Some(k), Datei::Gut(_, d)) = (self.laeuft, &self.stand.karte, &self.datei) else { return };
        self.helfer.tu(Auftrag::Installieren(k.ort.clone(), d.clone()));
        self.laeuft = Some(Arbeit::Tippen);
        self.welt.anfangen(Arbeit::Tippen, Vec::new());
        self.welt.anteil = 0.5;
    }

    fn offene_backups(&self) -> Vec<PathBuf> {
        let da: HashSet<_> = self.stand.backups.iter().map(|b| b.summe).collect();
        let alle = self.stand.karte.iter().flat_map(|k| &k.backups);
        alle.filter(|b| !b.inhalt.is_empty() && !da.contains(&b.summe)).map(|b| b.ort.clone()).collect()
    }

    fn sichern(&mut self, l: Vec<PathBuf>) {
        if self.laeuft.is_none() && !l.is_empty() {
            self.laeuft = Some(Arbeit::Sichern);
            self.welt.anfangen(Arbeit::Sichern, Vec::new());
            self.helfer.tu(Auftrag::Sichern(l));
        }
    }

    /// Backup auf Wunsch: Die Kamera macht es, die App holt es danach
    fn backup_machen(&mut self) {
        let Some(k) = self.stand.karte.as_ref().filter(|k| k.hoert) else { return };
        if self.laeuft.is_none() {
            self.helfer.tu(Auftrag::Backup(k.ort.clone()));
            (self.laeuft, self.kamera_sichert) = (Some(Arbeit::Sichern), true);
            self.welt.anfangen(Arbeit::Sichern, Vec::new());
        }
    }

    fn datei_waehlen(&mut self, ctx: &egui::Context) {
        self.waehlen(ctx, Wofuer::Update);
    }

    fn waehlen(&mut self, ctx: &egui::Context, wofuer: Wofuer) {
        if self.dialog.is_some() {
            return;
        }
        let (s, e) = std::sync::mpsc::channel();
        self.dialog = Some((wofuer, e));
        let ctx = ctx.clone();
        std::thread::spawn(move || {
            let d = rfd::FileDialog::new();
            let p = match wofuer {
                Wofuer::Update => d.set_title("Datei für die Kamera auswählen").add_filter("PixelOS-Dateien", &["apx", "APX"]).pick_file(),
                Wofuer::Paket => d.set_title("Flash-Paket auswählen").add_filter("Flash-Paket", &["pxf", "PXF"]).pick_file(),
                Wofuer::Bilder => d.set_title("Ordner für Fotos und Videos").pick_folder(),
                Wofuer::Backups => d.set_title("Ordner für Backups").pick_folder(),
            };
            let _ = s.send(p);
            ctx.request_repaint();
        });
    }

    fn ordner_setzen(&mut self, wofuer: Wofuer, p: Option<PathBuf>) {
        if let Some(p) = &p
            && self.stand.karten.iter().any(|k| p.starts_with(&k.0))
        {
            return self.sag("Der Ordner liegt auf der Karte. Nimm einen am PC.", false);
        }
        match wofuer {
            Wofuer::Bilder => self.opt.bilder = p.map(|p| eigener(&p, "PixelOS")),
            _ => self.opt.backups = p.map(|p| eigener(&p, "PixelOS-Backups")),
        }
        self.ordner = self.opt.ordner();
        self.helfer.tu(Auftrag::Ordner(self.ordner.clone()));
        self.merken();
    }

    fn merken(&mut self) {
        if let Err(e) = self.opt.sichern() {
            self.sag(e, false);
        }
    }

    fn ansehen(&mut self, ort: &Path) {
        if self.gross.as_ref().is_none_or(|g| g.ort != ort) {
            self.gross = Some(Gross { ort: ort.into(), tex: None, mass: (0, 0), film: None, start: Instant::now(), bild: 0, laeuft: true });
            self.lader.lade(ort, true);
        }
    }

    // ---------- Kopfzeile ----------

    fn kopf(&mut self, ui: &mut Ui, r: Rect) {
        let p = ui.painter().clone();
        p.rect_filled(r, 0.0, TAFEL);
        p.rect_filled(Rect::from_min_max(pos2(r.left(), r.bottom() - 3.0), r.max), 0.0, GRUEN);
        logo(&p, pos2(20.0, 10.0), 3.0, GRUEN);
        pixel(&p, pos2(82.0, 5.0), "PixelOS", 3.0, GRUEN);
        pixel(&p, pos2(82.0, 30.0), "COMPANION", 2.0, TEXT);
        let mut x = 232.0;
        let neu = self.neue().count();
        for (i, n) in SEITEN.iter().enumerate() {
            let b = p.layout_no_wrap(n.to_string(), fett(16.0), TEXT).size().x + 32.0;
            let k = Rect::from_min_size(pos2(x, 9.0), vec2(b, 34.0));
            let a = ui.interact(k, ui.scope_id().with(("seite", i)), Sense::click());
            a.widget_info(|| egui::WidgetInfo::selected(egui::Role::Button, true, self.seite == i, *n));
            let hier = self.seite == i || self.seite == FLASHEN && i == 3;
            if hier {
                p.rect_filled(k, 0.0, GRUEN);
            } else if a.hovered() {
                p.rect_filled(k, 0.0, LINIE);
            }
            p.text(k.center(), Align2::CENTER_CENTER, n, fett(16.0), if hier { GRUND } else { TEXT });
            hat_fokus(ui, &a);
            if a.clicked() {
                self.seite = i;
            }
            x += b + 6.0;
            if i == 1 && neu > 0 {
                let t = p.layout_no_wrap(neu.to_string(), fett(13.0), GRUND);
                let m = Rect::from_min_size(pos2(x - 14.0, 6.0), vec2(t.size().x + 12.0, 18.0));
                p.rect_filled(m, 0.0, GELB);
                p.galley(m.center() - t.size() / 2.0, t, GRUND);
                x += m.width() - 8.0;
            }
        }
        let Some(k) = &self.stand.karte else {
            if let Some(name) = &self.kommt {
                let prozent = self.gelesen.map_or(String::new(), |q| format!(" {:.0} %", q * 100.0));
                rechts(&p, pos2(r.right() - 20.0, 9.0), format!("{name} wird gelesen …{prozent}"), norm(14.0), GRUEN);
                ladebalken(ui, Rect::from_min_size(pos2(r.right() - 220.0, 34.0), vec2(200.0, 8.0)), self.gelesen);
                return;
            }
            if let Some((geraet, name)) = self.stand.zu.clone() {
                let b = knopf_breite(ui, "Öffnen");
                let xr = r.right() - 20.0 - b;
                if knopf(ui, Rect::from_min_size(pos2(xr, 9.0), vec2(b, 34.0)), "Öffnen", true, self.laeuft.is_none()) {
                    self.helfer.tu(Auftrag::Oeffnen(geraet));
                }
                rechts(&p, pos2(xr - 16.0, 17.0), if r.width() < 1150.0 { name } else { format!("{name} steckt, ist aber zu") }, norm(14.0), TEXT);
                return;
            }
            rechts(&p, pos2(r.right() - 20.0, 17.0), if self.geladen { "Keine Karte gefunden" } else { "Suche deine Kamera …" }, norm(14.0), LEISE);
            return;
        };
        let (name, frei, ort) = (k.name.clone(), k.frei, k.ort.clone());
        let b = knopf_breite(ui, "Auswerfen");
        let xr = r.right() - 20.0 - b;
        if knopf(ui, Rect::from_min_size(pos2(xr, 9.0), vec2(b, 34.0)), "Auswerfen", false, self.laeuft.is_none()) {
            self.helfer.tu(Auftrag::Auswerfen(ort.clone()));
        }
        let mehrere = self.stand.karten.len() > 1;
        let t = rechts(&p, pos2(xr - 16.0, 7.0), if r.width() < 1150.0 { name } else { format!("{name}{}", if mehrere { "  (wechseln)" } else { " ist verbunden" }) }, fett(14.0), TEXT);
        rechts(&p, pos2(xr - 16.0, 26.0), format!("{} frei", groesse(frei)), norm(12.0), LEISE);
        p.rect_filled(Rect::from_min_size(pos2(t.left() - 18.0, 12.0), Vec2::splat(9.0)), 0.0, GRUEN);
        if mehrere && ui.interact(t.expand(6.0), ui.scope_id().with("karten"), Sense::click()).on_hover_cursor(CursorIcon::PointingHand).on_hover_text("Andere Karte nehmen").clicked() {
            let i = self.stand.karten.iter().position(|k| k.0 == ort).unwrap_or(0);
            self.helfer.tu(Auftrag::Waehlen(self.stand.karten[(i + 1) % self.stand.karten.len()].0.clone()));
        }
    }

    // ---------- Startseite ----------

    fn start(&mut self, ui: &mut Ui, r: Rect) {
        let ppp = ui.ctx().pixels_per_point();
        let phys = r.width() * ppp;
        // Ganze Pixel sehen am schärfsten aus; nur in kleinen Fenstern wird frei skaliert.
        let mut s = (phys / SCHMAL as f32).floor().max(1.0);
        while s > 1.0 && r.height() - HOCH as f32 * s / ppp < 292.0 {
            s -= 1.0;
        }
        if s < 2.0 {
            s = (phys / SCHMAL as f32).min(((r.height() - 292.0) * ppp / HOCH as f32).max(1.0));
        }
        let w = (phys / s).ceil().max(SCHMAL as f32) as usize;
        let schritte = (self.takt.elapsed().as_millis() / TAKT.as_millis()).min(1000) as u32;
        if schritte > 0 || self.welt.bild.w != w {
            // Den Rest behalten, sonst läuft alles etwas zu langsam; nach langer Pause nicht aufholen
            self.takt = if schritte > 6 { Instant::now() } else { self.takt + TAKT * schritte };
            self.welt.schritte(w, schritte.clamp(1, 6));
            self.uhr();
            // Nur neu an die Grafik schicken, wenn sich etwas bewegt hat
            if self.gemalt != self.welt.bild.px {
                self.gemalt.clone_from(&self.welt.bild.px);
                self.szene.set(ColorImage::new([w, HOCH], self.gemalt.clone()), TextureOptions::NEAREST);
            }
        }
        let f = Rect::from_min_size(r.min, vec2(w as f32, HOCH as f32) * s / ppp);
        let p = ui.painter_at(r);
        p.image(self.szene.id(), f, VOLL, Color32::WHITE);
        let a = ui.interact(f.intersect(r), ui.scope_id().with("zimmer"), Sense::click_and_drag());
        let punkt = |m: egui::Pos2| (m - f.min) * ppp / s;
        #[cfg(debug_assertions)]
        {
            let (x, y) = self.welt.mitte();
            self.claude_ort = f.min + vec2(x as f32, y as f32) * s / ppp;
        }
        if a.drag_started()
            && let Some(q) = ui.input(|i| i.pointer.press_origin()).map(punkt)
            && self.welt.wo(q.x as i32, q.y as i32) == Some(Ding::Claude)
        {
            self.welt.greifen(q.x, q.y);
        }
        if self.welt.getragen() {
            match a.interact_pointer_pos().map(punkt) {
                Some(q) if a.dragged() => self.welt.halten(q.x, q.y),
                q => {
                    if let Some(q) = q.or_else(|| ui.input(|i| i.pointer.latest_pos()).map(punkt)) {
                        self.welt.halten(q.x, q.y);
                    }
                    self.welt.loslassen();
                }
            }
            ui.ctx().set_cursor_icon(CursorIcon::Grabbing);
        }
        if let Some(m) = a.hover_pos().filter(|_| !self.welt.getragen()) {
            let q = punkt(m);
            if let Some(d) = self.welt.wo(q.x as i32, q.y as i32) {
                ui.ctx().set_cursor_icon(CursorIcon::PointingHand);
                let geklickt = a.clicked();
                let (text, seite) = match d {
                    Ding::Kamera => ("Update auf die Kamera", 2),
                    Ding::Monitor => ("Fotos ansehen", 1),
                    Ding::Regal => ("Backups ansehen", 3),
                    Ding::Claude => ("Hallo! Du kannst mich hochheben.", 0),
                };
                a.on_hover_text_at_pointer(text);
                if geklickt {
                    if d == Ding::Claude { self.welt.stups() } else { self.seite = seite }
                }
            }
        }
        // Fortschritt auf der Kante unter dem Zimmer
        let y = f.bottom();
        p.rect_filled(Rect::from_min_size(pos2(r.left(), y), vec2(r.width(), 3.0)), 0.0, LINIE);
        if self.laeuft == Some(Arbeit::Holen) {
            let q = self.schritt.0 as f32 / self.schritt.1.max(1) as f32;
            p.rect_filled(Rect::from_min_size(pos2(r.left(), y), vec2(r.width() * q, 3.0)), 0.0, GRUEN);
        } else if let (Some(Arbeit::Sichern), Some(q)) = (self.laeuft, self.gelesen) {
            p.rect_filled(Rect::from_min_size(pos2(r.left(), y), vec2(r.width() * q, 3.0)), 0.0, GRUEN);
        }
        let b = r.width() / 3.0;
        for i in 0..3 {
            let rand = if r.width() < 1150.0 { 20.0 } else { 28.0 };
            let feld = Rect::from_min_max(pos2(r.left() + b * i as f32 + rand, y + 22.0), pos2(r.left() + b * (i + 1) as f32 - rand, r.bottom()));
            if i > 0 {
                p.rect_filled(Rect::from_min_max(pos2(feld.left() - rand - 1.0, y + 26.0), pos2(feld.left() - rand + 1.0, (y + 290.0).min(r.bottom() - 10.0))), 0.0, LINIE);
            }
            match i {
                0 => self.feld_fotos(ui, feld),
                1 => self.feld_update(ui, feld),
                _ => self.feld_karte(ui, feld),
            }
        }
        // Im Hintergrund reicht weniger, das spart Strom
        let pause = match (self.welt.beschaeftigt(), ui.input(|i| i.focused), self.welt.schlaeft()) {
            (true, ..) | (_, true, false) => TAKT,
            (_, false, true) => TAKT * 6,
            _ => TAKT * 3,
        };
        ui.ctx().request_repaint_after(pause.saturating_sub(self.takt.elapsed()));
    }

    fn feld_fotos(&mut self, ui: &mut Ui, f: Rect) {
        let p = ui.painter().clone();
        let (x, y, w) = (f.left(), f.top(), f.width());
        let neu: Vec<PathBuf> = self.neue().map(|a| a.ort().into()).collect();
        let am_pc = self.stand.aufnahmen.len() - neu.len();
        p.text(f.min, Align2::LEFT_TOP, "Fotos und Videos", fett(18.0), TEXT);
        rechts(&p, pos2(f.right(), y + 5.0), format!("{am_pc} am PC"), norm(13.0), LEISE);
        let gross = if self.laeuft == Some(Arbeit::Holen) { format!("{} von {}", self.schritt.0, self.schritt.1) } else if self.stand.karte.is_none() { if self.geladen && self.kommt.is_none() { "Keine Karte".into() } else { "...".into() } } else if self.stand.aufnahmen.is_empty() { "Noch leer".into() } else if neu.is_empty() { "Alles da".into() } else { format!("{} neu", neu.len()) };
        pixel(&p, pos2(x, y + 38.0), &gross, if w < 300.0 { 4.0 } else { 5.0 }, TEXT);
        let zeigen: Vec<PathBuf> = if neu.is_empty() { self.stand.aufnahmen.iter().take(8).map(|a| a.ort().into()).collect() } else { neu.clone() };
        let k = 72.0f32.min((w - 32.0) / 5.0);
        let passt = (((w + 8.0) / (k + 8.0)) as usize).max(1);
        for (i, o) in zeigen.iter().take(passt).enumerate() {
            let q = Rect::from_min_size(pos2(x + i as f32 * (k + 8.0), y + 92.0), vec2(k, k));
            p.rect_filled(q, 0.0, TAFEL);
            if i + 1 == passt && zeigen.len() > passt {
                p.text(q.center(), Align2::CENTER_CENTER, format!("+{}", zeigen.len() - i), fett(18.0), TEXT);
            } else if let Some((t, g)) = self.vorschau(o) {
                p.image(t, q, fuellen(g, q.size()), Color32::WHITE);
            }
            let a = ui.interact(q, ui.scope_id().with(("start", i)), Sense::click()).on_hover_cursor(CursorIcon::PointingHand);
            if a.clicked() {
                self.seite = 1;
                self.ansehen(o);
            }
        }
        if zeigen.is_empty() {
            absatz(&p, pos2(x, y + 96.0), if self.stand.karte.is_some() { "Auf der Karte sind noch keine Aufnahmen." } else if self.kommt.is_some() { "Die Karte wird gerade gelesen." } else { "Steck die microSD-Karte in den PC. Oder schließ die Kamera an und wähle dort „Lesen und schreiben“." }, 14.0, LEISE, w);
        }
        let alle = if neu.is_empty() { "Alle holen".to_string() } else { format!("Alle {} holen", neu.len()) };
        match knoepfe(ui, pos2(x, y + 184.0), w, &[(&alle, true, !neu.is_empty() && self.laeuft.is_none()), ("Aussuchen", false, !self.stand.aufnahmen.is_empty())]) {
            Some(0) => self.holen(neu),
            Some(_) => self.seite = 1,
            _ => {}
        }
        if f.height() > 262.0 {
            zeile(&p, pos2(x, y + 238.0), format!("Ziel: {}", kurz(&self.ordner.bilder)), norm(13.0), LEISE, w);
        }
    }

    fn feld_update(&mut self, ui: &mut Ui, f: Rect) {
        let p = ui.painter().clone();
        let (x, y, w) = (f.left(), f.top(), f.width());
        let ende = self.arten(ui, f.min);
        let art = self.art;
        let da = self.stand.karte.as_ref().and_then(|k| k.programme[art as usize].as_ref());
        let alt = match da {
            Some(Ok(a)) if a.version.is_empty() => "da".to_string(),
            Some(Ok(a)) => a.version.replace("Update ", ""),
            Some(Err(_)) => "defekt".into(),
            None => "leer".into(),
        };
        let (zustand, farbe) = match (&self.datei, self.laeuft) {
            (_, Some(Arbeit::Tippen)) if self.kamera_installiert => ("Kamera installiert … Kabel nicht berühren!", GELB),
            (_, Some(Arbeit::Tippen)) => ("Kopiere … Kabel nicht berühren!", GELB),
            (Datei::Gut(..), _) => ("Datei geprüft", GRUEN),
            (Datei::Liegt(..), _) => ("Auf der Karte", GRUEN),
            (Datei::Schlecht(..), _) => ("Geht nicht", ROT),
            _ if da.is_some() => ("Auf der Karte", LEISE),
            _ => ("", LEISE),
        };
        // In der schmalen Spalte der Startseite ist neben der Auswahl kein Platz dafür
        if p.layout_no_wrap(zustand.into(), norm(13.0), farbe).size().x < f.right() - ende {
            rechts(&p, pos2(f.right(), y + 5.0), zustand, norm(13.0), farbe);
        }
        let g = if w < 330.0 { 3.0 } else { 4.0 };
        let mut zeilen: Vec<(String, Color32)> = Vec::new();
        let mut kann = false;
        if let Datei::Gut(a, _) = &self.datei {
            let b = pixel(&p, pos2(x, y + 40.0), &alt, g, LEISE);
            let m = y + 40.0 + 3.5 * g;
            p.rect_filled(Rect::from_min_size(pos2(x + b + 18.0, m - 2.0), vec2(22.0, 4.0)), 0.0, GRUEN);
            for i in 0..4 {
                let h = (4 - i) as f32 * 8.0 - 4.0;
                p.rect_filled(Rect::from_min_size(pos2(x + b + 40.0 + i as f32 * 4.0, m - h / 2.0), vec2(4.0, h)), 0.0, GRUEN);
            }
            pixel(&p, pos2(x + b + 74.0, y + 40.0), &if a.version.is_empty() { "neu".into() } else { a.version.replace("Update ", "") }, g, TEXT);
            zeilen.push((format!("Passt zu deiner Kamera, {}", groesse(a.bytes as u64)), TEXT));
            let v = karte::vergleich(da, a);
            let unlesbar = matches!(da, Some(Err(t)) if t == karte::UNLESBAR);
            kann = v != Vergleich::Gleich && self.stand.karte.is_some() && !unlesbar;
            match v {
                Vergleich::Gleich => zeilen.push(("Genau diese Version liegt schon auf der Karte".into(), GELB)),
                Vergleich::Unklar if self.amtlich[art as usize] && a.version == alt => zeilen.push(("Gleiche Nummer, aber der neuere Bau von GitHub".into(), TEXT)),
                Vergleich::Aelter => zeilen.push(("Achtung: Auf der Karte liegt eine neuere".into(), GELB)),
                _ => {}
            }
            if self.stand.karte.is_none() {
                zeilen.push((if self.kommt.is_some() { "Die Karte wird gerade gelesen" } else { "Steck zuerst die Karte ein" }.into(), GELB));
            } else if unlesbar {
                zeilen.push((karte::UNLESBAR.into(), ROT));
            } else if matches!(da, Some(Err(_))) {
                zeilen.push(("Nur die alte Datei auf der Karte ist kaputt, nicht die Kamera.".into(), TEXT));
            } else if da.is_some() && kann {
                zeilen.push(("Die alte Version bleibt als Reserve".into(), TEXT));
            }
        } else {
            pixel(&p, pos2(x, y + 40.0), &if self.stand.karte.is_some() { alt } else { "-".into() }, g, TEXT);
            match &self.datei {
                Datei::Liegt(a, _) if self.selbst(a.art) => zeilen.push(("Die Kamera kann es jetzt selbst installieren".into(), TEXT)),
                Datei::Liegt(a, _) => {
                    let punkt = if a.art == Art::Doom { "DOOM steht dann in SPIELE" } else { "Beim Einschalten HOCH gedrückt halten" };
                    zeilen.push(("Karte auswerfen, in die Kamera stecken".into(), TEXT));
                    zeilen.push((punkt.into(), TEXT));
                    if a.art != Art::Doom {
                        zeilen.push((format!("„{}-Update“ wählen und mit JA bestätigen", a.art.name()), TEXT));
                    }
                }
                Datei::Schlecht(n, e) => zeilen.extend([(n.clone(), TEXT), (e.clone(), ROT)]),
                _ => {
                    zeilen.push((["Das System deiner Kamera.", "Das Rettungsmenü: sichert und repariert deine Kamera.", "Das Spiel. Es läuft immer von der Karte."][art as usize].into(), LEISE));
                    zeilen.push((format!("Wähle eine Datei für {} (.APX). Die App prüft sie zuerst.", art.name()), LEISE));
                }
            }
        }
        if zeilen.len() < 3 && self.wackelt.is_some_and(|t| t.elapsed() < Duration::from_secs(600)) {
            zeilen.push(("Das Kabel wackelt. Fass es beim Kopieren nicht an.".into(), GELB));
        }
        let mut zy = y + 92.0;
        for (t, c) in zeilen {
            p.rect_filled(Rect::from_min_size(pos2(x, zy + 7.0), Vec2::splat(6.0)), 0.0, if c == TEXT { GRUEN } else { c });
            zy += absatz(&p, pos2(x + 16.0, zy), &t, 14.0, c, w - 16.0) + 5.0;
        }
        let frei = self.laeuft.is_none() && self.dialog.is_none();
        let l: &[(&str, bool, bool)] = if matches!(self.datei, Datei::Gut(..)) { &[("Auf die Karte legen", true, kann && frei), ("Andere", false, frei)] } else if matches!(self.datei, Datei::Liegt(..)) { &[(if self.selbst(art) { "Installieren" } else { "So geht’s weiter" }, true, true), ("Andere Datei", false, frei)] } else if self.selbst(art) { &[("Installieren", true, frei), ("Datei auswählen", false, frei)] } else { &[("Datei auswählen", true, frei)] };
        match knoepfe(ui, pos2(x, y + 184.0), w, l) {
            Some(0) if matches!(self.datei, Datei::Gut(..)) => self.installieren(),
            Some(0) if l.len() == 2 => self.anleitung = Some(Anleitung::neu(ui.ctx(), art, 1)),
            Some(_) => self.datei_waehlen(ui.ctx()),
            None => {}
        }
        if f.height() > 262.0 && self.stand.karte.is_some() {
            let t = |a: Art| match self.stand.karte.as_ref().and_then(|k| k.programme[a as usize].as_ref()) {
                None => "keine Datei".to_string(),
                Some(Err(_)) => "Datei kaputt".into(),
                Some(Ok(v)) if v.version.is_empty() => "vorhanden".into(),
                Some(Ok(v)) => v.version.clone(),
            };
            zeile(&p, pos2(x, y + 238.0), format!("PixelOS: {}, Recovery: {}, DOOM: {}", t(Art::PixelOs), t(Art::Recovery), t(Art::Doom)), norm(13.0), LEISE, w);
        }
    }

    fn balken(p: &Painter, r: Rect, k: &Karte) {
        p.rect_filled(r, 0.0, TAFEL);
        let mut x = r.left();
        for (b, c) in k.bytes.iter().zip([GRUEN, BLAU, rgb(217, 119, 87)]) {
            // Kleines bleibt sichtbar, damit die Farbe zur Legende passt
            let w = if *b == 0 { 0.0 } else { (*b as f32 / k.gesamt.max(1) as f32 * r.width()).max(5.0) };
            p.rect_filled(Rect::from_min_size(pos2(x, r.top()), vec2(w, r.height())), 0.0, c);
            x += if w > 0.0 { w + 2.0 } else { 0.0 };
        }
    }

    fn feld_karte(&mut self, ui: &mut Ui, f: Rect) {
        let p = ui.painter().clone();
        let (x, y, w) = (f.left(), f.top(), f.width());
        p.text(f.min, Align2::LEFT_TOP, "Karte und Backups", fett(18.0), TEXT);
        let offen = self.offene_backups();
        rechts(&p, pos2(f.right(), y + 5.0), format!("{} am PC", viele(self.stand.backups.len(), "Backup", "Backups")), norm(13.0), LEISE);
        if let Some(k) = &self.stand.karte {
            Self::balken(&p, Rect::from_min_size(pos2(x, y + 42.0), vec2(w, 26.0)), k);
            let teile = [("Fotos", k.bytes[0], GRUEN), ("Videos", k.bytes[1], BLAU), ("Sonstiges", k.bytes[2], rgb(217, 119, 87)), ("Frei", k.frei, LINIE)];
            for (i, (n, b, c)) in teile.into_iter().enumerate() {
                let (h, sp) = ((w - 20.0) / 2.0, i as f32 % 2.0);
                let (lx, ly) = (x + sp * (h + 20.0), y + 84.0 + (i / 2) as f32 * 28.0);
                p.rect_filled(Rect::from_min_size(pos2(lx, ly + 5.0), Vec2::splat(10.0)), 0.0, c);
                let g = rechts(&p, pos2(lx + h, ly), groesse(b), norm(14.0), LEISE);
                zeile(&p, pos2(lx + 18.0, ly), n, norm(14.0), TEXT, g.left() - lx - 24.0);
            }
            let t = match (offen.len(), k.backups.len()) {
                _ if k.fehlen > 0 => format!("{} noch gelesen …", viele(k.fehlen, "Backup wird", "Backups werden")),
                (_, 0) => "Auf der Karte ist kein Backup.".to_string(),
                (0, n) => format!("{} auf der Karte, alles gesichert.", viele(n, "Backup", "Backups")),
                (n, _) => format!("{} noch nicht am PC.", viele(n, "Backup ist", "Backups sind")),
            };
            zeile(&p, pos2(x, y + if k.fehlen > 0 { 143.0 } else { 148.0 }), t, norm(14.0), if offen.is_empty() || k.fehlen > 0 { LEISE } else { GELB }, w);
            if k.fehlen > 0 {
                ladebalken(ui, Rect::from_min_size(pos2(x, y + 167.0), vec2(w, 6.0)), self.gelesen);
            }
        } else {
            absatz(&p, pos2(x, y + 42.0), "Ein Backup enthält den ganzen Speicher deiner Kamera. Damit kannst du sie immer wiederherstellen.", 14.0, LEISE, w);
        }
        let k_fehlen = self.stand.karte.as_ref().map_or(0, |k| k.fehlen);
        match knoepfe(ui, pos2(x, y + 184.0), w, &[("Backup sichern", true, !offen.is_empty() && k_fehlen == 0 && self.laeuft.is_none()), ("Alle ansehen", false, true)]) {
            Some(0) => self.sichern(offen),
            Some(_) => self.seite = 3,
            None => {}
        }
        if f.height() > 262.0 {
            zeile(&p, pos2(x, y + 238.0), format!("Ziel: {}", kurz(&self.ordner.backups)), norm(13.0), LEISE, w);
        }
    }

    // ---------- Fotos ----------

    fn passt(&self, a: &Aufnahme, f: usize) -> bool {
        match f {
            1 => a.neu(),
            2 => !a.video,
            3 => a.video,
            _ => true,
        }
    }

    fn fotos(&mut self, ui: &mut Ui, r: Rect) {
        let p = ui.painter().clone();
        let dunkel = rgb(17, 23, 29);
        let links = Rect::from_min_size(r.min, vec2(200.0, r.height()));
        p.rect_filled(links, 0.0, dunkel);
        let mut y = links.top() + 14.0;
        for (i, n) in FILTER.iter().enumerate() {
            let z = self.stand.aufnahmen.iter().filter(|a| self.passt(a, i)).count();
            let k = Rect::from_min_size(pos2(links.left(), y), vec2(200.0, 32.0));
            let a = ui.interact(k, ui.scope_id().with(("filter", i)), Sense::click());
            a.widget_info(|| egui::WidgetInfo::selected(egui::Role::Button, true, self.filter == i, *n));
            let an = self.filter == i;
            if an || a.hovered() {
                p.rect_filled(k, 0.0, TAFEL);
            }
            if an {
                p.rect_filled(Rect::from_min_size(k.min, vec2(4.0, 32.0)), 0.0, GRUEN);
            }
            p.text(pos2(k.left() + 24.0, k.center().y), Align2::LEFT_CENTER, n, if an { fett(15.0) } else { norm(15.0) }, TEXT);
            p.text(pos2(k.right() - 20.0, k.center().y), Align2::RIGHT_CENTER, z, norm(13.0), if i == 1 && z > 0 { GELB } else { LEISE });
            hat_fokus(ui, &a);
            if a.clicked() {
                (self.filter, self.tag) = (i, None);
            }
            y += 34.0;
        }
        y += 14.0;
        p.rect_filled(Rect::from_min_size(pos2(24.0, y), vec2(152.0, 1.0)), 0.0, LINIE);
        // Tage zum Springen
        let gefiltert: Vec<(Option<NaiveDate>, Aufnahme)> = self.stand.aufnahmen.iter().filter(|a| self.passt(a, self.filter)).map(|a| (tag(a.zeit), a.clone())).collect();
        let mut tage: Vec<(Option<NaiveDate>, usize)> = Vec::new();
        for (t, _) in &gefiltert {
            match tage.last_mut() {
                Some(l) if l.0 == *t => l.1 += 1,
                _ => tage.push((*t, 1)),
            }
        }
        let viel = tage.iter().map(|t| t.1).max().unwrap_or(1);
        let mut sprung = None;
        y += 14.0;
        for (t, n) in &tage {
            if y > links.bottom() - 40.0 {
                break;
            }
            let k = Rect::from_min_size(pos2(links.left(), y), vec2(200.0, 34.0));
            let a = ui.interact(k, ui.scope_id().with(("tag", t)), Sense::click()).on_hover_cursor(CursorIcon::PointingHand);
            if a.hovered() {
                p.rect_filled(k, 0.0, TAFEL);
            }
            p.text(pos2(24.0, y + 4.0), Align2::LEFT_TOP, tag_name(*t), norm(14.0), TEXT);
            p.text(pos2(180.0, y + 5.0), Align2::RIGHT_TOP, n, norm(13.0), LEISE);
            p.rect_filled(Rect::from_min_size(pos2(24.0, y + 27.0), vec2((152.0 * *n as f32 / viel as f32).max(4.0), 3.0)), 0.0, if a.hovered() { GRUEN } else { LINIE });
            if a.clicked() {
                sprung = Some(*t);
            }
            y += 38.0;
        }

        let rb = (r.width() * 0.29).clamp(300.0, 460.0);
        let detail = Rect::from_min_max(pos2(r.right() - rb, r.top()), r.max);
        p.rect_filled(detail, 0.0, dunkel);
        let neu: Vec<PathBuf> = self.neue().map(|a| a.ort().into()).collect();
        let unten = if neu.is_empty() && self.laeuft != Some(Arbeit::Holen) { 0.0 } else { 74.0 };
        let mitte = Rect::from_min_max(pos2(links.right(), r.top()), pos2(detail.left(), r.bottom() - unten));

        // Raster
        let (gx, gw) = (mitte.left() + 20.0, mitte.width() - 40.0);
        let spalten = ((gw + 8.0) / (self.kachel + 8.0)).round().max(1.0) as usize;
        let kw = (gw + 8.0) / spalten as f32 - 8.0;
        let kh = (kw * 0.75).round();
        let mut feld = 0.0;
        let mut reihen: Vec<(f32, Option<(Option<NaiveDate>, usize, usize)>, std::ops::Range<usize>)> = Vec::new();
        let mut i = 0;
        for (t, n) in &tage {
            let neu = gefiltert[i..i + n].iter().filter(|g| g.1.neu()).count();
            if sprung == Some(*t) {
                ui.data_mut(|d| d.insert_temp(ui.scope_id().with("sprung"), feld));
            }
            reihen.push((feld, Some((*t, *n, neu)), 0..0));
            feld += 48.0;
            for s in (i..i + n).step_by(spalten) {
                reihen.push((feld, None, s..(s + spalten).min(i + n)));
                feld += kh + 8.0;
            }
            i += n;
            feld += 14.0;
        }
        self.tasten(ui, &gefiltert, spalten);
        let mut kind = ui.new_child(egui::UiBuilder::new().max_rect(mitte.shrink2(vec2(0.0, 0.0))));
        let mut scroll = egui::ScrollArea::vertical().auto_shrink(false).id_salt("raster");
        if let Some(y) = ui.data_mut(|d| d.remove_temp::<f32>(ui.scope_id().with("sprung"))) {
            scroll = scroll.vertical_scroll_offset(y);
        }
        scroll.show_viewport(&mut kind, |ui, sicht| {
            ui.set_height(feld + 20.0);
            let oben = ui.max_rect().top();
            let p = ui.painter().clone();
            for (y, titel, bereich) in &reihen {
                if y + kh + 50.0 < sicht.top() || *y > sicht.bottom() {
                    continue;
                }
                let ry = oben + y;
                if let Some((t, n, neu)) = titel {
                    let b = p.text(pos2(gx, ry + 12.0), Align2::LEFT_TOP, tag_name(*t), fett(20.0), TEXT);
                    let gewaehlt = gefiltert.iter().filter(|g| g.0 == *t && self.wahl.contains(g.1.ort())).count();
                    let mut s = if *neu > 0 { format!("{neu} neu") } else { format!("{}, alles am PC", viele(*n, "Aufnahme", "Aufnahmen")) };
                    if gewaehlt > 0 {
                        s += &format!(", {gewaehlt} ausgewählt");
                    }
                    p.text(pos2(b.right() + 12.0, ry + 18.0), Align2::LEFT_TOP, s, norm(14.0), LEISE);
                }
                for (s, j) in bereich.clone().enumerate() {
                    let q = Rect::from_min_size(pos2(gx + s as f32 * (kw + 8.0), ry), vec2(kw, kh));
                    self.kachel(ui, &p, q, &gefiltert[j].1);
                }
            }
        });
        if gefiltert.is_empty() {
            let t = if self.stand.aufnahmen.is_empty() { "Noch keine Aufnahmen" } else { "Hier ist nichts" };
            let m = mitte.center();
            p.text(m - vec2(0.0, 14.0), Align2::CENTER_CENTER, t, fett(20.0), TEXT);
            let t = if self.filter == 1 { "Alle Aufnahmen sind schon am PC." } else if self.kommt.is_some() { "Die Karte wird gerade gelesen." } else if self.stand.karte.is_none() { "Steck die Karte ein, dann erscheinen hier deine Fotos." } else { "Mach ein Foto mit der Kamera und komm wieder." };
            p.text(m + vec2(0.0, 14.0), Align2::CENTER_CENTER, t, norm(14.0), LEISE);
        }
        self.groesse_regler(ui, pos2(mitte.right() - 128.0, mitte.top() + 10.0));

        if unten > 0.0 {
            let u = Rect::from_min_max(pos2(mitte.left(), mitte.bottom()), pos2(mitte.right(), r.bottom()));
            p.rect_filled(u, 0.0, TAFEL);
            p.rect_filled(Rect::from_min_size(u.min, vec2(u.width(), 2.0)), 0.0, LINIE);
            let holt = self.laeuft == Some(Arbeit::Holen);
            if holt {
                p.rect_filled(Rect::from_min_size(u.min, vec2(u.width() * self.schritt.0 as f32 / self.schritt.1.max(1) as f32, 2.0)), 0.0, GRUEN);
            }
            let n = self.wahl.len();
            let bytes: u64 = self.stand.aufnahmen.iter().filter(|a| a.neu() && (n == 0 || self.wahl.contains(a.ort()))).map(|a| a.bytes).sum();
            let titel = if holt { format!("{} von {} geholt", self.schritt.0, self.schritt.1) } else if n > 0 { format!("{n} ausgewählt") } else { format!("{} neu", neu.len()) };
            p.text(u.min + vec2(20.0, 15.0), Align2::LEFT_TOP, titel, fett(16.0), TEXT);
            let frei = self.laeuft.is_none();
            let (a, b) = (format!("{n} holen"), format!("Alle {} holen", neu.len()));
            let l: Vec<(&str, bool, bool)> = if n > 0 { vec![(&a, true, frei), (&b, false, frei), ("Aufheben", false, frei)] } else { vec![(&b, true, frei)] };
            let br: f32 = l.iter().map(|k| knopf_breite(ui, k.0) + 12.0).sum();
            zeile(&p, u.min + vec2(20.0, 38.0), format!("{}, nach {}", groesse(bytes), kurz(&self.ordner.bilder)), norm(13.0), LEISE, u.width() - br - 50.0);
            match (knoepfe(ui, pos2(u.right() - br - 8.0, u.top() + 19.0), br + 1.0, &l), n > 0) {
                (Some(0), true) => self.holen(self.neue().map(|a| a.ort().to_path_buf()).filter(|o| self.wahl.contains(o)).collect()),
                (Some(2), _) => self.wahl.clear(),
                (Some(_), _) => self.holen(neu),
                _ => {}
            }
        }
        self.detail(ui, detail, &gefiltert);
    }

    fn groesse_regler(&mut self, ui: &mut Ui, pos: egui::Pos2) {
        let r = Rect::from_min_size(pos, vec2(108.0, 24.0));
        let a = ui.interact(r.expand2(vec2(6.0, 4.0)), ui.scope_id().with("groesse"), Sense::click_and_drag()).on_hover_text("Größe der Vorschau");
        if let Some(m) = a.interact_pointer_pos() {
            self.kachel = 110.0 + ((m.x - r.left()) / r.width()).clamp(0.0, 1.0) * 250.0;
        }
        if a.drag_stopped() || a.clicked() {
            self.opt.kachel = self.kachel;
            self.merken();
        }
        let q = (self.kachel - 110.0) / 250.0;
        let p = ui.painter();
        p.rect_filled(r.expand2(vec2(10.0, 2.0)), 0.0, GRUND);
        let l = Rect::from_min_size(pos2(r.left(), r.center().y - 2.0), vec2(r.width(), 4.0));
        p.rect_filled(l, 0.0, LINIE);
        p.rect_filled(Rect::from_min_size(l.min, vec2(l.width() * q, 4.0)), 0.0, GRUEN);
        p.rect_filled(Rect::from_center_size(pos2(l.left() + l.width() * q, l.center().y), vec2(8.0, 16.0)), 0.0, TEXT);
    }

    fn kachel(&mut self, ui: &mut Ui, p: &Painter, q: Rect, a: &Aufnahme) {
        let ort = a.ort();
        let r = ui.interact(q, ui.scope_id().with(ort), Sense::click()).on_hover_cursor(CursorIcon::PointingHand);
        r.widget_info(|| egui::WidgetInfo::selected(egui::Role::Button, true, self.wahl.contains(ort), &a.name));
        p.rect_filled(q, 0.0, TAFEL);
        if let Some((t, g)) = self.vorschau(ort) {
            p.image(t, q, fuellen(g, q.size()), Color32::WHITE);
        }
        let gewaehlt = self.wahl.contains(ort);
        if a.video {
            let m = Rect::from_min_size(q.left_bottom() + vec2(8.0, -30.0), vec2(26.0, 22.0));
            p.rect_filled(m, 0.0, GRUND);
            dreieck(p, Rect::from_center_size(m.center(), vec2(9.0, 11.0)), GRUEN);
        }
        if a.neu() {
            let m = Rect::from_min_size(q.min + vec2(8.0, 8.0), vec2(34.0, 18.0));
            p.rect_filled(m, 0.0, GELB);
            p.text(m.center(), Align2::CENTER_CENTER, "neu", fett(12.0), GRUND);
            let k = Rect::from_min_size(pos2(q.right() - 30.0, q.top() + 8.0), Vec2::splat(22.0));
            if gewaehlt || r.hovered() || ui.rect_contains_pointer(q) {
                p.rect_filled(k, 0.0, if gewaehlt { GRUEN } else { GRUND.gamma_multiply(0.8) });
                if gewaehlt { haken(p, k, GRUND) } else { rahmen(p, k, 2.0, TEXT) }
            }
        }
        if gewaehlt {
            rahmen(p, q, 4.0, GRUEN);
        } else if self.gross.as_ref().is_some_and(|g| g.ort == ort) {
            rahmen(p, q, 3.0, TEXT);
        }
        hat_fokus(ui, &r);
        if r.clicked() {
            let ecke = r.interact_pointer_pos().is_some_and(|m| m.x > q.right() - 38.0 && m.y < q.top() + 38.0);
            if a.neu() && (ecke || ui.input(|i| i.modifiers.command)) {
                self.umschalten(ort);
            } else {
                self.ansehen(ort);
            }
        }
    }

    fn umschalten(&mut self, ort: &Path) {
        if !self.wahl.remove(ort) {
            self.wahl.insert(ort.into());
        }
    }

    /// Pfeiltasten blättern, Leertaste wählt aus
    fn tasten(&mut self, ui: &Ui, l: &[(Option<NaiveDate>, Aufnahme)], spalten: usize) {
        if l.is_empty() || ui.ctx().memory(|m| m.focused().is_some()) {
            return;
        }
        let weg = ui.input(|i| [(Key::ArrowLeft, -1), (Key::ArrowRight, 1), (Key::ArrowUp, -(spalten as i32)), (Key::ArrowDown, spalten as i32)].iter().filter(|k| i.key_pressed(k.0)).map(|k| k.1).sum::<i32>());
        let i = self.gross.as_ref().and_then(|g| l.iter().position(|a| a.1.ort() == g.ort));
        if weg != 0 {
            let z = i.map_or(0, |i| (i as i32 + weg).clamp(0, l.len() as i32 - 1) as usize);
            self.ansehen(&l[z].1.ort().to_path_buf());
        }
        if ui.input(|i| i.key_pressed(Key::Space)) && let Some(a) = i.map(|i| &l[i].1).filter(|a| a.neu()) {
            self.umschalten(a.ort());
        }
    }

    fn detail(&mut self, ui: &mut Ui, r: Rect, l: &[(Option<NaiveDate>, Aufnahme)]) {
        let p = ui.painter().clone();
        let (x, w) = (r.left() + 16.0, r.width() - 32.0);
        let q = Rect::from_min_size(pos2(x, r.top() + 16.0), vec2(w, w * 0.75));
        p.rect_filled(q, 0.0, GRUND);
        rahmen(&p, q, 2.0, LINIE);
        let gefunden = self.gross.as_ref().and_then(|g| Some((l.iter().position(|a| a.1.ort() == g.ort), self.stand.aufnahmen.iter().find(|a| a.ort() == g.ort)?.clone())));
        let (Some((platz, a)), Some(g)) = (gefunden, &mut self.gross) else {
            p.text(q.center(), Align2::CENTER_CENTER, "Klick ein Bild an", norm(14.0), LEISE);
            absatz(&p, pos2(x, q.bottom() + 18.0), "Mit den Pfeiltasten blätterst du weiter. Die Leertaste oder das Kästchen oben rechts am Bild wählt neue Bilder aus.", 14.0, LEISE, w);
            return;
        };
        if let (Some(f), Some(t)) = (&g.film, &mut g.tex) && g.laeuft {
            let n = (g.start.elapsed().as_secs_f32() * f.fps) as usize % f.anzahl;
            if n != g.bild {
                g.bild = n;
                f.zeige(n);
            }
            if let Some(b) = f.bild.try_iter().last() {
                t.set(farbbild(&b), TextureOptions::LINEAR);
            }
            ui.ctx().request_repaint_after(Duration::from_secs_f32(0.5 / f.fps));
        }
        match &g.tex {
            Some(t) => {
                p.image(t.id(), einpassen(t.resolution_vec2(), q.shrink(2.0)), VOLL, Color32::WHITE);
            }
            None => {
                p.text(q.center(), Align2::CENTER_CENTER, "Lade …", norm(14.0), LEISE);
            }
        }
        if let Some(f) = &g.film {
            let anteil = g.bild as f32 / f.anzahl as f32;
            p.rect_filled(Rect::from_min_size(pos2(q.left(), q.bottom() - 5.0), vec2(q.width() * anteil, 5.0)), 0.0, GRUEN);
            let k = ui.interact(q, ui.scope_id().with("film"), Sense::click()).on_hover_cursor(CursorIcon::PointingHand);
            if !g.laeuft {
                let m = Rect::from_center_size(q.center(), Vec2::splat(54.0));
                p.rect_filled(m, 0.0, GRUND);
                dreieck(&p, Rect::from_center_size(m.center() + vec2(2.0, 0.0), vec2(20.0, 24.0)), GRUEN);
            }
            if k.clicked() {
                g.laeuft = !g.laeuft;
                g.start = Instant::now() - Duration::from_secs_f32(g.bild as f32 / f.fps);
            }
        }
        let mut y = q.bottom() + 16.0;
        let mut b = w;
        if let Some(i) = platz {
            b = rechts(&p, pos2(x + w, y + 4.0), format!("{} von {}", i + 1, l.len()), norm(13.0), LEISE).left() - x - 10.0;
        }
        zeile(&p, pos2(x, y), &a.name, fett(18.0), TEXT, b);
        y += 36.0;
        let mass = if g.mass.0 > 0 { format!("{} x {}, {}", g.mass.0, g.mass.1, groesse(a.bytes)) } else { groesse(a.bytes) };
        let mut werte = vec![("Aufgenommen", wann(a.zeit), TEXT), ("Größe", mass, TEXT)];
        if let Some(f) = &g.film {
            werte.push(("Länge", format!("{:.1} s", f.anzahl as f32 / f.fps).replace('.', ","), TEXT));
        }
        werte.push(("Am PC", if a.neu() { "noch nicht".into() } else { "ja".into() }, if a.neu() { GELB } else { GRUEN }));
        for (n, v, c) in werte {
            p.text(pos2(x, y), Align2::LEFT_TOP, n, norm(14.0), LEISE);
            rechts(&p, pos2(x + w, y), v, norm(14.0), c);
            y += 26.0;
        }
        y += 14.0;
        if a.neu() {
            if let Some(0) = knoepfe(ui, pos2(x, y), w, &[("Holen", true, self.laeuft.is_none())]) {
                self.holen(vec![a.ort().into()]);
            }
        } else if let Some(i) = knoepfe(ui, pos2(x, y), w, &[("Öffnen", true, true), ("Ordner", false, true)]) {
            // Öffnen startet das normale Bildprogramm
            let ziel = if i == 0 { a.ort().to_path_buf() } else { self.ordner.bilder.clone() };
            self.helfer.tu(Auftrag::Zeigen(ziel));
        }
    }

    // ---------- Update und Backups ----------

    fn update(&mut self, ui: &mut Ui, r: Rect) {
        let b = r.width().min(1040.0);
        let f = Rect::from_min_size(pos2(r.center().x - b / 2.0 + 28.0, r.top() + 32.0), vec2(b - 56.0, r.height() - 32.0));
        let p = ui.painter().clone();
        p.text(f.min, Align2::LEFT_TOP, "Update auf die Karte legen", fett(24.0), TEXT);
        let kb = knopf_breite(ui, "Anleitung");
        if knopf(ui, Rect::from_min_size(pos2(f.right() - kb, f.top()), vec2(kb, 36.0)), "Anleitung", false, true) {
            self.anleitung = Some(Anleitung::neu(ui.ctx(), self.art, 0));
        }
        let sb = knopf_breite(ui, "Nach Updates suchen");
        if knopf(ui, Rect::from_min_size(pos2(f.right() - kb - 12.0 - sb, f.top()), vec2(sb, 36.0)), if self.fragt { "Frage GitHub …" } else { "Nach Updates suchen" }, false, self.laeuft.is_none() && !self.fragt) {
            self.fragt = true;
            self.helfer.online(true);
        }
        absatz(&p, f.min + vec2(0.0, 38.0), "Die App holt neue Versionen von GitHub. Du kannst auch eine Datei ins Fenster ziehen. Jede wird zuerst geprüft.", 15.0, LEISE, f.width());
        let kasten = Rect::from_min_size(f.min + vec2(0.0, 84.0), vec2(f.width(), 276.0));
        p.rect_filled(kasten, 0.0, rgb(17, 23, 29));
        self.feld_update(ui, Rect::from_min_size(kasten.min + vec2(24.0, 24.0), vec2(kasten.width() - 48.0, 250.0)));
        let y = kasten.bottom() + 28.0;
        p.text(pos2(f.left(), y), Align2::LEFT_TOP, "Auf der Karte", fett(18.0), TEXT);
        for (i, a) in Art::ALLE.into_iter().enumerate() {
            let zy = y + 38.0 + i as f32 * 30.0;
            p.text(pos2(f.left(), zy), Align2::LEFT_TOP, a.name(), norm(15.0), LEISE);
            let (t, c) = match self.stand.karte.as_ref().map(|k| &k.programme[a as usize]) {
                None => ("keine Karte".to_string(), LEISE),
                Some(None) => ("keine Datei".into(), LEISE),
                Some(Some(Err(e))) if e == karte::UNLESBAR => (e.clone(), ROT),
                Some(Some(Err(_))) => ("Datei kaputt, leg sie neu drauf".into(), GELB),
                Some(Some(Ok(v))) => (if v.version.is_empty() { format!("vorhanden, {}", groesse(v.bytes as u64)) } else { format!("{}, {}", v.version, groesse(v.bytes as u64)) }, TEXT),
            };
            p.text(pos2(f.left() + 130.0, zy), Align2::LEFT_TOP, t, norm(15.0), c);
        }
        if let Datei::Liegt(_, Some(n)) = &self.datei {
            absatz(&p, pos2(f.left(), y + 142.0), &format!("Die alte Version liegt als {n} daneben."), 14.0, LEISE, 360.0);
        }
        self.changelog(ui, Rect::from_min_max(pos2(f.left() + 408.0, y), pos2(f.right(), r.bottom())));
    }

    /// Was ist neu? Alle Versionen des gewählten Programms, die neueste oben
    fn changelog(&self, ui: &mut Ui, f: Rect) {
        let da = self.stand.karte.as_ref().and_then(|k| k.programme[self.art as usize].as_ref()).and_then(|a| a.as_ref().ok()).map(|a| pruefen::zahlen(&a.version)).filter(|v| !v.is_empty());
        ui.painter().text(f.min, Align2::LEFT_TOP, format!("Neu in {}", self.art.name()), fett(18.0), TEXT);
        let mut kind = ui.new_child(egui::UiBuilder::new().max_rect(Rect::from_min_max(f.min + vec2(0.0, 38.0), f.max)));
        egui::ScrollArea::vertical().auto_shrink(false).id_salt(("neues", self.art as usize)).show(&mut kind, |ui| {
            ui.spacing_mut().item_spacing.y = 0.0;
            let w = ui.available_width() - 18.0;
            for a in self.neues.iter().filter(|a| a.art == self.art) {
                let texte: Vec<_> = a.punkte.iter().map(|t| ui.painter().layout(t.clone(), norm(14.0), TEXT, w - 16.0)).collect();
                let h = 26.0 + texte.iter().map(|g| g.size().y + 5.0).sum::<f32>() + 14.0;
                let (r, _) = ui.allocate_exact_size(vec2(w, h), Sense::hover());
                let p = ui.painter();
                let v = pruefen::zahlen(&a.version);
                let (marke, farbe) = match &da {
                    Some(d) if *d == v => ("auf der Karte", LEISE),
                    Some(d) if v > *d => ("neu für dich", GRUEN),
                    _ => ("", LEISE),
                };
                let mut x = r.left();
                if !a.version.is_empty() {
                    x = p.text(r.min, Align2::LEFT_TOP, &a.version, fett(15.0), TEXT).right() + 12.0;
                }
                x = p.text(pos2(x, r.top() + 2.0), Align2::LEFT_TOP, &a.datum, norm(13.0), LEISE).right() + 12.0;
                p.text(pos2(x, r.top() + 2.0), Align2::LEFT_TOP, marke, norm(13.0), farbe);
                let mut y = r.top() + 26.0;
                for g in texte {
                    p.rect_filled(Rect::from_min_size(pos2(r.left(), y + 7.0), Vec2::splat(6.0)), 0.0, if farbe == GRUEN { GRUEN } else { LEISE });
                    let hoch = g.size().y;
                    p.galley(pos2(r.left() + 16.0, y), g, TEXT);
                    y += hoch + 5.0;
                }
            }
        });
    }

    fn backups(&mut self, ui: &mut Ui, r: Rect) {
        let b = r.width().min(1040.0);
        let f = Rect::from_min_size(pos2(r.center().x - b / 2.0 + 28.0, r.top() + 32.0), vec2(b - 56.0, r.height() - 32.0));
        let p = ui.painter().clone();
        p.text(f.min, Align2::LEFT_TOP, "Backups", fett(24.0), TEXT);
        let kb = knopf_breite(ui, "Ordner öffnen");
        if knopf(ui, Rect::from_min_size(pos2(f.right() - kb, f.top()), vec2(kb, 36.0)), "Ordner öffnen", false, true) {
            self.helfer.tu(Auftrag::Zeigen(self.ordner.backups.clone()));
        }
        let fb = knopf_breite(ui, "Kamera flashen (Beta)");
        if knopf(ui, Rect::from_min_size(pos2(f.right() - kb - 12.0 - fb, f.top()), vec2(fb, 36.0)), "Kamera flashen (Beta)", false, true) {
            self.seite = FLASHEN;
        }
        let hoert = self.stand.karte.as_ref().is_some_and(|k| k.hoert);
        if hoert || self.kamera_sichert {
            let t = "Backup machen (Beta)";
            let mb = knopf_breite(ui, t);
            if knopf(ui, Rect::from_min_size(pos2(f.right() - kb - 24.0 - fb - mb, f.top()), vec2(mb, 36.0)), t, true, self.laeuft.is_none()) {
                self.backup_machen();
            }
        }
        let (text, farbe) = if self.kamera_sichert {
            ("Deine Kamera sichert sich gerade selbst, das dauert ein bis zwei Minuten. Auf ihrem Display läuft ein Balken. Lass Kabel und Karte drin.", GELB)
        } else if hoert {
            ("Ein Backup enthält den ganzen Speicher deiner Kamera und passt nur zu ihr. Mit „Backup machen“ sichert sie sich auf die Karte, und die App holt es gleich an den PC. Gib Backups nicht weiter.", LEISE)
        } else {
            ("Ein Backup enthält den ganzen Speicher deiner Kamera und passt nur zu ihr. Neue machst du an der Kamera im Rettungsmenü mit „Backup auf Karte“. Gib Backups nicht weiter.", LEISE)
        };
        let h = absatz(&p, f.min + vec2(0.0, 42.0), text, 15.0, farbe, f.width().min(680.0));
        let da: HashSet<_> = self.stand.backups.iter().map(|b| b.summe).collect();
        let karte: Vec<_> = self.stand.karte.iter().flat_map(|k| k.backups.clone()).collect();
        let keine = self.stand.karte.is_none();
        let fehlen = self.stand.karte.as_ref().map_or(0, |k| k.fehlen);
        let (frei, gelesen, kommt) = (self.laeuft.is_none(), self.gelesen, self.kommt.is_some());
        let mut tun = None;
        let platz = Rect::from_min_max(f.min + vec2(0.0, 62.0 + h), pos2(f.right(), r.bottom()));
        let mut kind = ui.new_child(egui::UiBuilder::new().max_rect(platz));
        egui::ScrollArea::vertical().auto_shrink(false).show(&mut kind, |ui| {
            for (titel, l, leer) in [("Auf der Karte", &karte, if keine && !kommt { "Steck zuerst die Karte ein." } else if keine || fehlen > 0 { "Wird gelesen …" } else { "Auf der Karte ist kein Backup." }), ("An diesem PC", &self.stand.backups, "Noch keins.")] {
                let (k, _) = ui.allocate_exact_size(vec2(f.width(), 44.0), Sense::hover());
                let p = ui.painter().clone();
                let t = p.text(k.min + vec2(0.0, 10.0), Align2::LEFT_TOP, titel, fett(18.0), TEXT);
                if fehlen > 0 && titel == "Auf der Karte" {
                    let b = Rect::from_min_size(pos2(t.right() + 20.0, t.center().y - 4.0), vec2(240.0, 8.0));
                    ladebalken(ui, b, gelesen);
                    p.text(pos2(b.right() + 12.0, t.center().y), Align2::LEFT_CENTER, format!("noch {}", viele(fehlen, "Backup", "Backups")), norm(13.0), LEISE);
                }
                if l.is_empty() {
                    let (k, _) = ui.allocate_exact_size(vec2(f.width(), 40.0), Sense::hover());
                    p.text(k.min, Align2::LEFT_TOP, leer, norm(15.0), LEISE);
                }
                for b in l {
                    let (k, _) = ui.allocate_exact_size(vec2(f.width(), 62.0), Sense::hover());
                    p.rect_filled(Rect::from_min_size(k.left_bottom() - vec2(0.0, 1.0), vec2(k.width(), 1.0)), 0.0, LINIE);
                    p.text(k.min + vec2(0.0, 9.0), Align2::LEFT_TOP, &b.name, fett(15.0), TEXT);
                    let (t, c) = match b.inhalt {
                        "" => ("Nicht vollständig oder beschädigt", ROT),
                        "Original" => ("Original-Firmware", LEISE),
                        "PixelOS" => ("PixelOS", LEISE),
                        _ => ("Unbekannter Inhalt", LEISE),
                    };
                    p.text(k.min + vec2(0.0, 32.0), Align2::LEFT_TOP, format!("{t}, {}", wann(b.zeit)), norm(14.0), c);
                    if titel == "Auf der Karte" {
                        let fertig = da.contains(&b.summe);
                        let t = if fertig { "Schon am PC" } else { "Sichern" };
                        let kb = knopf_breite(ui, t);
                        if knopf(ui, Rect::from_min_size(pos2(k.right() - kb, k.top() + 12.0), vec2(kb, 36.0)), t, false, frei && !fertig && !b.inhalt.is_empty()) {
                            tun = Some(b.ort.clone());
                        }
                    }
                }
                ui.add_space(20.0);
            }
        });
        if let Some(o) = tun {
            self.sichern(vec![o]);
        }
    }

    // ---------- Optionen und Version ----------

    fn optionen(&mut self, ui: &mut Ui, r: Rect) {
        let b = r.width().min(1100.0);
        let f = Rect::from_min_size(pos2(r.center().x - b / 2.0 + 28.0, r.top() + 28.0), vec2(b - 56.0, r.height() - 28.0));
        let rechts_b = (f.width() * 0.36).max(300.0);
        let links = Rect::from_min_size(f.min, vec2(f.width() - rechts_b - 48.0, f.height()));
        let p = ui.painter().clone();
        p.text(links.min, Align2::LEFT_TOP, "Optionen", fett(24.0), TEXT);
        let mut y = links.top() + 52.0;
        let linie = |y: f32| p.rect_filled(Rect::from_min_size(pos2(links.left(), y), vec2(links.width(), 1.0)), 0.0, LINIE);
        for (w, titel, ort, eigen) in [(Wofuer::Bilder, "Ordner für Fotos und Videos", self.ordner.bilder.clone(), self.opt.bilder.is_some()), (Wofuer::Backups, "Ordner für Backups", self.ordner.backups.clone(), self.opt.backups.is_some())] {
            p.text(pos2(links.left(), y + 8.0), Align2::LEFT_TOP, titel, fett(15.0), TEXT);
            zeile(&p, pos2(links.left(), y + 30.0), kurz(&ort), norm(14.0), LEISE, links.width());
            let frei = self.laeuft.is_none() && self.dialog.is_none();
            let l = [("Ändern", false, frei), ("Öffnen", false, true), ("Zurücksetzen", false, frei)];
            let mut kind = ui.new_child(egui::UiBuilder::new().max_rect(links).id_salt(titel));
            match knoepfe(&mut kind, pos2(links.left(), y + 60.0), links.width(), &l[..if eigen { 3 } else { 2 }]) {
                Some(0) => self.waehlen(ui.ctx(), w),
                Some(1) => {
                    let _ = std::fs::create_dir_all(&ort);
                    self.helfer.tu(Auftrag::Zeigen(ort));
                }
                Some(_) => self.ordner_setzen(w, None),
                None => {}
            }
            y += 116.0;
            linie(y);
            y += 6.0;
        }
        let z = |y: f32| Rect::from_min_size(pos2(links.left(), y), vec2(links.width(), 58.0));
        if schalter(ui, z(y), "Neue Aufnahmen gleich holen", "Sobald die Karte steckt, ohne Klick", self.opt.gleich_holen) {
            self.opt.gleich_holen = !self.opt.gleich_holen;
            self.geholt_von = None;
            self.merken();
        }
        linie(y + 62.0);
        y += 68.0;
        if schalter(ui, z(y), "Claude beschäftigt sich", "Kaffee, Katze, Flieger. Aus: Er steht nur da und schläft irgendwann", self.opt.lebhaft) {
            self.opt.lebhaft = !self.opt.lebhaft;
            self.welt.lebhaft = self.opt.lebhaft;
            self.merken();
        }
        y += 68.0;
        linie(y - 6.0);
        if schalter(ui, z(y), "Anleitung nach dem Kopieren", "Zeigt gleich, wie das Update auf die Kamera kommt", self.opt.anleitung) {
            self.opt.anleitung = !self.opt.anleitung;
            self.merken();
        }
        y += 68.0;
        linie(y - 6.0);
        if schalter(ui, z(y), "Updates von GitHub holen", "Beim Start. Auf die Kamera kommen sie erst mit deinem Klick", self.opt.online) {
            self.opt.online = !self.opt.online;
            self.merken();
            if self.opt.online {
                self.helfer.online(false);
            }
        }

        // Version
        let k = Rect::from_min_size(pos2(f.right() - rechts_b, f.top()), vec2(rechts_b, 520.0f32.min(f.height() - 20.0)));
        p.rect_filled(k, 0.0, rgb(17, 23, 29));
        let (x, w) = (k.left() + 24.0, rechts_b - 48.0);
        let mut y = k.top() + 24.0;
        pixel(&p, pos2(x, y), "PixelOS", 4.0, GRUEN);
        y += 42.0;
        p.text(pos2(x, y), Align2::LEFT_TOP, concat!("Companion ", env!("CARGO_PKG_VERSION")), fett(18.0), TEXT);
        rechts(&p, pos2(x + w, y + 3.0), bau(), norm(14.0), LEISE);
        y += 40.0;
        let auf = |a: Art| match self.stand.karte.as_ref().map(|k| &k.programme[a as usize]) {
            None => ("keine Karte".to_string(), LEISE),
            Some(None) => ("keine Datei".into(), LEISE),
            Some(Some(Err(_))) => ("Datei kaputt".into(), GELB),
            Some(Some(Ok(v))) if v.version.is_empty() => ("vorhanden".into(), TEXT),
            Some(Some(Ok(v))) => (v.version.clone(), TEXT),
        };
        p.text(pos2(x, y), Align2::LEFT_TOP, "Auf der Karte", fett(15.0), TEXT);
        y += 26.0;
        for a in Art::ALLE {
            let (t, c) = auf(a);
            p.text(pos2(x, y), Align2::LEFT_TOP, a.name(), norm(14.0), LEISE);
            rechts(&p, pos2(x + w, y), t, norm(14.0), c);
            y += 24.0;
        }
        for (titel, text) in [
            ("Gemacht von", "Palexi-Debug und Claude"),
            ("Danke an", "matu6968 für das SDK und apxtool, damit fing alles an. Dazu egui, Rust und Noto Sans."),
            ("Was ist eine .APX?", "Ein Programm für die Kamera, so wie .exe unter Windows. Das Format kommt aus dem SDK."),
        ] {
            y += 14.0;
            p.text(pos2(x, y), Align2::LEFT_TOP, titel, fett(15.0), TEXT);
            y += 24.0;
            y += absatz(&p, pos2(x, y), text, 14.0, LEISE, w);
        }
        let lb = knopf_breite(ui, "Lizenzen");
        self.lizenzen |= knopf(ui, Rect::from_min_size(pos2(x, y + 14.0), vec2(lb, 32.0)), "Lizenzen", false, true);
    }

    fn meldung_zeigen(&mut self, ui: &Ui, r: Rect) {
        let Some((t, gut, seit)) = &self.meldung else { return };
        let dauer = Duration::from_secs(if *gut { 5 } else { 12 });
        if seit.elapsed() > dauer {
            self.meldung = None;
            return;
        }
        let p = ui.ctx().layer_painter(egui::LayerId::new(egui::Order::Foreground, egui::Id::unique("meldung")));
        let g = p.layout(t.clone(), fett(15.0), GRUND, r.width().min(640.0) - 80.0);
        let k = Rect::from_center_size(pos2(r.center().x, r.top() + 30.0 + g.size().y / 2.0), g.size() + vec2(36.0, 22.0));
        p.rect_filled(k, 0.0, if *gut { TEXT } else { ROT });
        p.galley(k.min + vec2(18.0, 11.0), g, GRUND);
        ui.ctx().request_repaint_after(dauer - seit.elapsed().min(dauer));
    }
}

impl eframe::App for App {
    fn ui(&mut self, ui: &mut Ui, _: &mut eframe::Frame) {
        let ctx = ui.ctx().clone();
        self.zuhoeren(&ctx);
        self.flash.zuhoeren();
        if ctx.input(|i| i.pointer.delta() != Vec2::ZERO || i.pointer.any_down() || i.events.iter().any(|e| matches!(e, egui::Event::Key { .. }))) {
            self.welt.wach();
        }
        if ctx.input(|i| i.viewport().close_requested()) && (self.laeuft.is_some() || self.flash.schreibt()) {
            ctx.send_viewport_cmd(egui::ViewportCommand::CancelClose);
            self.sag(if self.flash.schreibt() { "Ich schreibe noch auf die Kamera. Das Fenster muss offen bleiben." } else { "Ich kopiere noch. Gleich kannst du das Fenster schließen." }, false);
        }
        let alles = ctx.content_rect();
        ui.painter().rect_filled(alles, 0.0, GRUND);
        let r = Rect::from_min_max(alles.min + vec2(0.0, KOPF), alles.max);
        self.kopf(ui, Rect::from_min_size(alles.min, vec2(alles.width(), KOPF)));
        match self.seite {
            0 => self.start(ui, r),
            1 => self.fotos(ui, r),
            2 => self.update(ui, r),
            3 => self.backups(ui, r),
            FLASHEN => match self.flash.zeigen(ui, r, &self.stand.backups, &self.ordner.backups, self.laeuft.is_none()) {
                Wunsch::Zurueck => self.seite = 3,
                Wunsch::PaketWaehlen => self.waehlen(&ctx, Wofuer::Paket),
                Wunsch::Nichts => {}
            },
            _ => self.optionen(ui, r),
        }
        self.meldung_zeigen(ui, r);
        let ort = self.stand.karte.as_ref().map(|k| k.ort.clone()).filter(|_| self.laeuft.is_none());
        let lage = match (&self.stand.karte, &self.anleitung) {
            (Some(k), Some(a)) => Lage { steckt: ort.is_some(), hoert: k.hoert, selbst: self.selbst(a.art), rettung: k.rettung },
            _ => Lage::default(),
        };
        match (self.anleitung.as_mut().map(|a| a.zeigen(&ctx, lage)), ort) {
            (Some(Tun::Schliessen), _) => self.anleitung = None,
            (Some(Tun::Auswerfen), Some(ort)) => self.helfer.tu(Auftrag::Auswerfen(ort)),
            (Some(Tun::Rettung), Some(ort)) => self.helfer.tu(Auftrag::Rettung(ort)),
            (Some(Tun::Update), Some(ort)) => {
                let art = self.anleitung.as_ref().map_or(self.art, |a| a.art);
                (self.laeuft, self.kamera_installiert) = (Some(Arbeit::Tippen), true);
                self.welt.anfangen(Arbeit::Tippen, Vec::new());
                self.helfer.tu(Auftrag::Update(ort, art));
            }
            _ => {}
        }
        if self.lizenzen && crate::lizenzen::zeigen(&ctx) {
            self.lizenzen = false;
        }
        #[cfg(debug_assertions)]
        self.vorfuehren(&ctx);
    }

    /// Nur beim Entwickeln: nachgemachte Maus
    #[cfg(debug_assertions)]
    fn raw_input_hook(&mut self, _: &egui::Context, roh: &mut egui::RawInput) {
        for (x, y, taste) in self.maus.drain(..) {
            let pos = pos2(x, y);
            roh.events.push(egui::Event::PointerMoved(pos));
            if let Some(pressed) = taste {
                roh.events.push(egui::Event::PointerButton { pos, button: egui::PointerButton::Primary, pressed, modifiers: Default::default() });
            }
        }
    }

    fn clear_color(&self, _: &egui::Visuals) -> [f32; 4] {
        GRUND.to_normalized_gamma_f32()
    }
}

/// Nur beim Entwickeln: PIXELOS_TEST="1.5 seite 1;3 holen;4 bild /tmp/a.png;5 ende" steuert die App von selbst.
#[cfg(debug_assertions)]
impl App {
    fn vorfuehren(&mut self, ctx: &egui::Context) {
        use std::sync::OnceLock;
        static PLAN: OnceLock<(Instant, Vec<(f32, String)>)> = OnceLock::new();
        static NAECHSTER: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
        let (start, plan) = PLAN.get_or_init(|| {
            let t = std::env::var("PIXELOS_TEST").unwrap_or_default();
            (Instant::now(), t.split(';').filter_map(|s| s.trim().split_once(' ').and_then(|(z, b)| Some((z.parse().ok()?, b.to_string())))).collect())
        });
        let i = NAECHSTER.load(std::sync::atomic::Ordering::Relaxed);
        let Some((z, b)) = plan.get(i) else { return };
        ctx.request_repaint_after(Duration::from_millis(30));
        if start.elapsed().as_secs_f32() < *z {
            return;
        }
        NAECHSTER.store(i + 1, std::sync::atomic::Ordering::Relaxed);
        let (was, wert) = b.split_once(' ').unwrap_or((b, ""));
        match was {
            "lizenzen" => self.lizenzen = true,
            "seite" => self.seite = wert.parse().unwrap_or(0),
            "holen" => self.holen(self.neue().map(|a| a.ort().into()).collect()),
            "wahl" => self.wahl = self.neue().take(wert.parse().unwrap_or(1)).map(|a| a.ort().into()).collect(),
            "ansehen" => {
                if let Some(o) = self.stand.aufnahmen.get(wert.parse().unwrap_or(0)).map(|a| a.ort().to_path_buf()) {
                    self.ansehen(&o);
                }
            }
            "datei" => self.helfer.tu(Auftrag::Pruefen(wert.into())),
            "art" => {
                self.art = Art::ALLE[wert.parse().unwrap_or(0) % 3];
                self.datei = Datei::Keine;
                self.vorschlagen();
            }
            "installieren" => self.installieren(),
            // "maus x y" bewegt, "maus x y ab" drückt, "maus x y auf" lässt los; ohne Zahlen: dorthin, wo Claude steht
            "auswerfen" => {
                if let Some(k) = &self.stand.karte {
                    self.helfer.tu(Auftrag::Auswerfen(k.ort.clone()));
                }
            }
            "maus" => {
                let t: Vec<&str> = wert.split(' ').collect();
                let (x, y) = (t[0].parse().unwrap_or(self.claude_ort.x), t.get(1).and_then(|y| y.parse().ok()).unwrap_or(self.claude_ort.y));
                self.maus.push((x, y, t.last().and_then(|t| match *t { "ab" => Some(true), "auf" => Some(false), _ => None })));
            }
            "backup" => self.backup_machen(),
            "suchen" => self.helfer.tu(Auftrag::Suchen),
            "online" => self.helfer.online(true),
            "anleitung" => self.anleitung = Some(Anleitung::neu(ctx, self.art, wert.parse().unwrap_or(0))),
            "aktualisiert" => {
                if let Some(a) = &mut self.anleitung {
                    a.aktualisiert(if wert.is_empty() { Err(auftrag::Panne { text: "Deine Recovery kann das noch nicht, erst ab „Update 10“. Mach diesmal an der Kamera weiter.".into(), im_menue: true }) } else { Ok(wert.into()) });
                }
            }
            "sichern" => self.sichern(self.offene_backups()),
            "bild" => {
                let o = wert.to_string();
                ctx.request_screenshot(move |b| {
                    let d: Vec<u8> = b.pixels().iter().flat_map(|p| [p.r(), p.g(), p.b()]).collect();
                    if let Some(i) = image::RgbImage::from_raw(b.width() as u32, b.height() as u32, d) {
                        let _ = i.save(&o);
                    }
                });
            }
            "groesse" => {
                if let Some((w, h)) = wert.split_once('x') {
                    ctx.send_viewport_cmd(egui::ViewportCommand::InnerSize(vec2(w.parse().unwrap_or(1280.0), h.parse().unwrap_or(800.0))));
                }
            }
            "ende" => ctx.send_viewport_cmd(egui::ViewportCommand::Close),
            _ => {}
        }
    }
}
