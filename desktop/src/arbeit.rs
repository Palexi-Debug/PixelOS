//! Alles Langsame läuft hier im Hintergrund: Karte beobachten, kopieren, Vorschaubilder laden.
use crate::auftrag::{self, Danach, Panne, Wort};
use crate::karte::{self, Aufnahme, Gesteckt, Karte, Ordner, Sicherung};
use crate::pruefen::{self, Apx, Art, Erg};
use crate::welt::Mini;
use eframe::egui::Context;
use std::path::{Path, PathBuf};
use std::sync::mpsc::{Receiver, RecvTimeoutError, Sender, TryRecvError, channel};
use std::sync::{Arc, Condvar, Mutex};
use std::time::{Duration, Instant};

pub enum Auftrag {
    /// Welche Karte gemeint ist, wenn mehrere stecken
    Waehlen(PathBuf),
    Holen(Vec<PathBuf>),
    /// Noch einmal nachsehen, ob neben der App neue Dateien liegen
    Suchen,
    /// GitHub hat geantwortet. Wahr: Der Nutzer hat selbst gesucht
    Online(Erg<(String, bool)>, bool),
    Pruefen(PathBuf),
    Installieren(PathBuf, Vec<u8>),
    Sichern(Vec<PathBuf>),
    Auswerfen(PathBuf),
    /// Die Kamera soll von selbst ins Rettungsmenü gehen
    Rettung(PathBuf),
    /// Die Kamera soll das Update einspielen, das auf ihrer Karte liegt
    Update(PathBuf, Art),
    /// Die Kamera soll ein Backup machen, danach kommt es an den PC
    Backup(PathBuf),
    /// Gerät einer Karte, die steckt, aber vom System nicht geöffnet wurde
    Oeffnen(String),
    Zeigen(PathBuf),
    Ordner(Ordner),
}

#[derive(Default)]
pub struct Stand {
    pub karten: Vec<(PathBuf, String)>,
    pub karte: Option<Karte>,
    pub aufnahmen: Vec<Aufnahme>,
    pub backups: Vec<Sicherung>,
    /// Steckt, ist aber zu: Gerät und Name
    pub zu: Option<(String, String)>,
}

pub enum Meldung {
    /// Diese Karte ist da, das Öffnen und Lesen dauert an der Kamera ein paar Sekunden
    Gefunden(String),
    Stand(Box<Stand>),
    /// Backups der Karte, soweit gelesen, und wie viele noch fehlen
    Backups(PathBuf, Vec<Sicherung>, usize),
    Schritt(usize, usize),
    /// So viel ist gelesen, 0 bis 1: erst die Karte, danach die Backups
    Gelesen(f32),
    /// Anzahl der geholten Dateien und der erste Fehler
    Geholt(usize, Option<String>),
    Geprueft(String, Erg<(Apx, Vec<u8>)>),
    Installiert(Erg<(Apx, Option<String>)>),
    Gesichert(Erg<usize>),
    Ausgeworfen(Erg<()>),
    Rettung(Erg<()>),
    /// Version, die jetzt auf der Kamera ist
    Aktualisiert(Art, Result<String, Panne>),
    /// Die Kamera ist fertig, jetzt wird ihr Backup geholt
    BackupDa,
    /// Name der Datei am PC
    Backup(Erg<String>),
    Fehler(String),
    /// Kamera war kurz weg und gleich wieder da
    Wackelt,
    /// Neuestes PixelOS, das neben der App liegt
    /// und ob es der offizielle Bau von GitHub ist
    Liegt(Apx, Vec<u8>, bool),
    /// Was in welcher Version neu ist
    Neues(Vec<crate::neues::Ausgabe>),
    Gesucht,
    Online(Erg<(String, bool)>, bool),
}

pub struct Helfer {
    auftrag: Sender<Auftrag>,
    pub meldung: Receiver<Meldung>,
}

