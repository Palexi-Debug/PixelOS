//! Windows: Laufwerke und USB-Geräte erkennen, Karten auswerfen. Alles ohne Administratorrechte.
//! Die braucht nur der Helfer zum Flashen (leitung.rs). Wie er startet und mit der Kamera redet, steht ganz unten.
use crate::karte::unsere;
use crate::pruefen::Erg;
use std::ffi::c_void;
use std::ptr::{null, null_mut};
use std::time::Duration;
use windows_sys::Win32::Devices::DeviceAndDriverInstallation::*;
use windows_sys::Win32::Devices::Properties::{DEVPKEY_Device_BusReportedDeviceDesc, DEVPKEY_Device_InstanceId, DEVPKEY_Device_LastArrivalDate};
use windows_sys::Win32::Foundation::{CloseHandle, DEVPROPKEY, ERROR_CANCELLED, ERROR_PIPE_CONNECTED, ERROR_PIPE_LISTENING, GENERIC_READ, GENERIC_WRITE, HANDLE, INVALID_HANDLE_VALUE};
use windows_sys::Win32::Storage::FileSystem::*;
use windows_sys::Win32::System::Diagnostics::Debug::{SEM_FAILCRITICALERRORS, SetErrorMode};
use windows_sys::Win32::System::IO::DeviceIoControl;
use windows_sys::Win32::System::Ioctl::*;
use windows_sys::Win32::System::Pipes::*;
use windows_sys::Win32::System::Threading::WaitForSingleObject;
use windows_sys::Win32::UI::Shell::{SEE_MASK_NOASYNC, SEE_MASK_NOCLOSEPROCESS, SHELLEXECUTEINFOW, ShellExecuteExW};

/// Sonst fragt Windows bei einem leeren Kartenleser mit einem Fenster nach der Karte
pub fn vorbereiten() {
    unsafe { SetErrorMode(SEM_FAILCRITICALERRORS) };
}

fn weit(s: &str) -> Vec<u16> {
    s.encode_utf16().chain([0]).collect()
}
fn text(b: &[u16]) -> String {
    String::from_utf16_lossy(&b[..b.iter().position(|&c| c == 0).unwrap_or(b.len())])
}
/// Mehrere Texte hintereinander, jeder mit einer Null am Ende
fn liste(b: &[u16]) -> Vec<String> {
    b.split(|&c| c == 0).filter(|t| !t.is_empty()).map(String::from_utf16_lossy).collect()
}

// ---------- Geräte ----------

pub struct Griff(HANDLE);
impl Drop for Griff {
    fn drop(&mut self) {
        unsafe { CloseHandle(self.0) };
    }
}

impl Griff {
    /// rechte 0: nur fragen, was es ist
    fn neu(pfad: &str, rechte: u32) -> Option<Griff> {
        let h = unsafe { CreateFileW(weit(pfad).as_ptr(), rechte, FILE_SHARE_READ | FILE_SHARE_WRITE, null(), OPEN_EXISTING, 0, null_mut()) };
        (h != INVALID_HANDLE_VALUE).then_some(Griff(h))
    }

    /// Ergebnis: so viele Bytes kamen zurück
    fn befehl(&self, was: u32, rein: &[u8], raus: &mut [u8]) -> Option<usize> {
        let mut n = 0;
        let ok = unsafe { DeviceIoControl(self.0, was, rein.as_ptr().cast::<c_void>(), rein.len() as u32, raus.as_mut_ptr().cast::<c_void>(), raus.len() as u32, &mut n, null_mut()) };
        (ok != 0).then_some(n as usize)
    }

    /// Nummer der Platte, zu der ein Laufwerk gehört
    fn platte(&self) -> Option<u32> {
        let mut b = [0; 12];
        (self.befehl(IOCTL_STORAGE_GET_DEVICE_NUMBER, &[], &mut b)? == 12).then(|| zahl(&b, 4))
    }

    /// Hersteller und Modell
    fn modell(&self) -> Option<(String, String)> {
        // StorageDeviceProperty und PropertyStandardQuery sind beide 0
        let mut b = [0; 1024];
        let n = self.befehl(IOCTL_STORAGE_QUERY_PROPERTY, &[0; 12], &mut b)?;
        modell_aus(&b[..n])
    }
}

fn zahl(b: &[u8], ab: usize) -> u32 {
    u32::from_le_bytes(b[ab..ab + 4].try_into().unwrap())
}

