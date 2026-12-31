#!/bin/bash
# SPDX-License-Identifier: MIT
# Prüft, ob alle Programme zum Bauen da sind, und installiert fehlende auf Knopfdruck. / Checks the build tools and installs missing ones.
#   werkzeuge.sh             prüfen; fehlt etwas, erst fragen (Fenster oder Terminal), dann installieren
#   werkzeuge.sh --pruefen   nur nachsehen (auch --check). Rückgabe 1, wenn etwas Nötiges fehlt
#   werkzeuge.sh --fenster   immer mit Fenster, für den Doppelklick
#   werkzeuge.sh --still     nichts sagen, wenn alles da ist, für Bauskripte
#   werkzeuge.sh --fuer X    auch den Abschnitt [X] der Liste, etwa windows (auch --for)
# Die Liste steht daneben in werkzeuge.txt. Ohne Zustimmung wird nichts installiert, das Passwort fragt das System selbst ab.
set -o pipefail # kein -u: die alte bash von macOS stört sich dann an leeren Listen
ORDNER=$(dirname "$(readlink -f "$0")")
MODUS=fragen FENSTER='' STILL='' FUER=''
while [ $# -gt 0 ]; do
  case $1 in
    --pruefen|--check) MODUS=pruefen ;;
    --fenster) FENSTER=1 ;;
    --still) STILL=1 ;;
    --fuer|--for) FUER=${2:-}; shift ;;
    -h|--help) sed -n '3,9p' "$0" | cut -c3-; exit ;;
    *) echo "Unbekannt / unknown: $1"; exit 2 ;;
  esac
  shift
done
case ${LC_ALL:-${LC_MESSAGES:-${LANG:-}}} in de*) DE=1 ;; *) DE='' ;; esac
t() { [ -n "$DE" ] && printf '%s' "$1" || printf '%s' "$2"; }
[ -t 0 ] && [ -t 1 ] || [ "$MODUS" = pruefen ] || FENSTER=1
GUI=''
if [ -n "$FENSTER" ] && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
  for g in kdialog zenity; do command -v $g >/dev/null && { GUI=$g; break; }; done
fi
[ -n "$FENSTER" ] && [ "$(uname)" = Darwin ] && GUI=mac
TITEL=$(t 'Werkzeuge zum Bauen' 'Build tools')

zeigen() { # Text
  echo "$1"
  case $GUI in
    kdialog) kdialog --title "$TITEL" --msgbox "$1" ;;
    zenity) zenity --info --no-markup --title "$TITEL" --width 480 --text "$1" ;;
    mac) osascript -e 'on run a' -e 'display dialog (item 1 of a) with title (item 2 of a) buttons {"OK"} default button 1' -e 'end run' "$1" "$TITEL" >/dev/null ;;
  esac 2>/dev/null
}
fragen() { # Text
  case $GUI in
    kdialog) kdialog --title "$TITEL" --yes-label "$(t Installieren Install)" --no-label "$(t Abbrechen Cancel)" --yesno "$1" 2>/dev/null ;;
    zenity) zenity --question --no-markup --title "$TITEL" --width 480 --ok-label "$(t Installieren Install)" --cancel-label "$(t Abbrechen Cancel)" --text "$1" 2>/dev/null ;;
    mac) osascript -e 'on run a' -e 'display dialog (item 1 of a) with title (item 2 of a) buttons {item 4 of a, item 3 of a} default button 2 cancel button 1' -e 'end run' "$1" "$TITEL" "$(t Installieren Install)" "$(t Abbrechen Cancel)" >/dev/null 2>&1 ;;
    *) [ -t 0 ] || return 1 # niemand da, der zustimmen könnte
       echo "$1"; local antwort; read -rp "$(t 'Jetzt installieren? [j/N] ' 'Install now? [y/N] ')" antwort; [[ $antwort =~ ^[jJyY] ]] ;;
  esac
}

# shellcheck source=/dev/null
ART=$(. "${WERKZEUGE_OS:-/etc/os-release}" 2>/dev/null; echo " ${ID:-} ${ID_LIKE:-} ")
case $ART in
  *' arch '*) SPALTE=4 HOLEN=(pacman -S --needed --noconfirm) ;;
  *' debian '*|*' ubuntu '*) SPALTE=3 HOLEN=(apt-get install -y) ;;
  *' fedora '*) SPALTE=2 HOLEN=(dnf install -y) ;;
  *) SPALTE=0 HOLEN=() ;;
esac
SUDO='sudo '
[ "$(uname)" = Darwin ] && { SPALTE=6 HOLEN=(brew install) SUDO=''; }

da() { # Prüfung aus Spalte 1
  local was=${1#*:}
  case $1 in
    befehl:*) command -v "$was" >/dev/null || [ -x "$HOME/.cargo/bin/$was" ] ;;
    paket:*) pkg-config --exists "$was" 2>/dev/null ;;
    python:*) python3 -c "import $was" >/dev/null 2>&1 ;;
    datei:*) compgen -G "$was" >/dev/null ;;
    sh:*) bash -c "$was" >/dev/null 2>&1 ;;
    *) echo "werkzeuge.txt: $1" >&2; exit 2 ;;
  esac
}