impl Helfer {
    pub fn neu(ctx: Context, ordner: Ordner) -> Helfer {
        let (auftrag, hier) = channel();
        let (dort, meldung) = channel();
        std::thread::spawn(move || {
            let sag = |m| {
                let ok = dort.send(m).is_ok();
                ctx.request_repaint();
                ok
            };
            arbeiten(&hier, &sag, ordner);
        });
        Helfer { auftrag, meldung }
    }
    pub fn tu(&self, a: Auftrag) {
        let _ = self.auftrag.send(a);
    }
    /// Schaut bei GitHub nach. Eigener Faden: Langsames Internet hält die Kamera nicht auf.
    pub fn online(&self, selbst: bool) {
        let auftrag = self.auftrag.clone();
        std::thread::spawn(move || auftrag.send(Auftrag::Online(crate::github::holen(), selbst)));
    }
}

/// Öffnet die Kamera von selbst, aber nur einmal je Anstecken: Nach dem Auswerfen bleibt sie zu.
#[derive(Default)]
struct Oeffner {
    versuche: Vec<(String, u8)>,
}
const VERSUCHE: u8 = 3;

impl Oeffner {
    /// Ergebnis: hat etwas geöffnet, und die Fehlermeldung nach dem letzten Versuch
    fn schritt(&mut self, da: &[Gesteckt], oeffnen: &dyn Fn(&str) -> Erg<()>) -> (bool, Option<String>) {
        self.versuche.retain(|v| da.iter().any(|g| g.id == v.0));
        let (mut auf, mut fehler) = (false, None);
        for g in da {
            let i = self.versuche.iter().position(|v| v.0 == g.id).unwrap_or_else(|| {
                self.versuche.push((g.id.clone(), 0));
                self.versuche.len() - 1
            });
            let n = &mut self.versuche[i].1;
            if g.offen {
                *n = VERSUCHE;
            } else if g.kamera && *n < VERSUCHE {
                *n += 1;
                match oeffnen(&g.geraet) {
                    Ok(()) => (auf, *n) = (true, VERSUCHE),
                    Err(e) if *n == VERSUCHE => fehler = Some(e),
                    Err(_) => {}
                }
            }
        }
        (auf, fehler)
    }
}

/// Merkt, wenn die Kamera kurz weg und gleich wieder da ist. So schnell geht das nur mit einem Wackelkontakt.
#[derive(Default)]
struct Wackel(Option<(String, Instant)>);
const KURZ_WEG: Duration = Duration::from_secs(3);

impl Wackel {
    fn schritt(&mut self, da: &[Gesteckt], jetzt: Instant) -> bool {
        let Some(g) = da.iter().find(|g| g.kamera) else { return false };
        let ja = self.0.as_ref().is_some_and(|(id, t)| *id != g.id && jetzt.duration_since(*t) <= KURZ_WEG);
        // Ausgeworfen zählt nicht: Da darf man das Kabel ziehen
        self.0 = g.offen.then(|| (g.id.clone(), jetzt)).or_else(|| self.0.take().filter(|(id, _)| *id != g.id && !ja));
        ja
    }
}

fn kamera_id(da: &[Gesteckt]) -> Option<String> {
    da.iter().find(|g| g.kamera).map(|g| g.id.clone())
}

/// Sucht das neueste gültige PixelOS in diesen Ordnern
fn neuestes(orte: &[PathBuf], art: pruefen::Art) -> Option<(Apx, Vec<u8>)> {
    let anfang = art.datei().trim_end_matches(".APX");
    let passt = |p: &PathBuf| {
        let n = p.file_name().unwrap_or_default().to_string_lossy().to_uppercase();
        n.starts_with(anfang) && n.ends_with(".APX") && p.metadata().is_ok_and(|m| m.is_file() && m.len() < 1 << 20)
    };
    let dateien = orte.iter().flat_map(|o| std::fs::read_dir(o).into_iter().flatten().flatten()).map(|e| e.path()).filter(passt);
    let gut = dateien.filter_map(|p| std::fs::read(p).ok()).filter_map(|d| Some((pruefen::apx(&d).ok()?, d)));
    gut.filter(|(a, _)| a.art == art && !a.version.is_empty()).max_by_key(|(a, _)| pruefen::zahlen(&a.version))
}

