# Frontschweine: Plan

Basis: [castanhojfc/HogsOfWarRecomp](https://github.com/castanhojfc/HogsOfWarRecomp) (Zweig `frontschweine`), umgestellt auf die
deutsche Disc SLES-02767. Die Werte dafür stammen aus [Nero2611/FrontschweineRecomp](https://github.com/Nero2611/FrontschweineRecomp).

## Gewünscht (gewählt am 31.12.2026)

- Plattformen: Linux, Steam Deck, Windows
- Menü: eigenes Startmenü, Menü im laufenden Spiel, Fortsetzen und Intros überspringen, Belegung und Tastenbilder
- Grafik: schärferes Bild, HD-Texturen und scharfe Schrift, Zwischenbilder, Effekte
- Spielen: moderne Steuerung, Cheats, Online-Mehrspieler, mehr als 2 Controller
- Extras: Mods, Karten-Editor, Veröffentlichung auf GitHub
- Immer: Installationsordner wählen, fehlende Werkzeuge auf Knopfdruck

## Reihenfolge

1. [x] Deutsche Disc: erzeugen, bauen, Menü bis Trainingsmission, Demo-Schlachten
2. [ ] Von Hand spielen: Ton, Videos, Speichern und Laden, Tempo
3. [x] Framework angehoben: MicroMan-Stand `6fb94d03` mit den Änderungen von Nero2611 (`e23b15f`) gemischt
       (Merge `d9eb38e4`).
4. [x] Startmenü und Menü im Spiel: eigenes Menü in `menu/` (siehe unten)
5. [ ] Grafik (interne Auflösung ab Werk 4x; HD-Texturen als Mod vorhanden, noch ungetestet; Zwischenbilder brauchen
       `render_thread` und `offer_frame_generation`; weiche Schatten sind drin, Umgebungsverdeckung fehlt im Framework)
6. [x] Belegung, Tastenhinweise je Gerät, Fortsetzen, Intros überspringen
7. [~] Cheats und Online sind drin (siehe unten). Offen: mehr Controller (prüfen, was das Spiel hergibt), Online zwischen zwei Rechnern
8. [~] Moderne Steuerung: freie Kamera (rechter Stick, Maus), Laufen aus Sicht der Kamera (siehe unten), die Übersicht
       der Steuerung im Menü und Tastatur+Maus-Belegung sind drin.
       Empfindlichkeit und Umkehren stehen im Menü. Zielen mit Maus und rechtem Stick ist drin. Auch in Panzern und Geschützen. Offen: Gyro, Lenkrakete, Test mit echtem Pad
9. [~] GitHub und Einrichtungs-AppImage für Linux/Steam Deck sind drin (siehe unten). Offen: Mods, Windows, Test auf dem Deck
10. [ ] Karten-Editor (Skill `level-editor`; `Maps/` hat je Karte mehrere Dateien: PMG-Familie, POM, PTM, MTM, MMM, GEN)

## Bauen

```bash
python3 psxrecomp/psxrecomp_cli.py generate --project-root . --disc "<Pfad>/Frontschweine (Germany).cue"
python3 psxrecomp/psxrecomp_cli.py rebuild --project-root . --build-dir build --no-pgo
```

## Einrichtungs-AppImage (`setup/`, `tools/setup-appimage.sh`)

- `setup.cpp` ist die Oberfläche (Aussehen aus `menu/`), `install.py` prüft die Disc, lädt die Werkzeuge
  (`cmake-clang-v1` 1.0.14, fest mit Prüfsumme), erzeugt, baut und kopiert. `AppRun` startet ein fertiges Spiel direkt.
- Im AppImage liegt nur, was in git liegt, dazu Python und `make`. Kein Spielcode, nichts von der Disc.
- Im Zielordner: das Spiel oben, `quelle/` (mit Kopie der Disc), `werkzeuge/`, `installation.log`. Rund 3,3 GB.
- Gebaut wird gegen das Sysroot der Werkzeuge; FreeType und OpenSSL des Systems sind abgeschaltet, sonst hängt das
  Ergebnis am Rechner.
- Geprüft im Arch-Container ohne Compiler und `/usr/include`. Ungeprüft: Steam Deck, echtes Gamepad.

## Testen

Bauen mit `-DPSX_DEBUG_TOOLS=ON`, starten mit `PSX_DEBUG_SERVER=1 ... --headless --no-launcher --debug-port 4477`,
steuern mit `tools/spiel.py`. Die Karte „Krabbeldecke“ ist mit Absicht knallbunt, kein Grafikfehler.

## Menü (`menu/`)

- Startmenü ersetzt den recomp-ui-Launcher, Menü im Spiel ist ein eigener `psx_menu_set_provider`. Eingehängt nur über
  Compile-Definitionen in `CMakeLists.txt`; Framework und recomp-ui sind dafür nicht geändert.
- Im Spiel: F10, Ctrl+L oder Select + linker Stick gedrückt. F3 wechselt „Original“/„Verbessert“.
- `menu.ini` neben dem Programm merkt Sprache, Lautstärke und Darstellung. `PSX_OLD_MENU=1` zeigt das alte Menü.
- Tests: `cmake -S menu/tests -B <Ordner> && cmake --build <Ordner> && ctest --test-dir <Ordner>`; `bilder <Ordner>` malt alle Seiten.
- „Zum Startmenü“ startet das Programm neu (die Rückkehr im selben Lauf hat das Framework nur mit Netzwerkspiel).
- `SIGTERM` (so beendet Steam) speichert im Spiel wie das Schließen des Fensters.
- Ungeprüft: echtes Gamepad, Steam Deck, Ton mit den Ohren.

## Kamera (SLES-02767, Kampfmodul)

- `0x8005C2D4` kopiert je Bild das Kameraziel (`*0x8007764C`) in die Kamera (`0x801036B0` in der Trainingsmission).
- Ziel: `+0x14` Zeiger auf das Auge, `+0x7C` Schwein (x, Höhe, z als 16 Bit), `+0x9C` Modus (4 = folgt), `+0xA0/+0xA4` Neigung/Drehung.
- Kamera: `+0x334` Auge (3 Worte), `+0x340` Neigung, `+0x344` Drehung (4096 = Vollkreis). `0x8005E230` baut die Ansicht.
- 60 Hz ist ab Werk aus (Mod-Seite).

## Schlacht: Adressen (SLES-02767)

- Schlachtverwalter `*0x800F6F08` (zwischen den Schlachten 0): `+0x42C` Zuglänge und `+0x468` verstrichene Zeit
  (Hundertstel), `+0x49C` laufender Zug, darin `+0x0C` das Schwein am Zug.
- Teams `0x8002B5B8`, je `0x26C`: `+0x01` Schweine, `+0x16` Beförderungspunkte (16 Bit), `+0x19` nächste Mission,
  `+0x264` 1 = von einem Menschen gesteuert.
- Schwein: `+0x5C` Leben (mal 128), `+0xC8` Drehung, `+0x290` Neigung der Waffe (16 Bit, oben positiv, -1023..1024),
  `+0x1B4` Inventar (je 12 Byte: Waffe, Anzahl), `+0x268` Einträge darin, `+0x26C` 0 = zu Fuß, `+0x274` Waffe in der Hand,
  `+0x278` deren Anzahl, `+0x280`/`+0x304` 1 = zielt, `+0x36C` Eintrag im Team.
- `0x800A5204(Schwein, Schritt)` neigt die Waffe mit den Grenzen des Spiels, `0x800A5994` dreht zu Fuß.
- `0x800A1F08(Schwein, Schaden*128, Art)` zieht Leben ab. `0x800A4140`/`0x800A4150` zählen die Munition herunter.
- Kameramodus 14 = Zielfernrohr (L1 gehalten).
- Waffennummern (Auswahl): 4 Säbel, 7 Gewehr, 15 Raketenwerfer, 16 Lenkrakete, 19 Granate, 28 Mörser.
- Eingebaute Teamnamen (geprüft bei `0x80076838`, nicht ausprobiert): „MARDY PIGS“ (Team „TEAM LARD“),
  „PRYING PIGS“ und „WATA PORK“ (spielen Filme ab). Nur Spielereien.

## Cheats und Zielen (`mods/plugins/cheats.c`, `camera_look.c`)

- Seite „Cheats“ im Menü, alles ab Werk aus, nur für Teams von Menschen. Zeit, Leben, Munition wirken in der Schlacht
  und werden nicht gespeichert; Punkte und Mission ändern den Spielstand, sobald man speichert.
- Die Mission wird nur beim Umstellen im laufenden Spiel gesetzt, und erst zwischen zwei Schlachten.
- Zielen schreibt Drehung und Neigung direkt, solange ein Mensch eine Waffe hält. Geprüft: Gewehr mit Zielfernrohr
  trifft, der Raketenwerfer fliegt in die gezielte Richtung.
- Ungeprüft: Ertrinken mit „unverwundbar“.

## Zielen in Fahrzeugen und Geschützen

- Schwein: `+0x26C` 3 = im Fahrzeug, 4 = im Geschütz/Unterstand, `+0xC4` Zeiger auf das Objekt.
- Fahrzeug (vtable `0x80082838`): Art `+0xD4` (1 und 3 mit Kanone, 3 = Panzer, 4 = Transporter ohne), Rohrneigung
  `+0x158` (0..0x400), wartende Drehung: `+0xF0` Bits 4/8, Wert `+0x11C/+0x120`.
- Geschütz (vtable `0x800F7540`): Art `+0x104` (0 = Geschütz, Neigung 0..0x200; 3 = MG-Stand, ±0x200; 4 = Unterstand),
  Neigung `+0x112`. Art 2 lässt sich auch im Original nicht drehen.
- `0x800A5994(Schwein, Schritt)` dreht (Fahrzeug nimmt die Hälfte und erst beim nächsten Fahrzeug-Takt, Geschütz ein
  Viertel sofort), `0x800A5204` neigt. Beide ruft die Mod aus der Steuerung (`0x800D1A68`) auf.
- Neigen geht erst, wenn im Waffenmenü (Kreis) die Waffe des Fahrzeugs gewählt ist, wie im Original.
- In Fahrzeugen mit Kanone und drehbaren Geschützen zielen Maus und rechter Stick, sonst bleiben sie freie Kamera.
- Geprüft (offline, Testeingabe statt echter Maus): Panzer und Geschütz drehen und neigen, MG-Stand dreht, Schuss
  aus dem Geschütz. Ungeprüft: Neigung MG-Stand, Fahrzeugart 1, online, echte Maus/Stick im Fenster.
- Nicht gemacht: Lenkrakete, Luftschlag, Fallschirm.
- Testweg: Kartenname vor „Trainieren? Ja“ umbiegen (Zeiger `0x80028078` auf z. B. `0x800100e8` = OASIS mit Panzern,
  `0x800100e0` = GUNS mit Geschützen, `0x8001014c` = SNAKE mit MG-Stand), Schwein neben das Objekt setzen
  (`*(Schwein+0x14)`), Dreieck. `HM_TEST_LOOK` wirkt im Debug-Build auch ohne Netz.

## Laufen und Übersicht (`camera_look.c`, `menu/hm_diagram.inc`)

- Option `walk` der freien Kamera: `modern` (ab Werk) oder `classic` (genau wie vorher). Braucht nach `generate` die
  beiden Einsprünge `0x800B341C` und `0x800D1A68` (`game.toml`, `mod_function_entry_funcs`).
- `0x800D1A68` steuert das Schwein am Zug; davor werden Tasten und Sticks umgeschrieben und das Schwein gedreht.
  Zug `+0x118` = Controller. Tasten des Spiels: `*0x800F6F08 + 0x3D4`, Sticks ab `+0x3D8` (lx, ly, rx, ry).
- `0x800B341C` liefert der Kamera (Aufrufer in `0x80095000..0x8009A000`) die Blickrichtung des Schweins; dort kommt
  die Richtung des Spielers zurück, damit die Kamera beim Umdrehen stehen bleibt.
- Die ursprüngliche Steuerung gilt mit Waffe in der Hand, in der Ich-Sicht (L1), in Fahrzeugen und Geschützen.
- Zustand in `*0x800F6F08 + 0x4B0`: 6 läuft, 8 Pause, 10 Waffenmenü, 11 Sprung.
- Namen der Tasten laut Seite „Steuerung“ des Spiels: Viereck springen, Kreis Menü, Kreuz Aktion & Feuer, Dreieck
  abbrechen sowie betreten/verlassen, L1 Kamera, R1 höher, R2 tiefer zielen, Start Pause. L2 und Select: nichts.
- Geprüft: Richtungen bei Kamerawinkeln 0/90/180/270, schräge Stickwinkel, Sprünge, Waffe ziehen und schießen,
  „klassisch“, zweiter Controller-Weg, im Fenster mit Tastatur und Maus, Umschalten im laufenden Spiel.
- Ungeprüft: echtes Gamepad (auch der Gerätewechsel der Übersicht am laufenden Spiel), Fahrzeuge, Geschütze,
  Fallschirm, Wasser, Spielgefühl.

## Veröffentlichung

- Lizenz PolyForm Noncommercial (Vorlage und psxrecomp), Nennungen übernehmen.

## Lokale Änderungen am Framework

- `recompiler/lib/rabbitizer/*/generated/` ergänzt (fehlte in der Vorlage, ohne sie baut der Recompiler unter Linux nicht).
- `runtime/src/main.cpp`: `keybinds.ini` wird im Ordner des Programms gesucht (unter Linux wurde sie nie gelesen).

`runtime/src/psx_netplay.c` und `main.cpp`: `psx_netplay_set_pad_router` (ein Pad geht reihum, ohne Multitap),
`psx_netplay_set_extra_input` (zusätzliche Eingaben des Spiels je Tick, nur Delay-Sync).

`psx_mod_set_port_pads(port, ids, count)` (`main.cpp`, `mod_plugins.h`): ein Port liest die genannten Gamepads statt
seines eigenen; Belegung, Totzonen und Vibration bleiben. Dazu öffnet Back+L3 das Menü auch auf diesen Pads.

## Mehrere Gamepads (`menu/hm_pads*.{h,cpp}`)

- Das Spiel reicht einen Controller herum: in der Schlacht liest es nur Port 1. Bis zu 4 Spieler.
- Seite Steuerung → Spieler und Gamepads. „Nur wer am Zug ist“ ist aus (Vorgabe: jedes Gamepad).
- Offen: Die Teamplätze werden nicht geleert. Nach einem Mehrspielerspiel können in der Kampagne alte
  „Menschen“-Teams stehen bleiben; mit eingeschalteter Option steuert dann nur das Pad von Spieler 1.
- Test-Pads (nur Debug-Build): `PSX_TEST_PADS=<Datei>`.

## Online (`menu/hm_room.*`, `menu/hm_netgame.*`)

- Aus dem Framework: recomp-net im **Delay-Sync** (nur Eingaben, jeder rechnet alles), ab 3 Teilnehmern der Gastgeber
  als Verteiler, Speicherkarten des Gastgebers an alle (Gäste in `saves/netplay/`), Prüfsummen je Bild mit Abbruch bei
  Abweichung. Kein Rollback (Rundenspiel), kein Lobbyserver, kein ICE (`RNET_ENABLE_ICE=OFF`).
- Eigenes: Raum vor dem Start (UDP 7777, derselbe Port wie im Spiel), Zuordnung Spieler → Teilnehmer, Verzögerung aus
  der gemessenen Laufzeit.
- Das Spiel liest ein Pad für alle: `psx_netplay_set_pad_router` legt das des Teilnehmers am Zug auf Port 1
  (Reihenfolge der Menschen-Teams wie bei den Gamepads), sonst das des Gastgebers.
- `MAX_PLAYERS 4` sind nur die Plätze im Netz; offline bleibt `players = 2`.
- Alle Mods außer reiner Darstellung sind online aus (Vorgabe des Frameworks ohne `content_negotiation`).
- Ausnahme seit 0.5.0: freie Kamera, Mauszielen, modernes Laufen (`camera_look.c`). Jeder schickt je Tick 11 Bytes mit
  seinem Pad (Flags, Maus, beide Sticks, Empfindlichkeit schon eingerechnet; `psx_netplay_set_extra_input`), es gilt
  der Teilnehmer am Zug. Die Haken laufen online als Netplay-Haken des Spiels, Zeit zählt in Ticks, Sinus/Arkustangens
  rechnen mit eigenen Reihen (libm kann je Rechner abweichen). Einstellungen übergibt das Startmenü vor der Partie.
- Nach der Partie startet das Programm neu und sagt im Startmenü, warum sie endete.
- Test: `tools/netztest.py` (Bau mit `PSX_DEBUG_TOOLS`, Xvfb, Umweg mit 40 ms je Richtung).
  Geprüft auf einem Rechner: 2 Teilnehmer bis in die Schlacht mit Wechsel des Zugs, 3 Teilnehmer bis zum Titel,
  Abbruch bei geändertem Speicherbyte, Trennen. Ungeprüft: zwei echte Rechner, Internet, Steam Deck, 4 Teilnehmer,
  ganze Partie bis zum Ende und Speichern danach.
  0.5.0 mit 2 Teilnehmern: Kamera mit Stick und Maus, modernes Laufen, Mauszielen, Züge beider Seiten, Eingaben des
  nicht Aktiven wirkungslos, keine Abweichung bis Tick 23000, Gegenprobe bricht ab. Ungeprüft: echte Maus im Fenster,
  Laden eines Zwischenstands online, „Klassisch“ online.
- Direktstart per Befehlszeile (`NETZ_DIREKT=1`) zeigt beim Boot eine einzelne Abweichung bei Tick 586, auch ohne die
  Änderungen von 0.5.0; über den Raum nicht. Ursache offen.

## Weiche Schatten

Seite Bild → „Weiche Schatten“ (`shadows=soft` in `menu.ini`), ab Werk aus, wirkt sofort, bei „Original“ (F3) aus.

- Das Spiel zeichnet Schatten nur unter Schweinen: 32×32-Kachel bei Seite `0x5d` (168,96), Palette (784,234),
  GP0 `0x2E`, abziehend (Art 2), Farbe `0x303030`; an Geländekanten in mehrere Vierecke geteilt. Bäume haben keine.
- Der GL-Zeichner erkennt die Kachel (`gl_renderer_set_blob_shadow`, Werte in `menu/hm_look.cpp`) und zeichnet statt
  der Texel eine runde, weich auslaufende Scheibe. Größe wie im Original. Nur Bild, der Gast merkt nichts.
- Gesehen: Trainingsmission (Schnee und Gras), Demo-Schlachten (gleiche Kachel). Grafikzeit 0,14 ms mit und ohne.
- Ungeprüft: Umschalten im laufenden Spiel mit F3/Menü (nur Neustart und Menütests), Fahrzeuge, Wasser,
  Zwischenbilder, Breitbild 21:9, Steam Deck, Windows.
- Nicht gebaut: Schatten unter Bäumen und Kisten, Umgebungsverdeckung (bräuchte Haken ins Spiel bzw. Tiefe).

## Zwischenbilder

Seite Bild → „Zwischenbilder (Versuch)“, Vorgabe aus, gilt ab Neustart (`render_thread` + `frame_generation`).
**Nie im Spiel gelaufen oder gemessen.** Offen: HUD, Namensschilder (Sprites werden nicht interpoliert),
Karte, Kameraschnitte, freie Kamera, Mauszielen, Bildabstände, Kosten.

`runtime/src/gpu_gl_renderer.c`: `gl_renderer_set_blob_shadow` (allgemein: eine abziehende Schattenkachel als weiche
Scheibe zeichnen).

## Stand am 01.01.2027 (Pause)

- Veröffentlicht: 0.6.1 (github.com/Taktloss/FrontschweineRecomp). Release entsteht durch eine Marke `v*`.
- Gespielt wird mit dem Einrichtungs-AppImage (`~/Schreibtisch/`), installiert in `~/.local/share/frontschweine`.
  `build/` ist gelöscht und entsteht mit `generate` + `rebuild` neu.
- Zweig `frontschweine` (nur lokal) hat die alte Geschichte mit der Vorlage; nie veröffentlichen.
- Die alten Spielstände in `saves/` unterscheiden sich von denen der Installation.
- 0.6.1: Bei nur einem Gamepad und Spieler 1 = Tastatur kam das Pad im Spiel nicht an (die freie Kamera ging noch,
  sie liest es selbst). Ungeprüft mit echtem Pad.

Als Nächstes: Gamepad nach dem Update, Steam Deck, Online zu zweit, Zwischenbilder (alles der Nutzer).
Offen: Windows, Mods im Menü, Karten-Editor, Lenkrakete/Luftschlag/Fallschirm mit der Maus, Cheats und 60 Hz online.
