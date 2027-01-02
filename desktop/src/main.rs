#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]
//! PixelOS Companion: Fotos holen, Updates und Backups für die Kamera.
mod anleitung;
mod arbeit;
mod auftrag;
#[cfg(windows)]
mod fenster;
mod figur;
mod flash;
mod flashseite;
mod github;
mod karte;
mod leitung;
mod lizenzen;
#[cfg(any(target_os = "macos", test))]
mod mac;
mod neues;
mod optionen;
mod pruefen;
mod requisiten;
mod schrift;
mod teile;
mod ui;
mod welt;

use eframe::egui;

fn main() -> eframe::Result {
    #[cfg(windows)]
    fenster::vorbereiten();
    if std::env::args().nth(1).is_some_and(|a| a == "--flash-helfer") {
        leitung::helfer();
        return Ok(());
    }
    let optionen = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default()
            .with_title("PixelOS Companion")
            .with_app_id("pixelos-desktop") // bleibt wie der Einstellungsordner beim alten Namen
            .with_inner_size([1280.0, 800.0])
            .with_min_inner_size([1000.0, 660.0])
            .with_icon(ui::symbol()),
        ..Default::default()
    };
    eframe::run_native("PixelOS Companion", optionen, Box::new(|cc| Ok(Box::new(ui::App::neu(cc)))))
}
