//! Gibt der .exe unter Windows ihr Symbol und ihren Namen. Sonst passiert hier nichts.
fn main() {
    println!("cargo:rerun-if-changed=assets/symbol/symbol.ico");
    if std::env::var_os("CARGO_CFG_WINDOWS").is_some() {
        let mut r = winresource::WindowsResource::new();
        r.set_icon("assets/symbol/symbol.ico").set("FileDescription", "PixelOS Companion").set("ProductName", "PixelOS Companion").set("OriginalFilename", "PixelOS-Companion.exe");
        r.compile().expect("Symbol");
    }
}