pruefen() {
  PAKETE=() NOETIG=() ZUSATZ=() OHNE=()
  local pruefung fedora debian arch zweck brew teil=''
  while IFS='|' read -r pruefung fedora debian arch zweck brew; do
    [[ $pruefung = \[*\] ]] && { teil=${pruefung:1:${#pruefung}-2}; continue; }
    [[ -z $pruefung || $pruefung = \#* ]] && continue
    [[ -z $teil || $teil = "$FUER" ]] || continue
    local extra=''; [[ $pruefung = \?* ]] && { extra=1; pruefung=${pruefung#\?}; }
    da "$pruefung" && continue
    local paket=''
    case $SPALTE in 2) paket=$fedora ;; 3) paket=$debian ;; 4) paket=$arch ;; 6) paket=$brew ;; esac
    local zeile="${zweck}${paket:+ ($paket)}"
    [ -n "$extra" ] && ZUSATZ+=("$zeile") || NOETIG+=("$zeile")
    if [ -n "$paket" ]; then
      # shellcheck disable=SC2206  # eine Spalte darf mehrere Pakete nennen
      for p in $paket; do [[ " ${PAKETE[*]} " = *" $p "* ]] || PAKETE+=("$p"); done
    else OHNE+=("$zweck"); fi
  done < "${WERKZEUGE_LISTE:-$ORDNER/werkzeuge.txt}"
}
liste() { printf '  • %s\n' "$@"; }

pruefen
if [ $((${#NOETIG[@]} + ${#ZUSATZ[@]})) = 0 ]; then
  [ -n "$STILL" ] || zeigen "$(t 'Alle Werkzeuge sind da.' 'All tools are installed.')"; exit 0
fi
# Ein Bauskript soll wegen Dingen, die nicht nötig sind, nicht jedes Mal fragen
[ -n "$STILL" ] && [ ${#NOETIG[@]} = 0 ] && exit 0
TEXT=''
[ ${#NOETIG[@]} -gt 0 ] && TEXT+="$(t 'Zum Bauen fehlt noch:' 'Still needed for building:')"$'\n'"$(liste "${NOETIG[@]}")"$'\n'
[ ${#ZUSATZ[@]} -gt 0 ] && TEXT+="$(t 'Nicht unbedingt nötig, fehlt aber:' 'Optional, but missing:')"$'\n'"$(liste "${ZUSATZ[@]}")"$'\n'
[ ${#OHNE[@]} -gt 0 ] && TEXT+="$(t 'Dafür ist hier kein Paket bekannt, bitte selbst installieren:' 'No package known here, please install by hand:')"$'\n'"$(liste "${OHNE[@]}")"$'\n'
BEFEHL="$SUDO${HOLEN[*]} ${PAKETE[*]}"
# Fehlt nur Zusätzliches, darf ein Bauskript weiterlaufen
FERTIG=0; [ ${#NOETIG[@]} -gt 0 ] && FERTIG=1

if [ "$MODUS" = pruefen ]; then
  printf '%s' "$TEXT"; [ ${#PAKETE[@]} -gt 0 ] && printf '\n  %s\n' "$BEFEHL"; exit $FERTIG
fi
if [ ${#PAKETE[@]} = 0 ]; then zeigen "$TEXT"; exit $FERTIG; fi
if [ -e /run/ostree-booted ] || [[ $ART = *' steamos '* ]]; then
  zeigen "$TEXT"$'\n'"$(t 'Dieses System ist schreibgeschützt. Bitte in Distrobox oder Toolbox bauen, dort dieses Skript erneut starten.' 'This system is read-only. Please build inside Distrobox or Toolbox and run this script there.')"; exit $FERTIG
fi
if [ $SPALTE = 6 ] && ! command -v brew >/dev/null; then
  zeigen "$TEXT"$'\n'"$(t 'Zum Installieren wird Homebrew gebraucht: https://brew.sh' 'Installing needs Homebrew: https://brew.sh')"; exit $FERTIG
fi
fragen "$TEXT"$'\n'"$(t 'Diese Pakete werden installiert:' 'These packages will be installed:') ${PAKETE[*]}" || {
  printf '%s\n%s\n\n  %s\n' "$TEXT" "$(t 'Nichts installiert. Von Hand geht es so:' 'Nothing installed. To do it by hand:')" "$BEFEHL"; exit $FERTIG; }

if [ "$(id -u)" = 0 ] || [ $SPALTE = 6 ]; then ALS=(); elif [ -n "$GUI" ] && command -v pkexec >/dev/null; then ALS=(pkexec); else ALS=(sudo); fi
if [ $SPALTE = 3 ]; then "${ALS[@]}" sh -c 'apt-get update; exec "$@"' _ "${HOLEN[@]}" "${PAKETE[@]}"; else "${ALS[@]}" "${HOLEN[@]}" "${PAKETE[@]}"; fi
STATUS=$?
pruefen
if [ ${#NOETIG[@]} = 0 ] && [ $STATUS = 0 ]; then
  zeigen "$(t 'Fertig, alles Nötige ist da.' 'Done, everything needed is installed.')"; exit 0
fi
TEXT="$(t 'Das Installieren hat nicht ganz geklappt.' 'The installation did not fully succeed.')"$'\n'
[ ${#NOETIG[@]} -gt 0 ] && TEXT+="$(liste "${NOETIG[@]}")"$'\n'
zeigen "$TEXT"$'\n'"$(t 'Von Hand:' 'By hand:') $BEFEHL"
[ ${#NOETIG[@]} = 0 ]
