#!/bin/sh
# Macht aus dem fertigen Programm „PixelOS Companion.app“, mit Symbol und einfacher Signatur. Läuft nur auf einem Mac.
# mac/paket.sh PROGRAMM ZIELORDNER
set -eu
hier=$(cd "$(dirname "$0")" && pwd)
version=$(sed -n 's/^version = "\(.*\)"/\1/p' "$hier/../Cargo.toml" | head -1)
app="$2/PixelOS Companion.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp "$1" "$app/Contents/MacOS/pixelos-companion"
sed "s/@VERSION@/$version/" "$hier/Info.plist" > "$app/Contents/Info.plist"
satz=$(mktemp -d)/symbol.iconset
mkdir "$satz"
for n in 16 32 128 256 512; do
  sips -z $n $n "$hier/../assets/symbol/symbol.png" --out "$satz/icon_${n}x$n.png" > /dev/null
  sips -z $((n * 2)) $((n * 2)) "$hier/../assets/symbol/symbol.png" --out "$satz/icon_${n}x$n@2x.png" > /dev/null
done
iconutil -c icns "$satz" -o "$app/Contents/Resources/symbol.icns"
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign - "$app"
codesign --verify --strict --verbose "$app"