/// Nach dem Auftrag zum Update: Das Rettungsmenü schreibt, dann startet PixelOS und gibt die Karte zurück. Bis dahin ist keine Karte da.
fn warten_auf_update(vorher: Option<&str>) -> Danach {
    let ende = Instant::now() + Duration::from_secs(180);
    let (mut da, mut menue) = (Instant::now(), false);
    while Instant::now() < ende && da.elapsed() < WEG {
        std::thread::sleep(Duration::from_millis(500));
        if karte::am_kabel() {
            da = Instant::now();
        }
        menue = karte::im_rettungsmenue();
        let Some(g) = karte::gesteckt().into_iter().find(|g| g.kamera && Some(g.id.as_str()) != vorher) else { continue };
        if !g.offen {
            let _ = karte::oeffnen(&g.geraet);
        }
        if let Some(o) = karte::ort_von(&g.geraet) {
            return if menue { Danach::KarteImMenue(o) } else { Danach::Karte(o) };
        }
    }
    if menue { Danach::Rettungsmenue } else { Danach::Nichts }
}

/// Meldet den Fortschritt nur, wenn sich am Balken etwas ändert
fn melder<'a>(sag: &'a dyn Fn(Meldung) -> bool) -> impl FnMut(f32) + 'a {
    let mut zuletzt = -1.0;
    move |q| {
        if q - zuletzt >= 0.01 || q >= 1.0 && zuletzt < 1.0 {
            zuletzt = q;
            sag(Meldung::Gelesen(q));
        }
    }
}

/// Nach dem Auswerfen: Kommt die Karte der Kamera zurück, oder ist sie im Rettungsmenü?
/// Hängt sie so lange nicht am Kabel, kommt sie auch nicht mehr
const WEG: Duration = Duration::from_secs(20);

fn warten(vorher: Option<&str>, dauer: u64) -> Danach {
    let ende = Instant::now() + Duration::from_secs(dauer);
    let mut da = Instant::now();
    while Instant::now() < ende {
        std::thread::sleep(Duration::from_millis(500));
        if karte::am_kabel() {
            da = Instant::now();
        } else if da.elapsed() > WEG {
            break;
        }
        if karte::im_rettungsmenue() {
            return Danach::Rettungsmenue;
        }
        if let Some(g) = karte::gesteckt().into_iter().find(|g| g.kamera && Some(g.id.as_str()) != vorher) {
            if !g.offen {
                let _ = karte::oeffnen(&g.geraet);
            }
            if let Some(o) = karte::ort_von(&g.geraet) {
                return Danach::Karte(o);
            }
        }
    }
    Danach::Nichts
}

/// Gleich nach dem Anstecken fehlen dem System noch Angaben, darum eine Weile nachsehen
const NACHSEHEN: Duration = Duration::from_secs(10);

