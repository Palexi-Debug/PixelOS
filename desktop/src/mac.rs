//! Mac: USB-Geräte und eingehängte Laufwerke. Nutzt nur, was jedes macOS mitbringt (`ioreg`, `diskutil`), ohne Zusatzrechte.

/// Ein angestecktes USB-Gerät
#[derive(Debug, PartialEq, Default)]
pub struct Usb {
    /// Vergibt macOS bei jedem Anstecken neu
    pub id: String,
    pub name: String,
    /// „disk4“, „disk4s1“
    pub platten: Vec<String>,
}

impl Usb {
    /// Speicher der Kamera, aus PixelOS oder aus dem Rettungsmenü
    pub fn kamera(&self) -> bool {
        matches!(self.name.as_str(), "PIXI Speicher" | "PIXI Rettungsmenue" | "JT5295 SDK Mass Storage") && !self.platten.is_empty()
    }
}

/// Liest die Ausgabe von `ioreg -r -c IOUSBHostDevice -l -w0`. Was unter einem Gerät steht, gehört dazu, bis das nächste kommt.
fn usb_aus(text: &str) -> Vec<Usb> {
    let mut aus: Vec<Usb> = Vec::new();
    for z in text.lines() {
        if let Some((_, r)) = z.split_once("+-o ") {
            if let Some((name, r)) = r.split_once("<class IOUSBHostDevice, id ") {
                let name = name.trim().rsplit_once('@').map_or(name.trim(), |n| n.0);
                aus.push(Usb { id: r.split(',').next().unwrap_or_default().into(), name: name.into(), platten: Vec::new() });
            }
        } else if let Some(g) = aus.last_mut() {
            let wert = |n: &str| z.split_once(&format!("\"{n}\" = \"")).and_then(|(_, r)| r.split('"').next());
            if let Some(w) = wert("USB Product Name") {
                g.name = w.trim().into();
            }
            if let Some(w) = wert("BSD Name").filter(|w| w.starts_with("disk")) {
                g.platten.push(w.into());
            }
        }
    }
    // Was an einem Hub steckt, nennt ioreg zweimal: einmal unter dem Hub und einmal für sich
    let mut einmal: Vec<Usb> = Vec::new();
    for g in aus {
        if !einmal.iter().any(|e| e.id == g.id) {
            einmal.push(g);
        }
    }
    einmal
}

#[cfg(target_os = "macos")]
pub use hier::*;
#[cfg(target_os = "macos")]
mod hier {
    use super::{Usb, usb_aus};
    use crate::pruefen::Erg;
    use std::path::Path;
    use std::process::{Command, Stdio};

    pub fn usb() -> Vec<Usb> {
        let r = Command::new("/usr/sbin/ioreg").args(["-r", "-c", "IOUSBHostDevice", "-l", "-w0"]).stdin(Stdio::null()).output();
        r.map(|r| usb_aus(&String::from_utf8_lossy(&r.stdout))).unwrap_or_default()
    }

    /// Gerät, Ort und Art aller eingehängten Laufwerke
    pub fn mounts() -> Vec<(String, String, String)> {
        let n = unsafe { libc::getfsstat(std::ptr::null_mut(), 0, libc::MNT_NOWAIT) }.max(0) as usize + 8;
        let mut b: Vec<libc::statfs> = Vec::with_capacity(n);
        let n = unsafe { libc::getfsstat(b.as_mut_ptr(), (n * size_of::<libc::statfs>()) as i32, libc::MNT_NOWAIT) };
        unsafe { b.set_len(n.max(0) as usize) };
        let t = |c: &[libc::c_char]| String::from_utf8_lossy(&c.iter().take_while(|&&c| c != 0).map(|&c| c as u8).collect::<Vec<_>>()).into_owned();
        b.iter().map(|s| (t(&s.f_mntfromname), t(&s.f_mntonname), t(&s.f_fstypename))).collect()
    }

    /// Ändert sich, sobald etwas an- oder abgesteckt, geöffnet oder ausgeworfen wird
    pub fn spur() -> String {
        use std::os::unix::fs::MetadataExt;
        let mut da: Vec<_> = std::fs::read_dir("/dev").into_iter().flatten().flatten().map(|e| (e.file_name(), e)).filter(|e| e.0.to_string_lossy().starts_with("disk")).map(|(n, e)| (n, e.metadata().map_or(0, |m| m.ctime()))).collect();
        da.sort();
        format!("{da:?}{:?}", mounts())
    }

