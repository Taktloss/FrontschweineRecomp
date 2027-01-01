#!/bin/bash
# Packt aus dem fertigen build/ ein AppImage fürs Steam Deck (mit Disc, nur für dich, nicht weitergeben).
#   tools/steamdeck.sh                  dist/Frontschweine.AppImage bauen
#   tools/steamdeck.sh deck@steamdeck   zusätzlich per SSH nach ~/Games aufs Deck kopieren
# Beim ersten Start legt das AppImage Spiel, Einstellungen und Spielstände nach ~/.local/share/frontschweine.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
[ -x build/Frontschweine_Recompiled ] || { echo "Erst bauen: ./installieren.sh"; exit 1; }
disc=$(cat build/disc.cfg)
[ -f "$disc" ] || { echo "Disc nicht gefunden: $disc"; exit 1; }

werkzeug=$(command -v appimagetool || ls "$HOME"/.local/bin/appimagetool*.AppImage 2>/dev/null | head -1 || true)
if [ -z "$werkzeug" ]; then
    werkzeug=$PWD/.cache/appimagetool.AppImage
    mkdir -p .cache
    curl -fL -o "$werkzeug" https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
    echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  $werkzeug" | sha256sum -c --quiet
    chmod +x "$werkzeug"
fi

export TMPDIR=$PWD/.cache
mkdir -p "$TMPDIR"
app=dist/AppDir
rm -rf "$app"
mkdir -p "$app/disc" "$app/spiel" "$app/vorgabe/saves" "$app/vorgabe/mods"

(cd build && tar --exclude=./CMakeFiles --exclude=./CMakeCache.txt --exclude=./_deps --exclude='./*.a' \
    --exclude=./build.ninja --exclude='./.ninja*' --exclude=./cmake_install.cmake --exclude='./psx-runtime_*' \
    --exclude=./overlay_toolchain/compiler.txt --exclude=./disc.cfg --exclude=./bios.cfg --exclude=./autosave.txt \
    --exclude=./psx_last_run_report.json --exclude='./*.ini' --exclude=./settings.toml --exclude=./mods/state.toml \
    -cf - .) | tar -C "$app/spiel" -xf -

cp "${disc%/*}"/*.cue "${disc%/*}"/*.bin "$app/disc/"
cp "${disc%/*}"/*.sbi "$app/disc/" 2>/dev/null || true

# Deine Einstellungen und Spielstände als Startwerte, Pfade dieses Rechners raus, Vollbild an
cp build/*.ini "$app/vorgabe/" 2>/dev/null || true
cp build/mods/state.toml "$app/vorgabe/mods/" 2>/dev/null || true
cp saves/*.mcd "$app/vorgabe/saves/" 2>/dev/null || true
if [ -f build/settings.toml ]; then
    awk '/^\[/{weg = ($0=="[disc]" || $0=="[memcard]")} !weg' build/settings.toml |
        sed 's/^fullscreen *=.*/fullscreen        = 1/' > "$app/vorgabe/settings.toml"
fi
date +%s > "$app/stand"

cat > "$app/AppRun" <<EOF
#!/bin/bash
app=\$(dirname "\$(readlink -f "\$0")")
daten=\${XDG_DATA_HOME:-\$HOME/.local/share}/frontschweine
mkdir -p "\$daten"
# Neues AppImage: Programm ersetzen. Einstellungen und Spielstände bleiben.
if ! cmp -s "\$app/stand" "\$daten/stand"; then
    cp -r "\$app/spiel/." "\$daten/" && cp -rn "\$app/vorgabe/." "\$daten/" 2>/dev/null
    cp "\$app/stand" "\$daten/stand"
fi
cd "\$daten"
unset APPIMAGE
exec ./Frontschweine_Recompiled --disc "\$app/disc/$(basename "$disc")" --memcard-dir "\$daten/saves" "\$@"
EOF
chmod +x "$app/AppRun"
cp assets/psxrecomp.png "$app/frontschweine.png"
printf '[Desktop Entry]\nType=Application\nName=Frontschweine\nExec=AppRun\nIcon=frontschweine\nCategories=Game;\n' > "$app/frontschweine.desktop"

ARCH=x86_64 "$werkzeug" --appimage-extract-and-run "$app" dist/Frontschweine.AppImage > dist/appimage.log 2>&1 || { tail dist/appimage.log; exit 1; }
rm -rf "$app" dist/appimage.log
echo "Fertig: $PWD/dist/Frontschweine.AppImage ($(du -h dist/Frontschweine.AppImage | cut -f1))"

if [ -n "${1:-}" ]; then
    ssh "$1" mkdir -p Games
    scp dist/Frontschweine.AppImage "$1:Games/"
    echo "Auf dem Deck: ~/Games/Frontschweine.AppImage"
fi