fn arbeiten(hier: &Receiver<Auftrag>, sag: &dyn Fn(Meldung) -> bool, mut ziel: Ordner) {
    let (mut wunsch, mut zuletzt, mut alt) = (PathBuf::new(), PathBuf::new(), None);
    let (mut oeffner, mut da, mut spur, mut seit) = (Oeffner::default(), Vec::new(), String::new(), Instant::now());
    let (mut gelesen, mut offen): (Vec<(karte::Datei, Sicherung)>, Vec<karte::Datei>) = Default::default();
    let mut wackel = Wackel::default();
    let neben: Vec<PathBuf> = crate::optionen::neben();
    let suchen = || {
        sag(Meldung::Neues(crate::neues::laden(&neben.iter().rev().cloned().collect::<Vec<_>>())));
        for (a, d) in pruefen::Art::ALLE.into_iter().filter_map(|art| neuestes(&neben, art)) {
            let amtlich = crate::github::von_dort(a.art, &d);
            sag(Meldung::Liegt(a, d, amtlich));
        }
    };
    suchen();
    loop {
        let ordner = &ziel;
        let neu = karte::spur();
        if neu != spur {
            (spur, seit) = (neu, Instant::now());
            // Es kann eine andere Karte sein, deren Backups genauso heißen: neu lesen
            gelesen.clear();
            alt = None;
        }
        if seit.elapsed() < NACHSEHEN {
            da = karte::gesteckt();
            let (auf, fehler) = oeffner.schritt(&da, &|g| {
                sag(Meldung::Gefunden(da.iter().find(|d| d.geraet == g).map_or(String::new(), |d| d.name.clone())));
                karte::oeffnen(g)
            });
            if auf {
                da = karte::gesteckt();
            }
            if let Some(e) = fehler {
                sag(Meldung::Fehler(e));
            }
        }
        // Das Rettungsmenü holt sich die Karte für seine Arbeit kurz zurück
        if wackel.schritt(&da, Instant::now()) && !karte::im_rettungsmenue() {
            sag(Meldung::Wackelt);
        }
        let zu = da.iter().find(|g| !g.offen).map(|g| (g.geraet.clone(), g.name.clone()));
        // Karte und Beobachten laufen nie gleichzeitig mit dem Kopieren
        let mut karten = karte::karten();
        karten.sort_by_key(|k| k.1); // eine Karte von der Kamera geht vor einer leeren
        let i = karten.iter().position(|k| k.0.ort == wunsch).unwrap_or(0);
        let jetzt = karten.get(i);
        let kennung = |p: &Path| karte::kennung(p);
        let neu = Some((
            karten.iter().map(|k| (k.0.ort.clone(), k.1)).collect::<Vec<_>>(),
            jetzt.map(|k| (k.0.ort.clone(), kennung(&k.0.ort))),
            kennung(&ordner.bilder),
            kennung(&ordner.backups),
            zu.clone(),
        ));
        if neu != alt {
            if let Some(k) = jetzt.filter(|k| k.0.ort != zuletzt) {
                sag(Meldung::Gefunden(k.0.name.clone()));
            }
            zuletzt = jetzt.map_or(PathBuf::new(), |k| k.0.ort.clone());
            alt = neu;
            let liste = jetzt.map_or(Vec::new(), |k| karte::backup_dateien(&k.0.ort));
            gelesen.retain(|g| liste.contains(&g.0));
            offen = liste.into_iter().filter(|d| !gelesen.iter().any(|g| g.0 == *d)).collect();
            let rettung = karte::im_rettungsmenue();
            let stand = Stand {
                karten: karten.iter().map(|k| (k.0.ort.clone(), k.0.name.clone())).collect(),
                karte: jetzt.map(|k| Karte { backups: gelesen.iter().map(|g| g.1.clone()).collect(), fehlen: offen.len(), hoert: !rettung && auftrag::version(&k.0.ort).is_some() && karte::in_kamera(&k.0.ort, &da), system: auftrag::version(&k.0.ort).filter(|_| !rettung && karte::in_kamera(&k.0.ort, &da)).unwrap_or_default(), rettung: rettung && karte::in_kamera(&k.0.ort, &da), ..karte::lesen(&k.0, k.1, &mut melder(sag)) }),
                aufnahmen: karte::aufnahmen(jetzt.map(|k| k.0.ort.as_path()), ordner),
                backups: karte::backups_pc(ordner),
                zu,
            };
            if !sag(Meldung::Stand(Box::new(stand))) {
                return;
            }
        }
        // Aufträge gehen vor, dazwischen ein Backup nach dem anderen lesen
        let auftrag = match (hier.try_recv(), jetzt) {
            (Ok(a), _) => a,
            (Err(TryRecvError::Disconnected), _) => return,
            (_, Some(k)) if !offen.is_empty() => {
                let d = offen.remove(0);
                // Alle Backups zusammen sind ein Balken
                let groesse = |l: &mut dyn Iterator<Item = &karte::Datei>| l.map(|d| d.2).sum::<u64>();
                let mut da = groesse(&mut gelesen.iter().map(|g| &g.0));
                let alle = da + d.2 + groesse(&mut offen.iter());
                let mut melde = melder(sag);
                let s = karte::sicherung(d.clone(), &mut |n| {
                    da += n;
                    melde(da as f32 / alle.max(1) as f32);
                });
                gelesen.push((d, s));
                gelesen.sort_by(|a, b| a.0.cmp(&b.0));
                sag(Meldung::Backups(k.0.ort.clone(), gelesen.iter().map(|g| g.1.clone()).collect(), offen.len()));
                continue;
            }
            _ => match hier.recv_timeout(Duration::from_millis(1500)) {
                Ok(a) => a,
                Err(RecvTimeoutError::Timeout) => continue,
                Err(RecvTimeoutError::Disconnected) => return,
            },
        };
        match auftrag {
            Auftrag::Waehlen(p) => wunsch = p,
            Auftrag::Ordner(o) => (ziel, alt) = (o, None),
            Auftrag::Holen(l) => {
                let (mut gut, mut fehler) = (0, None);
                for (i, p) in l.iter().enumerate() {
                    match karte::holen(p, ordner) {
                        Ok(_) => gut += 1,
                        Err(e) => {
                            fehler.get_or_insert(e);
                            if !p.exists() {
                                break; // Karte gezogen
                            }
                        }
                    }
                    sag(Meldung::Schritt(i + 1, l.len()));
                }
                sag(Meldung::Geholt(gut, fehler));
            }
            Auftrag::Pruefen(p) => {
                let name = p.file_name().unwrap_or_default().to_string_lossy().into_owned();
                let erg = match std::fs::metadata(&p) {
                    Ok(m) if m.len() > 8 << 20 => Err("Die Datei ist zu groß.".to_string()),
                    Err(e) => Err(e.to_string()),
                    Ok(_) => std::fs::read(&p).map_err(|e| e.to_string()).and_then(|d| Ok((pruefen::apx(&d)?, d))),
                };
                sag(Meldung::Geprueft(name, erg));
            }
            Auftrag::Installieren(k, d) => {
                let vorher = kamera_id(&karte::gesteckt());
                let mut erg = pruefen::apx(&d).and_then(|a| Ok((a, karte::installieren(&k, &d)?)));
                if vorher.is_some() && vorher != kamera_id(&karte::gesteckt()) {
                    erg = Err("Die Verbindung zur Kamera war kurz weg, die Datei ist vielleicht nicht ganz drauf. Lass das Kabel ruhig liegen und versuch es noch einmal.".into());
                }
                sag(Meldung::Installiert(erg));
            }
            Auftrag::Sichern(l) => {
                let alle: u64 = l.iter().filter_map(|p| Some(p.metadata().ok()?.len())).sum();
                let (mut da, mut melde) = (0, melder(sag));
                let mut neu = |n| {
                    da += n;
                    melde(da as f32 / alle.max(1) as f32);
                };
                let erg = l.iter().map(|p| karte::backup_holen(p, ordner, &mut neu)).collect::<Erg<Vec<_>>>();
                sag(Meldung::Gesichert(erg.map(|n| n.len())));
            }
            Auftrag::Suchen => {
                suchen();
                sag(Meldung::Gesucht);
            }
            Auftrag::Online(erg, selbst) => {
                if selbst || matches!(erg, Ok((_, true))) {
                    suchen();
                }
                sag(Meldung::Online(erg, selbst));
            }
            Auftrag::Auswerfen(p) => {
                // Ist es unsere Kamera, soll sie es auch wissen. Merkt sie es nicht, ist die Karte trotzdem sicher zu.
                let kamera = karte::in_kamera(&p, &da);
                let erg = if kamera { karte::auswerfen_mit_kamera(&p).or_else(|e| if p.exists() && karte::karten().iter().any(|k| k.0.ort == p) { Err(e) } else { Ok(()) }) } else { karte::auswerfen(&p) };
                sag(Meldung::Ausgeworfen(erg));
            }
            Auftrag::Rettung(p) => {
                let vorher = kamera_id(&karte::gesteckt());
                sag(Meldung::Rettung(auftrag::schicken(&p, Wort::Rettung, &karte::auswerfen_mit_kamera, &|| warten(vorher.as_deref(), 25)).map(|_| ())));
                // Dass die Kamera kurz weg war, ist hier kein Wackelkontakt
                (wackel, spur) = (Wackel::default(), String::new());
            }
            Auftrag::Update(p, art) => {
                let vorher = kamera_id(&karte::gesteckt());
                sag(Meldung::Aktualisiert(art, auftrag::updaten(&p, art, &karte::auswerfen_mit_kamera, &|| warten_auf_update(vorher.as_deref()))));
                (wackel, spur) = (Wackel::default(), String::new());
            }
            Auftrag::Backup(p) => {
                let vorher = kamera_id(&karte::gesteckt());
                let erg = auftrag::schicken(&p, Wort::Sichern, &karte::auswerfen_mit_kamera, &|| warten(vorher.as_deref(), 300)).and_then(|a| {
                    let (ort, name) = a.ok_or("Die Kamera ist im Rettungsmenü.")?;
                    sag(Meldung::BackupDa);
                    let (mut da, mut melde) = (0, melder(sag));
                    karte::neues_backup(&ort, &name, ordner, &mut |n| {
                        da += n;
                        melde(da as f32 / pruefen::FLASH as f32);
                    })
                });
                sag(Meldung::Backup(erg));
                (wackel, spur) = (Wackel::default(), String::new());
            }
            Auftrag::Oeffnen(g) => {
                sag(Meldung::Gefunden(da.iter().find(|d| d.geraet == g).map_or(String::new(), |d| d.name.clone())));
                if let Err(e) = karte::oeffnen(&g) {
                    sag(Meldung::Fehler(e));
                }
            }
            Auftrag::Zeigen(p) => {
                if let Err(e) = karte::zeigen(&p) {
                    sag(Meldung::Fehler(e));
                }
            }
        }
    }
}