/// Aus einem STORAGE_DEVICE_DESCRIPTOR: Bei 12 und 16 steht, wo die Texte liegen. 0 heißt, es gibt keinen.
fn modell_aus(b: &[u8]) -> Option<(String, String)> {
    let t = |ab: usize| match zahl(b, ab) as usize {
        0 => String::new(),
        o => String::from_utf8_lossy(b.get(o..).unwrap_or_default().split(|&c| c == 0).next().unwrap_or_default()).trim().to_string(),
    };
    (b.len() >= 20).then(|| (t(12), t(16)))
}

/// Eine Angabe, die Windows sich zu einem Gerät gemerkt hat
fn angabe(geraet: &str, was: &DEVPROPKEY) -> Option<Vec<u8>> {
    let (mut knoten, mut art, mut b) = (0, 0, [0u8; 1024]);
    let mut n = b.len() as u32;
    unsafe {
        if CM_Locate_DevNodeW(&mut knoten, weit(geraet).as_ptr(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS {
            return None;
        }
        if CM_Get_DevNode_PropertyW(knoten, was, &mut art, b.as_mut_ptr(), &mut n, 0) != CR_SUCCESS {
            return None;
        }
    }
    Some(b[..n as usize].to_vec())
}
fn als_text(b: &[u8]) -> String {
    text(&b.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect::<Vec<_>>())
}

/// So nennen sich alle angesteckten USB-Geräte selbst
pub fn usb_namen() -> Vec<String> {
    let (filter, art) = (weit("USB"), CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT);
    let mut n = 0;
    if unsafe { CM_Get_Device_ID_List_SizeW(&mut n, filter.as_ptr(), art) } != CR_SUCCESS {
        return Vec::new();
    }
    let mut b = vec![0u16; n as usize + 1024]; // etwas Luft, falls gerade noch etwas dazukommt
    if unsafe { CM_Get_Device_ID_ListW(filter.as_ptr(), b.as_mut_ptr(), b.len() as u32, art) } != CR_SUCCESS {
        return Vec::new();
    }
    liste(&b).iter().filter_map(|g| Some(als_text(&angabe(g, &DEVPKEY_Device_BusReportedDeviceDesc)?).trim().to_string())).collect()
}

/// Pfade aller Platten, die gerade da sind
fn pfade() -> Vec<String> {
    let mut n = 0;
    if unsafe { CM_Get_Device_Interface_List_SizeW(&mut n, &GUID_DEVINTERFACE_DISK, null(), CM_GET_DEVICE_INTERFACE_LIST_PRESENT) } != CR_SUCCESS {
        return Vec::new();
    }
    let mut b = vec![0u16; n as usize + 1024];
    if unsafe { CM_Get_Device_Interface_ListW(&GUID_DEVINTERFACE_DISK, null(), b.as_mut_ptr(), b.len() as u32, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) } != CR_SUCCESS {
        return Vec::new();
    }
    liste(&b)
}

/// Nummer jeder Platte, und wann sie zuletzt angesteckt wurde
fn ankunft() -> Vec<(u32, u64)> {
    let zeit = |pfad: &String| {
        let (mut art, mut b) = (0, [0u8; 1024]);
        let mut n = b.len() as u32;
        if unsafe { CM_Get_Device_Interface_PropertyW(weit(pfad).as_ptr(), &DEVPKEY_Device_InstanceId, &mut art, b.as_mut_ptr(), &mut n, 0) } != CR_SUCCESS {
            return None;
        }
        let z = angabe(&als_text(&b[..n as usize]), &DEVPKEY_Device_LastArrivalDate)?;
        Some((Griff::neu(pfad, 0)?.platte()?, u64::from_le_bytes(z.get(..8)?.try_into().ok()?)))
    };
    pfade().iter().filter_map(zeit).collect()
}

/// Pfad, Hersteller und Modell jeder Platte am USB
pub fn usb_platten() -> Vec<(String, String, String)> {
    let usb = pfade().into_iter().filter(|p| p.to_lowercase().contains("usbstor"));
    usb.filter_map(|p| Griff::neu(&p, 0)?.modell().map(|(h, m)| (p, h, m))).collect()
}

// ---------- Laufwerke ----------

#[derive(Debug)]
pub struct Platte {
    /// „E:“
    pub buchstabe: String,
    /// Bei jedem Anstecken anders
    pub id: String,
    /// Name der Karte und Art des Dateisystems. None: keine Karte drin oder ausgeworfen.
    pub karte: Option<(String, String)>,
    pub kamera: bool,
}

/// Name und Dateisystem
pub fn inhalt(buchstabe: &str) -> Option<(String, String)> {
    // Im Flash-Modus hat die Kamera kein Dateisystem. Jede Frage danach stört das kleine Programm, das dort läuft.
    if im_flash_modus(buchstabe) {
        return None;
    }
    let (mut name, mut art) = ([0u16; 64], [0u16; 16]);
    let ok = unsafe { GetVolumeInformationW(weit(&format!("{buchstabe}\\")).as_ptr(), name.as_mut_ptr(), 64, null_mut(), null_mut(), null_mut(), art.as_mut_ptr(), 16) };
    (ok != 0).then(|| (text(&name), text(&art)))
}

/// Fragt nur, was Windows schon weiß, das Gerät merkt davon nichts
fn im_flash_modus(buchstabe: &str) -> bool {
    griff(buchstabe, 0).and_then(|g| g.modell()).is_some_and(|(h, m)| crate::leitung::art(&h, &m) == Some(crate::leitung::Geraet::Lader))
}

/// Buchstaben aller Wechseldatenträger
pub fn buchstaben() -> Vec<String> {
    const WECHSEL: u32 = 2;
    let da = unsafe { GetLogicalDrives() };
    let alle = (0..26u8).filter(|i| da >> i & 1 == 1).map(|i| format!("{}:", (b'A' + i) as char));
    alle.filter(|b| unsafe { GetDriveTypeW(weit(&format!("{b}\\")).as_ptr()) } == WECHSEL).collect()
}

fn griff(buchstabe: &str, rechte: u32) -> Option<Griff> {
    Griff::neu(&format!("\\\\.\\{buchstabe}"), rechte)
}

pub fn platten() -> Vec<Platte> {
    let l = buchstaben();
    if l.is_empty() {
        return Vec::new();
    }
    let ankunft = ankunft();
    l.into_iter()
        .map(|b| {
            let g = griff(&b, 0);
            let nummer = g.as_ref().and_then(Griff::platte);
            let zeit = ankunft.iter().find(|a| Some(a.0) == nummer).map_or(0, |a| a.1);
            let kamera = g.and_then(|g| g.modell()).is_some_and(|(h, m)| unsere(&h, &m));
            Platte { id: format!("{b}{zeit:x}"), karte: inhalt(&b), kamera, buchstabe: b }
        })
        .collect()
}

/// Schreibt alles auf die Karte, was Windows noch im Speicher hält. Ob das Laufwerk es erlaubt, ist von PC zu PC verschieden.
pub fn leeren(ort: &std::path::Path) {
    let b: String = ort.to_string_lossy().chars().take(2).collect();
    if buchstaben().contains(&b) {
        if let Some(g) = griff(&b, GENERIC_READ | GENERIC_WRITE) {
            unsafe { FlushFileBuffers(g.0) };
        }
    }
}

/// Sperren und schließen, so wie es Microsoft vorgibt. Benutzt noch ein anderes Programm die Karte, bleibt sie offen.
fn schliessen(buchstabe: &str) -> Erg<Griff> {
    let g = griff(buchstabe, GENERIC_READ | GENERIC_WRITE).or_else(|| griff(buchstabe, GENERIC_READ)).ok_or("Windows lässt die App die Karte nicht auswerfen. Bitte im Explorer: Rechtsklick auf das Laufwerk, „Auswerfen“.")?;
    unsafe { FlushFileBuffers(g.0) };
    // Virenscanner und Explorer schauen gern noch kurz hinein
    if !(0..20).any(|i| {
        if i > 0 {
            std::thread::sleep(Duration::from_millis(250));
        }
        g.befehl(FSCTL_LOCK_VOLUME, &[], &mut []).is_some()
    }) {
        return Err("Die Karte ist noch in Benutzung. Andere Fenster schließen und nochmal versuchen.".into());
    }
    g.befehl(FSCTL_DISMOUNT_VOLUME, &[], &mut []).ok_or("Windows konnte die Karte nicht schließen. Bitte nochmal versuchen.")?;
    Ok(g)
}

/// Gibt alle Laufwerke eines Geräts frei, ohne es auszuwerfen
pub fn freigeben(passt: &dyn Fn(&str, &str) -> bool) -> Erg<()> {
    for b in buchstaben() {
        if inhalt(&b).is_some() && griff(&b, 0).and_then(|g| g.modell()).is_some_and(|(h, m)| passt(&h, &m)) {
            schliessen(&b)?;
        }
    }
    Ok(())
}

/// Das Auswerfen hört auch die Kamera
pub fn auswerfen(buchstabe: &str) -> Erg<()> {
    let g = schliessen(buchstabe)?;
    g.befehl(IOCTL_STORAGE_MEDIA_REMOVAL, &[0], &mut []);
    g.befehl(IOCTL_STORAGE_EJECT_MEDIA, &[], &mut []).map(|_| ()).ok_or("Auswerfen ging nicht. Bitte im Explorer: Rechtsklick auf das Laufwerk, „Auswerfen“.".into())
}

// ---------- Helfer mit Administratorrechten ----------

const ROHR: &str = "\\\\.\\pipe\\pixelos-";

/// Ein Rohr mit zufälligem Namen, nur an diesem PC und nur für einen
fn rohr_legen() -> Erg<(String, Griff)> {
    use std::hash::{BuildHasher, Hasher};
    let name = format!("{ROHR}{:016x}", std::hash::RandomState::new().build_hasher().finish());
    let art = PIPE_TYPE_BYTE | PIPE_REJECT_REMOTE_CLIENTS | PIPE_NOWAIT;
    let h = unsafe { CreateNamedPipeW(weit(&name).as_ptr(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, art, 1, 1 << 16, 1 << 16, 0, null()) };
    if h == INVALID_HANDLE_VALUE { Err("Der Helfer ließ sich nicht vorbereiten.".into()) } else { Ok((name, Griff(h))) }
}

/// Wartet, bis der Helfer am Rohr ist. `lebt` sagt, ob es ihn noch gibt.
fn abwarten(rohr: Griff, lebt: &dyn Fn() -> bool) -> Erg<std::fs::File> {
    use std::os::windows::io::FromRawHandle;
    for _ in 0..600 {
        let ok = unsafe { ConnectNamedPipe(rohr.0, null_mut()) };
        let e = std::io::Error::last_os_error().raw_os_error().unwrap_or(0) as u32;
        if ok == 0 && e == ERROR_PIPE_CONNECTED {
            if unsafe { SetNamedPipeHandleState(rohr.0, &PIPE_WAIT, null(), null()) } == 0 {
                break;
            }
            let f = unsafe { std::fs::File::from_raw_handle(rohr.0) };
            std::mem::forget(rohr); // gehört jetzt der Datei
            return Ok(f);
        }
        if ok == 0 && e != ERROR_PIPE_LISTENING || !lebt() {
            break;
        }
        std::thread::sleep(Duration::from_millis(50));
    }
    Err("Der Helfer ließ sich nicht starten.".into())
}

/// Startet dieses Programm noch einmal als Helfer. Windows fragt dabei, ob das in Ordnung ist.
pub fn helfer_starten(ich: &std::path::Path) -> Erg<std::fs::File> {
    let (name, rohr) = rohr_legen()?;
    let (tu, datei, dazu) = (weit("runas"), weit(&ich.to_string_lossy()), weit(&format!("--flash-helfer {name}")));
    let mut a = SHELLEXECUTEINFOW { cbSize: size_of::<SHELLEXECUTEINFOW>() as u32, fMask: SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS, lpVerb: tu.as_ptr(), lpFile: datei.as_ptr(), lpParameters: dazu.as_ptr(), nShow: 1, ..Default::default() };
    if unsafe { ShellExecuteExW(&mut a) } == 0 {
        let nein = std::io::Error::last_os_error().raw_os_error() == Some(ERROR_CANCELLED as i32);
        return Err(if nein { "Ohne deine Erlaubnis kommt die App nicht an die Kamera. Es wurde nichts verändert." } else { "Der Helfer ließ sich nicht starten. Es wurde nichts verändert." }.into());
    }
    let helfer = Griff(a.hProcess);
    abwarten(rohr, &|| helfer.0.is_null() || unsafe { WaitForSingleObject(helfer.0, 0) } != 0)
}

/// Die Seite des Helfers. Die App bekommt dabei keine Rechte von ihm geliehen.
pub fn rohr_zur_app(name: &str) -> Option<std::fs::File> {
    use std::os::windows::fs::OpenOptionsExt;
    name.starts_with(ROHR).then(|| std::fs::File::options().read(true).write(true).security_qos_flags(SECURITY_ANONYMOUS).open(name).ok())?
}

/// SCSI-Befehle direkt an die Kamera
pub mod draht {
    use super::*;
    use crate::leitung::{Geraet, art};
    use windows_sys::Win32::Storage::IscsiDisc::{IOCTL_SCSI_PASS_THROUGH, SCSI_IOCTL_DATA_IN, SCSI_IOCTL_DATA_OUT, SCSI_IOCTL_DATA_UNSPECIFIED, SCSI_PASS_THROUGH};
    /// Die Kamera, und solange sie im Flash-Modus ist, ihr gesperrtes Laufwerk
    pub struct Draht {
        g: Griff,
        sperre: Option<Griff>,
    }

    pub fn passt(_: &str) -> bool {
        true
    }
    pub fn oeffnen(pfad: &str) -> Result<Draht, String> {
        let g = Griff::neu(pfad, GENERIC_READ | GENERIC_WRITE).ok_or_else(|| format!("Die Kamera ließ sich nicht öffnen ({}).", std::io::Error::last_os_error()))?;
        let lader = g.modell().is_some_and(|(h, m)| art(&h, &m) == Some(Geraet::Lader));
        Ok(Draht { sperre: if lader { sperre(&g) } else { None }, g })
    }

    /// Windows hält den Flash-Modus für einen USB-Stick und liest immer wieder daran. Solange das Laufwerk gesperrt ist,
    /// kommt außer diesem Programm keiner heran. Geht das nicht, wird es ohne versucht.
    fn sperre(g: &Griff) -> Option<Griff> {
        let nummer = g.platte()?;
        let b = buchstaben().into_iter().find(|b| griff(b, 0).and_then(|l| l.platte()) == Some(nummer))?;
        let l = griff(&b, GENERIC_READ | GENERIC_WRITE)?;
        l.befehl(FSCTL_LOCK_VOLUME, &[], &mut [])?;
        Some(l)
    }

    const KOPF: usize = size_of::<SCSI_PASS_THROUGH>();
    const FEHLER: usize = 32;
    /// Ab hier liegen die Daten, auf 16 Bytes ausgerichtet
    const AB: usize = (KOPF + FEHLER).next_multiple_of(16);

    pub fn befehl(d: &Draht, cdb: &[u8], hin: &[u8], lesen: usize) -> Result<Vec<u8>, String> {
        let n = hin.len().max(lesen);
        let mut k = SCSI_PASS_THROUGH { Length: KOPF as u16, CdbLength: cdb.len() as u8, SenseInfoLength: FEHLER as u8, DataTransferLength: n as u32, TimeOutValue: 5, DataBufferOffset: AB, SenseInfoOffset: KOPF as u32, ..Default::default() };
        k.DataIn = if lesen > 0 { SCSI_IOCTL_DATA_IN } else if hin.is_empty() { SCSI_IOCTL_DATA_UNSPECIFIED } else { SCSI_IOCTL_DATA_OUT } as u8;
        k.Cdb[..cdb.len()].copy_from_slice(cdb);
        let mut rein = vec![0u8; AB + n];
        rein[..KOPF].copy_from_slice(unsafe { std::slice::from_raw_parts((&raw const k).cast::<u8>(), KOPF) });
        rein[AB..AB + hin.len()].copy_from_slice(hin);
        let mut raus = rein.clone();
        let frei = if d.sperre.is_some() { "" } else { ", nicht gesperrt" };
        if d.g.befehl(IOCTL_SCSI_PASS_THROUGH, &rein, &mut raus).is_none() {
            return Err(format!("Die Kamera antwortet nicht (Befehl {:02x}, {}{frei}).", cdb[0], std::io::Error::last_os_error()));
        }
        let (stand, kam) = (raus[std::mem::offset_of!(SCSI_PASS_THROUGH, ScsiStatus)], zahl(&raus, std::mem::offset_of!(SCSI_PASS_THROUGH, DataTransferLength)) as usize);
        if stand != 0 || kam != n {
            let s = &raus[KOPF..KOPF + FEHLER];
            return Err(format!("Übertragung gestört (Befehl {:02x}, Stand {stand:02x}, Grund {:02x}/{:02x}/{:02x}, {kam} von {n}{frei}).", cdb[0], s[2], s[12], s[13]));
        }
        Ok(raus[AB..AB + lesen].to_vec())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// App und Helfer reden über das Rohr, hier beide im selben Programm
    #[test]
    fn rohr() {
        use std::io::{Read, Write};
        let (name, rohr) = rohr_legen().unwrap();
        assert!(rohr_zur_app("C:\\Windows\\win.ini").is_none());
        let helfer = std::thread::spawn(move || {
            std::thread::sleep(Duration::from_millis(200));
            let r = rohr_zur_app(&name).unwrap();
            crate::leitung::bedienen(&mut r.try_clone().unwrap(), &mut &r);
        });
        let mut app = abwarten(rohr, &|| true).unwrap();
        let mut g = [0; 9];
        app.read_exact(&mut g).unwrap();
        assert_eq!(&g, b"PXHELFER1");
        // Keine Kamera da, und ein verbotener Befehl
        app.write_all(b"S").unwrap();
        let mut r = [0; 6];
        app.read_exact(&mut r).unwrap();
        assert_eq!(r, [0, 1, 0, 0, 0, 0]);
        let mut f = vec![b'B'];
        f.extend([0x2a; 16]);
        f.extend([0; 8]);
        app.write_all(&f).unwrap();
        let mut k = [0; 5];
        app.read_exact(&mut k).unwrap();
        assert_eq!(k[0], 1);
        let mut text = vec![0; k[1] as usize];
        app.read_exact(&mut text).unwrap();
        app.write_all(b"E").unwrap();
        helfer.join().unwrap();
        // Kommt niemand, wartet die App nicht ewig
        assert!(abwarten(rohr_legen().unwrap().1, &|| false).is_err());
    }

    /// Nur bei GitHub, dort läuft alles mit Administratorrechten: eine harmlose Frage (INQUIRY) an die Systemplatte,
    /// und der echte Helfer als eigenes Programm
    #[test]
    fn mit_rechten() {
        let Some(exe) = std::env::var_os("PIXELOS_TEST_HELFER") else { return };
        let g = draht::oeffnen("\\\\.\\PhysicalDrive0").unwrap();
        let i = draht::befehl(&g, &[0x12, 0, 0, 0, 36, 0], &[], 36).unwrap();
        println!("Platte 0: {:?}", String::from_utf8_lossy(&i[8..32]));
        assert!(i[8..32].iter().any(u8::is_ascii_alphabetic));
        let mut r = helfer_starten(std::path::Path::new(&exe)).unwrap();
        let mut b = [0; 9];
        std::io::Read::read_exact(&mut r, &mut b).unwrap();
        assert_eq!(&b, b"PXHELFER1");
        println!("Helfer meldet sich");
    }

    #[test]
    fn modell_lesen() {
        let mut b = vec![0u8; 36];
        b[12] = 36;
        b[16] = 45;
        b.extend(b"PixelOS \0PIXI Kamera     \0");
        assert_eq!(modell_aus(&b), Some(("PixelOS".into(), "PIXI Kamera".into())));
        b[16] = 250; // zeigt ins Leere
        assert_eq!(modell_aus(&b), Some(("PixelOS".into(), String::new())));
        assert_eq!(modell_aus(&b[..19]), None);
        assert_eq!(liste(&weit("a\0bc\0")), ["a", "bc"]);
    }

    /// Fragt dieses Windows wirklich: Die Systemplatte gibt es immer, sie muss alle Angaben haben
    #[test]
    fn windows_antwortet() {
        vorbereiten();
        let g = griff("C:", 0).expect("C: laesst sich fragen");
        let nummer = g.platte().expect("Nummer");
        let modell = g.modell().expect("Modell");
        let zeiten = ankunft();
        println!("C: Platte {nummer}, {modell:?}, Ankunft {zeiten:x?}, USB {:?}, Wechsel {:?}", usb_namen(), platten());
        assert!(!modell.1.is_empty());
        assert!(zeiten.iter().any(|z| z.0 == nummer && z.1 > 0));
        assert!(inhalt("C:").is_some_and(|i| i.1 == "NTFS"));
        // Nur Wechseldatenträger werden angefasst
        assert!(!buchstaben().contains(&"C:".to_string()));
    }
}