    fn diskutil(was: &str, wo: &Path) -> bool {
        Command::new("/usr/sbin/diskutil").arg(was).arg(wo).stdin(Stdio::null()).output().is_ok_and(|r| r.status.success())
    }
    pub fn einhaengen(geraet: &str) -> bool {
        diskutil("mount", Path::new(geraet))
    }

    /// Hängt aus und wirft aus. Das Auswerfen hört auch die Kamera.
    pub fn auswerfen(ort: &Path) -> Erg<()> {
        for _ in 0..3 {
            if diskutil("eject", ort) {
                return Ok(());
            }
            std::thread::sleep(std::time::Duration::from_secs(1));
        }
        Err("Die Karte ist noch in Benutzung. Andere Fenster schließen und nochmal versuchen.".into())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ioreg_lesen() {
        let t = r#"+-o USB2.0 Hub@01100000  <class IOUSBHostDevice, id 0x100000a01, registered, matched, active, busy 0 (12 ms), retain 30>
  | {
  |   "USB Product Name" = "USB2.0 Hub"
  | }
  +-o PIXI Speicher@01120000  <class IOUSBHostDevice, id 0x100000a22, registered, matched, active, busy 0 (3 ms), retain 28>
    | {
    |   "sessionID" = 99
    |   "USB Product Name" = "PIXI Speicher"
    | }
    +-o IOUSBHostInterface@0  <class IOUSBHostInterface, id 0x100000a25, registered, matched, active, busy 0 (2 ms), retain 9>
      +-o PixelOS PIXI Kamera Media  <class IOMedia, id 0x100000a30, registered, matched, active, busy 0 (0 ms), retain 12>
          {
            "BSD Name" = "disk4"
          }
        +-o Untitled 1@1  <class IOMedia, id 0x100000a33, registered, matched, active, busy 0 (0 ms), retain 11>
            {
              "BSD Name" = "disk4s1"
            }
+-o PIXI Speicher@01120000  <class IOUSBHostDevice, id 0x100000a22, registered, matched, active, busy 0 (3 ms), retain 28>
    {
      "USB Product Name" = "PIXI Speicher"
    }
+-o PIXI Rettungsmenue@01130000  <class IOUSBHostDevice, id 0x100000b01, registered, matched, active, busy 0 (3 ms), retain 28>
    {
    }
"#;
        let l = usb_aus(t);
        assert_eq!(l.len(), 3);
        assert_eq!(l[1], Usb { id: "0x100000a22".into(), name: "PIXI Speicher".into(), platten: vec!["disk4".into(), "disk4s1".into()] });
        assert!(!l[0].kamera() && l[1].kamera() && !l[2].kamera() && l[2].name == "PIXI Rettungsmenue");
        assert!(usb_aus("").is_empty());
    }

    /// Nur bei GitHub, mit einem FAT-Abbild: PIXELOS_TEST_MAC=/Volumes/NAME. Wird dabei ausgeworfen.
    #[cfg(target_os = "macos")]
    #[test]
    fn mac_antwortet() {
        println!("USB {:?}", usb());
        assert!(mounts().iter().any(|m| m.1 == "/" && m.2 == "apfs"));
        let Some(o) = std::env::var_os("PIXELOS_TEST_MAC").map(std::path::PathBuf::from) else { return };
        let da = || mounts().into_iter().find(|m| std::path::Path::new(&m.1) == o);
        let (vorher, m) = (spur(), da().expect("eingehaengt"));
        println!("{m:?}");
        assert_eq!(m.2, "msdos");
        assert!(crate::karte::laufwerke().iter().any(|l| l.ort == o && l.fat) && crate::karte::laufwerke().iter().all(|l| l.ort.starts_with("/Volumes")));
        for n in 0..3u8 {
            crate::karte::sichern(&o.join("PROBE.TXT"), &vec![n; 300_000]).unwrap();
        }
        crate::karte::auswerfen(&o).unwrap();
        assert!(da().is_none() && spur() != vorher);
    }
}