// ---------- Vorschaubilder ----------

pub struct Geladen {
    pub ort: PathBuf,
    pub gross: bool,
    pub bild: Option<(image::RgbImage, Mini)>,
    /// nur für das große Bild eines Videos
    pub film: Option<Film>,
    /// Maße des Originals
    pub mass: (u32, u32),
}

/// Ein Video zum Ansehen. Im Speicher liegt immer nur das eine Bild, das gerade gezeigt wird; gelesen und entpackt wird es nebenher.
pub struct Film {
    pub anzahl: usize,
    pub fps: f32,
    wunsch: std::sync::mpsc::Sender<usize>,
    pub bild: Receiver<image::RgbImage>,
}

impl Film {
    fn neu(mut datei: std::fs::File, bilder: Vec<std::ops::Range<u64>>, fps: f32, ctx: Context) -> Film {
        let ((wunsch, wuensche), (dort, bild)) = (channel::<usize>(), channel());
        let anzahl = bilder.len();
        std::thread::spawn(move || {
            // Endet von selbst, wenn die Ansicht zugeht
            while let Ok(erster) = wuensche.recv() {
                let n = wuensche.try_iter().last().unwrap_or(erster); // zu langsam? dann Bilder auslassen
                let Some(b) = stueck(&mut datei, &bilder[n]).ok().and_then(|d| jpeg(&d)) else { continue };
                if dort.send(b).is_err() {
                    return;
                }
                ctx.request_repaint();
            }
        });
        Film { anzahl, fps, wunsch, bild }
    }
    pub fn zeige(&self, n: usize) {
        let _ = self.wunsch.send(n);
    }
}

