#!/bin/bash
# Baut Frontschweine aus der eigenen Disc:  ./installieren.sh [disc.cue] [zielordner]
set -euo pipefail
QUELLE=$(dirname "$(readlink -f "$0")")
"$QUELLE/tools/werkzeuge.sh" --still

fenster=''
if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    for g in kdialog zenity; do command -v $g >/dev/null && { fenster=$g; break; }; done
fi

disc=${1:-}
if [ -z "$disc" ]; then
    case $fenster in
        kdialog) disc=$(kdialog --title "Frontschweine: die .cue deiner Disc" --getopenfilename "$HOME" "*.cue") ;;
        zenity) disc=$(zenity --file-selection --title "Frontschweine: die .cue deiner Disc" --file-filter='*.cue') ;;
        *) read -rep "Pfad zur .cue deiner Disc (SLES-02767): " disc ;;
    esac
fi
[ -f "$disc" ] || { echo "Nicht gefunden: $disc"; exit 1; }
disc=$(readlink -f "$disc")

vorgabe="$HOME/Games/Frontschweine"
ziel=${2:-}
if [ -z "$ziel" ]; then
    case $fenster in
        kdialog) ziel=$(kdialog --title "Wohin soll das Spiel?" --getexistingdirectory "$HOME") && ziel="$ziel/Frontschweine" ;;
        zenity) ziel=$(zenity --file-selection --directory --title "Wohin soll das Spiel?") && ziel="$ziel/Frontschweine" ;;
        *) read -rep "Wohin soll das Spiel? [$vorgabe] " ziel ;;
    esac
fi
ziel=$(readlink -m "${ziel:-$vorgabe}")
mkdir -p "$ziel"
echo "Zielordner: $ziel ($(df -h --output=avail "$ziel" | tail -1 | tr -d ' ') frei, etwa 2 GB nötig)"
if [ "$ziel" != "$QUELLE" ]; then
    tar -C "$QUELLE" --exclude=./.git --exclude=./build --exclude=./disc --exclude=./generated --exclude=./.cache --exclude=./psxrecomp/recompiler/build --exclude=./psxrecomp/.cache -cf - . | tar -C "$ziel" -xf -
fi

cd "$ziel"
export TMPDIR="$ziel/.cache/tmp"
mkdir -p "$TMPDIR"
python3 psxrecomp/psxrecomp_cli.py generate --project-root . --disc "$disc"
python3 psxrecomp/psxrecomp_cli.py rebuild --project-root . --build-dir build --no-pgo
printf '%s\n' "$ziel/disc/Frontschweine (Germany).cue" > build/disc.cfg

apps="$HOME/.local/share/applications"
mkdir -p "$apps"
cat > "$apps/frontschweine.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Frontschweine
Exec="$ziel/build/Frontschweine_Recompiled"
Path=$ziel/build
Icon=$ziel/assets/psxrecomp.png
Categories=Game;
EOF
echo "Fertig. Starten über das Anwendungsmenü oder: $ziel/build/Frontschweine_Recompiled"
