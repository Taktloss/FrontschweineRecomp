# Frontschweine Recompiled

*Frontschweine* (Hogs of War, deutsche PlayStation-Fassung, 2000) als natives PC-Programm, statisch aus **deiner eigenen Disc**
rekompiliert. Kein Emulator, kein BIOS nötig.

> Du brauchst das Originalspiel. Dieses Repository enthält weder Spielcode noch Spieldaten; beides entsteht erst beim Bauen auf
> deinem Rechner. Darum lädst du kein fertiges Spiel, sondern eine
> Einrichtung, die es baut.

## Was dazukommt

- Eigenes Startmenü und Menü im Spiel (F10, am Gamepad Select + linker Stick), für Maus, Tastatur und Gamepad
- Modernes Laufen aus Sicht der Kamera (abschaltbar), freie Kamera, Zielen mit Maus oder rechtem Stick (auch in Panzern und Geschützen)
- Tastatur und Maus (WASD), frei belegbar, mit gezeichneter Übersicht der Steuerung
- Breitbild 16:9 und 21:9, höhere Auflösung, HD-Texturen, Original/Verbessert per F3
- Fortsetzen, Intros überspringen, Cheats, bis zu 4 Gamepads
- Online zu zweit bis zu viert, über das Netzwerk oder das Internet
- Aus der Vorlage: Sofort-Laden, schnellere Computergegner, 60-Hz-Modus (ab Werk aus)
- Versuchsweise: Zwischenbilder (noch nicht im Spiel erprobt)

## Installieren (Linux und Steam Deck)

Du brauchst die deutsche Fassung **SLES-02767** als `.cue` mit drei `.bin`-Spuren (samt `.sbi`, falls vorhanden), rund
6 GB freien Platz und beim ersten Mal Internet (833 MB Werkzeuge).

1. Unter [Releases](../../releases/latest) `Frontschweine-Setup-x86_64.AppImage` herunterladen und ausführbar machen
   (Rechtsklick → Eigenschaften → Berechtigungen).
2. Starten, „Disc wählen“, „Installieren“. Werkzeuge werden geladen und das Spiel wird auf deinem Rechner gebaut.
3. „Spielen“. Jeder spätere Start des AppImage führt gleich ins Spiel.

Root-Rechte oder Pakete des Systems braucht es nicht. Alles liegt in `~/.local/share/frontschweine` (oder im gewählten
Ordner). Eine neue Fassung des AppImage baut das Spiel neu, Einstellungen und Spielstände bleiben. Die Einrichtung öffnet
sich mit `--setup` erneut. Zum Entfernen den Ordner und `~/.config/frontschweine` löschen.

**Steam Deck:** Das AppImage im Desktop-Modus laden und in Steam als „Steam-fremdes Spiel“ hinzufügen. Installieren geht im
Desktop- oder im Spielmodus, nur mit dem Gamepad. Die SD-Karte findet sich unter „Laufwerk …“.

## Online spielen

Alle brauchen dieselbe Version und die eigene Disc.

1. Einer wählt **Online → Spiel hosten**. Unten steht seine Adresse.
2. Die anderen wählen **Online → Beitreten**, geben die Adresse ein (Tastatur, Maus oder Gamepad) und „Verbinden“.
3. Der Gastgeber verteilt „Spieler 1 bis 4“ auf die Teilnehmer und wählt **Gemeinsam starten**.
4. Im Spiel „Mehrere Spieler“ wählen. In Menüs und Videos steuert der Gastgeber, in der Schlacht nur, wer am Zug ist.

Im selben Netzwerk reicht die Adresse. Über das Internet muss der Gastgeber im Router den **UDP-Port 7777** auf seinen Rechner
weiterleiten (und die Firewall ihn lassen), oder alle sind in einem privaten Netz wie [Tailscale](https://tailscale.com)
oder ZeroTier und nehmen die Adresse daraus. Es gibt keinen Vermittlungsserver, nichts geht an Dritte.

Es zählt der Spielstand des Gastgebers; die Spielstände der anderen bleiben unberührt. Modernes Laufen, freie Kamera und
Mauszielen gehen auch online: Jeder spielt in seinem Zug mit seinen eigenen Einstellungen (Laufen Modern oder Klassisch,
Empfindlichkeit, Umkehren), eingestellt vor dem Start; die anderen sehen dabei seine Kamera. Cheats, 60 Hz, Breitbild,
Sofort-Laden und Intros überspringen sind online aus. Schärfe und Bildeinstellungen wählt jeder selbst.

### Befehlszeile

`git clone --recursive https://github.com/Taktloss/FrontschweineRecomp` (oder das `.tar.gz` aus dem Release) und dort
`./installieren.sh`. Mit `tools/steamdeck.sh` entsteht daraus ein AppImage mit Spiel und Disc (nicht weitergeben).

**Stand:** unter Linux (Nobara/Fedora) gespielt. Die Einrichtung ist in einem nackten Arch-Container ohne Compiler und
ohne Entwicklerpakete geprüft. Auf dem Steam Deck selbst und unter Windows noch nicht erprobt.

## Herkunft und Lizenz

- [castanhojfc/HogsOfWarRecomp](https://github.com/castanhojfc/HogsOfWarRecomp) (Grundlage, europäische Fassung)
- [Nero2611/FrontschweineRecomp](https://github.com/Nero2611/FrontschweineRecomp) (deutsche Fassung, Spielanalyse, Verbesserungen)
- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) von Matthew Stanley und dem RetroPortingToolKit-Team
  (liegt in `psxrecomp/`) und [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui)

[PolyForm Noncommercial 1.0.0](LICENSE): nur nicht-kommerzielle Nutzung. Schriften im Menü: siehe `menu/fonts/`.

Inoffizielles Fanprojekt. *Hogs of War* und *Frontschweine* gehören ihren Rechteinhabern, PlayStation ist eine Marke von Sony.
