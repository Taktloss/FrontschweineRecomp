#!/bin/bash
# Packt aus dem fertigen build/ einen Ordner fürs Steam Deck (mit Disc, nur für dich, nicht weitergeben).
#   tools/steamdeck.sh                  Ordner unter dist/steamdeck/Frontschweine anlegen
#   tools/steamdeck.sh deck@steamdeck   zusätzlich per SSH nach ~/Games/Frontschweine aufs Deck kopieren
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
[ -x build/Frontschweine_Recompiled ] || { echo "Erst bauen: ./installieren.sh"; exit 1; }
disc=$(cat build/disc.cfg)
[ -f "$disc" ] || { echo "Disc nicht gefunden: $disc"; exit 1; }
ziel=dist/steamdeck/Frontschweine
rm -rf "$ziel"
mkdir -p "$ziel/disc" "$ziel/saves"

(cd build && tar --exclude=./CMakeFiles --exclude=./CMakeCache.txt --exclude=./_deps --exclude='./*.a' \
    --exclude=./build.ninja --exclude='./.ninja*' --exclude=./cmake_install.cmake --exclude='./psx-runtime_*' \
    --exclude=./overlay_toolchain/compiler.txt --exclude=./disc.cfg --exclude=./bios.cfg --exclude=./autosave.txt \
    --exclude=./psx_last_run_report.json -cf - .) | tar -C "$ziel" -xf -

cp "${disc%/*}"/*.cue "${disc%/*}"/*.bin "$ziel/disc/"
cp "${disc%/*}"/*.sbi "$ziel/disc/" 2>/dev/null || true
cp saves/*.mcd "$ziel/saves/" 2>/dev/null || true

# Pfade dieses Rechners raus, Vollbild an
if [ -f "$ziel/settings.toml" ]; then
    awk '/^\[/{weg = ($0=="[disc]" || $0=="[memcard]")} !weg' "$ziel/settings.toml" |
        sed 's/^fullscreen *=.*/fullscreen        = 1/' > "$ziel/settings.neu"
    mv "$ziel/settings.neu" "$ziel/settings.toml"
fi

cat > "$ziel/start.sh" <<EOF
#!/bin/bash
cd "\$(dirname "\$(readlink -f "\$0")")"
exec ./Frontschweine_Recompiled --disc "\$PWD/disc/$(basename "$disc")" --memcard-dir "\$PWD/saves" "\$@"
EOF
chmod +x "$ziel/start.sh"
echo "Fertig: $PWD/$ziel ($(du -sh "$ziel" | cut -f1))"

if [ -n "${1:-}" ]; then
    ssh "$1" mkdir -p Games/Frontschweine/saves
    # Spielstände auf dem Deck bleiben
    rsync -a --info=progress2 --exclude=/saves "$ziel/" "$1:Games/Frontschweine/"
    rsync -a --ignore-existing "$ziel/saves/" "$1:Games/Frontschweine/saves/"
    echo "Auf dem Deck: ~/Games/Frontschweine/start.sh"
fi