fn stueck(datei: &mut std::fs::File, wo: &std::ops::Range<u64>) -> std::io::Result<Vec<u8>> {
    use std::io::{Read, Seek};
    datei.seek(std::io::SeekFrom::Start(wo.start))?;
    let mut d = Vec::new();
    datei.take(wo.end - wo.start).read_to_end(&mut d)?;
    Ok(d)
}

#[derive(Default)]
struct Schlange(Mutex<Vec<(PathBuf, bool)>>, Condvar);

pub struct Lader {
    schlange: Arc<Schlange>,
    pub fertig: Receiver<Geladen>,
}

impl Lader {
    pub fn neu(ctx: &Context) -> Lader {
        let schlange = Arc::new(Schlange::default());
        let (dort, fertig) = channel();
        for _ in 0..2 {
            let (s, dort, ctx) = (schlange.clone(), dort.clone(), ctx.clone());
            std::thread::spawn(move || {
                loop {
                    let (ort, gross) = {
                        let mut l = s.0.lock().unwrap();
                        loop {
                            // Zuletzt Gewünschtes zuerst: das ist gerade zu sehen
                            match l.pop() {
                                Some(a) => break a,
                                None => l = s.1.wait(l).unwrap(),
                            }
                        }
                    };
                    if dort.send(laden(ort, gross, &ctx)).is_err() {
                        return;
                    }
                    ctx.request_repaint();
                }
            });
        }
        Lader { schlange, fertig }
    }

