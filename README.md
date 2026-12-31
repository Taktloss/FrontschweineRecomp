# Frontschweine Recompiled

*Frontschweine* (Hogs of War, deutsche PlayStation-Fassung, 2000) als natives PC-Programm, statisch aus **deiner eigenen Disc**
rekompiliert. Kein Emulator, kein BIOS nötig.

> Du brauchst das Originalspiel. Dieses Repository enthält weder Spielcode noch Spieldaten; beides entsteht erst beim Bauen auf
> deinem Rechner. Darum gibt es auch kein fertiges Programm zum Herunterladen.

## Was dazukommt

- Eigenes Startmenü und Menü im Spiel (F10, am Gamepad Select + linker Stick), für Maus, Tastatur und Gamepad
- Modernes Laufen aus Sicht der Kamera (abschaltbar), freie Kamera, Zielen mit Maus oder rechtem Stick
- Tastatur und Maus (WASD), frei belegbar, mit gezeichneter Übersicht der Steuerung
- Breitbild 16:9 und 21:9, höhere Auflösung, HD-Texturen, Original/Verbessert per F3
- Fortsetzen, Intros überspringen, Cheats, bis zu 4 Gamepads
- Aus der Vorlage: Sofort-Laden, schnellere Computergegner, 60-Hz-Modus (ab Werk aus)
- Versuchsweise: Zwischenbilder (noch nicht im Spiel erprobt)

## Installieren (Linux)

Du brauchst die deutsche Fassung **SLES-02767** als `.cue` mit drei `.bin`-Spuren (samt `.sbi`, falls vorhanden).

1. Unter [Releases](../../releases/latest) das Paket herunterladen und entpacken.
2. `./installieren.sh` starten. Es prüft die Werkzeuge, fragt nach Disc und Zielordner und baut das Spiel.

Aus dem Git-Klon: `git clone --recursive https://github.com/Taktloss/FrontschweineRecomp` und dort `./installieren.sh`.

### Steam Deck

Auf dem PC installieren (wie oben), dann im Zielordner `tools/steamdeck.sh` starten. Es packt Spiel, Disc und Spielstände nach
`dist/steamdeck/Frontschweine`. Den Ordner aufs Deck kopieren, oder mit SSH direkt: `tools/steamdeck.sh deck@steamdeck`.
Auf dem Deck im Desktop-Modus in Steam „Steam-fremdes Spiel hinzufügen“, `start.sh` wählen (Dateityp: alle Dateien).
Den Ordner nicht weitergeben, er enthält dein Spiel.

**Stand:** unter Linux (Nobara/Fedora) gespielt. Auf dem Steam Deck selbst und unter Windows noch nicht erprobt.

## Herkunft und Lizenz

- [castanhojfc/HogsOfWarRecomp](https://github.com/castanhojfc/HogsOfWarRecomp) (Grundlage, europäische Fassung)
- [Nero2611/FrontschweineRecomp](https://github.com/Nero2611/FrontschweineRecomp) (deutsche Fassung, Spielanalyse, Verbesserungen)
- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) von Matthew Stanley und dem RetroPortingToolKit-Team
  (liegt in `psxrecomp/`) und [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui)

[PolyForm Noncommercial 1.0.0](LICENSE): nur nicht-kommerzielle Nutzung. Schriften im Menü: siehe `menu/fonts/`.

Inoffizielles Fanprojekt. *Hogs of War* und *Frontschweine* gehören ihren Rechteinhabern, PlayStation ist eine Marke von Sony.