    pub fn lade(&self, ort: &Path, gross: bool) {
        self.schlange.0.lock().unwrap().push((ort.to_path_buf(), gross));
        self.schlange.1.notify_one();
    }
}

pub fn jpeg(d: &[u8]) -> Option<image::RgbImage> {
    Some(image::load_from_memory_with_format(d, image::ImageFormat::Jpeg).ok()?.into_rgb8())
}

fn laden(ort: PathBuf, gross: bool, ctx: &Context) -> Geladen {
    let video = ort.extension().is_some_and(|e| e.eq_ignore_ascii_case("avi"));
    let mut film = None;
    let bild = if video {
        let mut auf = || {
            if gross {
                let mut datei = std::fs::File::open(&ort)?;
                let (bilder, fps) = pruefen::video(&mut datei)?;
                let b = bilder.first().and_then(|r| jpeg(&stueck(&mut datei, r).ok()?));
                film = (!bilder.is_empty()).then(|| Film::neu(datei, bilder, fps, ctx.clone()));
                return Ok(b);
            }
            // Für die Vorschau reicht der Anfang
            let daten = anfang(&ort)?;
            let bilder = pruefen::video(&mut std::io::Cursor::new(&daten))?.0;
            Ok::<_, std::io::Error>(bilder.first().and_then(|r| jpeg(&daten[r.start as usize..r.end as usize])))
        };
        auf().unwrap_or_default()
    } else {
        std::fs::read(&ort).ok().and_then(|d| jpeg(&d))
    };
    let mass = bild.as_ref().map_or((0, 0), |b| b.dimensions());
    let max = if gross { 1600 } else { 320 };
    let bild = bild.map(|b| {
        let mini = Mini::aus(&b);
        let (w, h) = b.dimensions();
        let k = max as f32 / w.max(h) as f32;
        let b = if k < 1.0 { image::imageops::thumbnail(&b, ((w as f32 * k) as u32).max(1), ((h as f32 * k) as u32).max(1)) } else { b };
        (b, mini)
    });
    Geladen { ort, gross, bild, film, mass }
}

fn anfang(ort: &Path) -> std::io::Result<Vec<u8>> {
    use std::io::Read;
    let mut d = Vec::new();
    std::fs::File::open(ort)?.take(1 << 19).read_to_end(&mut d)?;
    Ok(d)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;

    #[test]
    fn wackelkontakt() {
        let g = |id: &str, offen| vec![Gesteckt { geraet: "/dev/sdx1".into(), id: id.into(), name: "K".into(), kamera: true, offen }];
        let (t, s) = (Instant::now(), Duration::from_secs);
        let mut w = Wackel::default();
        assert!(!w.schritt(&g("1", true), t)); // angesteckt
        assert!(!w.schritt(&g("1", true), t + s(9)));
        assert!(w.schritt(&g("2", false), t + s(10))); // kurz weg, noch nicht wieder geöffnet
        assert!(!w.schritt(&g("2", true), t + s(11))); // nur eine Meldung
        assert!(!w.schritt(&[], t + s(12)));
        assert!(w.schritt(&g("3", true), t + s(13)));
        assert!(!w.schritt(&[], t + s(14)) && !w.schritt(&g("4", true), t + s(20))); // in Ruhe umgesteckt
        assert!(!w.schritt(&g("4", false), t + s(21)) && !w.schritt(&g("5", true), t + s(22))); // erst ausgeworfen
    }

    #[test]
    fn findet_das_neueste_update() {
        use crate::pruefen::tests::bauen;
        let o = std::env::temp_dir().join(format!("pixelos-neuestes-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&o);
        std::fs::create_dir_all(&o).unwrap();
        assert!(neuestes(std::slice::from_ref(&o), pruefen::Art::PixelOs).is_none());
        for (n, v) in [("PIXELOS-099.APX", "0.9.9"), ("PIXELOS-0910.APX", "0.9.10"), ("PIXELOS-098.APX", "0.9.8")] {
            std::fs::write(o.join(n), bauen(format!("@PixelOS-Version:{v}").as_bytes(), b"aaaaaaaaaaaaaaaa", pruefen::BOARD)).unwrap();
        }
        std::fs::write(o.join("PIXELOS-2.0.APX"), b"kaputt").unwrap();
        std::fs::write(o.join("RECOVERY-6.APX"), crate::pruefen::tests::rec()).unwrap();
        let orte = [o.clone(), o.join("gibtsnicht")];
        assert_eq!(neuestes(&orte, pruefen::Art::PixelOs).unwrap().0.version, "0.9.10");
        assert_eq!(neuestes(&orte, pruefen::Art::Recovery).unwrap().0.version, "Update 6");
        assert!(neuestes(&orte, pruefen::Art::Doom).is_none());
        std::fs::remove_dir_all(&o).unwrap();
    }

    #[test]
    fn oeffnet_einmal_je_anstecken() {
        let g = |id: &str, kamera, offen| Gesteckt { geraet: "/dev/sdx1".into(), id: id.into(), name: "K".into(), kamera, offen };
        let (rufe, geht) = (Cell::new(0), Cell::new(true));
        let auf = |_: &str| {
            rufe.set(rufe.get() + 1);
            if geht.get() { Ok(()) } else { Err("zu".to_string()) }
        };
        let mut o = Oeffner::default();
        assert_eq!(o.schritt(&[g("x:1", true, false)], &auf), (true, None));
        o.schritt(&[g("x:1", true, true)], &auf);
        o.schritt(&[g("x:1", true, false)], &auf); // ausgeworfen, steckt noch
        assert_eq!(rufe.get(), 1);
        o.schritt(&[g("x:2", true, false)], &auf); // umgesteckt, ohne dass die App es leer gesehen hat
        o.schritt(&[], &auf);
        o.schritt(&[g("x:2", true, false)], &auf); // ab und wieder dran
        assert_eq!(rufe.get(), 3);
        o.schritt(&[g("stick:1", false, false)], &auf); // fremder Stick: nie von selbst
        assert_eq!(rufe.get(), 3);
        // Klappt es nicht, drei Versuche und genau eine Meldung
        geht.set(false);
        let m: Vec<_> = (0..6).filter_map(|_| o.schritt(&[g("x:3", true, false)], &auf).1).collect();
        assert_eq!((rufe.get(), m.len()), (6, 1));
    }
}
