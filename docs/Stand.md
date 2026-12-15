# BETONFX – Stand und Übergabe

Diese Notiz ist für eine neue Claude-Code-Sitzung, die direkt auf dem Mac arbeitet.
Sie fasst zusammen, was gebaut ist, welche Entscheidungen feststehen und wie man baut, testet und installiert.

## Arbeitsweise mit dem Nutzer

- Sprache: Deutsch. Kurz erklären, was gebaut wurde und wie man es in **FL Studio (macOS)** testet.
- Nichts pushen und keinen CI-Build auslösen, bevor der Nutzer es ausdrücklich sagt.
- Bei Design-Fragen Optionen als Bilder zeigen und auswählen lassen; nicht einfach drauflos ändern.
- Gestaltung: sowjetische Industrie- und Brutalismus-Ästhetik. **Keine politischen Symbole, keine kyrillische Schrift**, nur englische Beschriftung.
- Nur frei lizenzierte Fonts (Oswald und VT323, beide SIL OFL), keine GPL-Bibliotheken.

## Bauen und installieren auf dem Mac (Hauptaufgabe dieser Sitzung)

Voraussetzungen: Xcode Command Line Tools (`xcode-select --install`) und CMake (`brew install cmake`).
JUCE 8.0.4 wird beim ersten Konfigurieren automatisch geladen (oder liegt als Checkout in `./JUCE`).

```sh
# einmal: Repository holen (Branch mit dem aktuellen Stand)
git clone -b claude/betonfx-plugin https://github.com/benni877/BETONFX.git .

# konfigurieren: nur die Architektur dieses Macs, kopiert die Plugins nach dem Bauen selbst
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBETONFX_COPY_AFTER_BUILD=ON -DBETONFX_BUILD_TESTS=ON

# bauen (VST3 + AU); landet durch COPY_AFTER_BUILD in ~/Library/Audio/Plug-Ins/VST3 und .../Components
cmake --build build --config Release --parallel

# AU-Cache auffrischen, damit Logic/FL die neue AU-Version sieht
killall -9 AudioComponentRegistrar 2>/dev/null || true
```

Lokal gebaute Plugins tragen kein Quarantäne-Attribut, `xattr` ist also nicht nötig. Falls macOS trotzdem meckert:
`codesign --force --deep -s - ~/Library/Audio/Plug-Ins/VST3/BETONFX.vst3` (und ebenso für `BETONFX.component`).

Danach in FL Studio: BETONFX aus dem Slot entfernen und neu einsetzen (oder FL neu starten). FL liest ein Plugin nur beim Laden.

Hilfreich zum schnellen Ansehen ohne FL: das Snapshot-Werkzeug (`-DBETONFX_BUILD_SNAPSHOT=ON`) rendert den Editor in PNGs
(`BETONFX_Snapshot <ordner> [programm]`, `--anim <ordner>` für ein Video aus Einzelbildern).
Eine eigenständige App (JUCE-Format `Standalone`) gibt es noch nicht; sie wäre in `CMakeLists.txt` mit einem Eintrag in `BETONFX_FORMATS` schnell ergänzt.

## Tests

- `build/BETONFX_Tests_artefacts/Release/BETONFX_Tests` – 65 DSP-Prüfungen, müssen alle bestehen.
- pluginval auf Strictness 10 (läuft auch in der CI, `.github/workflows/build.yml`; macOS zusätzlich `auval`).
- Audio-Thread: keine Allokationen und keine Locks (die Tests prüfen das mit).

## Was das Plugin kann

Audio-Effekt (VST3, AU), der eine eingehende Melodie in eine neue verwandelt. Signalfluss:
SLICER (Ringpuffer über 1/2/4 Takte, 8/16/32 Steps, pro Step Slice, Reverse, Repeat 1x/2x/4x, Mute, Tape Stop) →
PITCH (−24..+24 Halbtöne pro Step, Tonart und Skala, Modus DETECT: verfolgt die gespielte Note, Ergebnis immer in der Tonart) →
TIME (Half-Time, Stretch 0,5x–2x, Tape Stop mit Dauer) → GRAIN (eigener Granular-Engine) → SPACE (FDN-Hall mit Freeze, tempo-synchrones Delay mit Ping-Pong).
Dazu RANDOMIZE (immer in der Tonart), Preset-Generator (Bausteine pro Modul, Charakter, Wildness, Locks, Verlauf),
4 frei zuweisbare Makros, Dry/Wet, Output, Bypass pro Modul, Init + 6 Kategorien × 20 Factory-Presets, User-Presets
in `~/Documents/BETONFX/Presets`. Bei gestopptem Transport läuft das Signal unverändert durch.

## Oberfläche: wie sie gebaut ist

Das Aussehen wird **offline gerendert** und im Plugin **live zusammengesetzt** (ähnlich wie bei Softube/UAD):

- `tools/ui/` – die Render-Pipeline (Python 3 mit Pillow, NumPy, SciPy, fontTools). `full2.py` zeichnet das ganze Pult,
  `effects.py`/`combo.py` legen die Realismus-Effekte darüber. `export_ui.sh` rendert vier Durchgänge (statisch / beleuchtet /
  Glas schwarz / Glas weiß), `knobs_export.py`, `reels_export.py`, `rail_export.py` die Filmstreifen,
  `assemble_ui.py` schreibt `Resources/UI/*` und den generierten Header `Source/gui/ConsoleLayout.h`.
  Die Skripte enthalten noch absolute Pfade aus der Design-Umgebung (`/tmp/claude-0/sf/...`); vor dem Neurendern anpassen.
- `Source/gui/Console.*` – die Hauptansicht. Ein Bild in 2× Auflösung (2672 × 1712) ist der fertige Bildschirm. Darauf werden
  Knopf-Filmstreifen, beleuchtete Tasten (Atlas `lit.jpg`), Texte, Zählwerke, Step-Tasten, VU-Nadeln und die Bildschirme gezeichnet.
  Glasflächen bekommen ihr Licht über zwei Karten: **Ergebnis = A + Inhalt × M** (Blitz, Spiegelung, Vignette, Film-Look).
  Unsichtbare Kind-Komponenten (Slider, Buttons) nehmen die Maus. ~4 ms pro Bild bei 30 fps.
- `Source/gui/ConsoleAssets.*` – lädt Bilder und Fonts aus den Binärdaten (`BetonData`).
- Fenster: 1336 × 856 bei 100 %, umschaltbar 150/200 %.
- Monitor-Ansichten: MATRIX (direkt bearbeitbar), SCOPE, RECIPE, PRESETS. Weitere Fenster: Filmstreifen (Slicer), Senderskala (Pitch),
  Bandmaschine (Time), Grain-Schirm, Echo-Lampen (Space).
- Die alte Oberfläche (`MainView`, `BetonLookAndFeel` mit Stil-Varianten, `Textures`, `Widgets`, `StepGrid`) ist noch im Code;
  `BetonLookAndFeel` wird für Popups/Callouts weiter genutzt.

### Feste Design-Entscheidungen

Layout B „Pult“ (Monitorwand oben, 5 Module als Pult, Step-Leiste unten) · graugrüne Platten mit grünem Phosphor ·
Oberfläche S4 (gestrahlt) im Farbton von S1 · Wand B8 (Ölfarbe zweifarbig mit rotem Strich in der Fuge, breiter Rand) ·
Papier-Elemente P1 (in gefräste Vertiefungen eingelassen, auch Monitore, VU, Fenster) · eine weiche Lichtquelle oben links ·
Knöpfe mit Rillen (Bakelit) · Vignette C (Fensterlicht + Objektiv) · Sättigung S1 (−22 %) · Realismus Stufe 2 mit Abnutzung
und Staub wie Stufe 4 · Seitenflächen, Spiegelungen im Glas, kleine Abweichungen · Film-Filter mit Korn und Lichthof.

## Offene Punkte / Ideen

- Rollbalken auf den Röhren animieren (der Nutzer wollte das).
- Grain-Schirm und Echo-Lampen zeigen nachgebildete Aktivität, keine echten Daten aus der DSP.
- Phosphor-Nachleuchten der Matrix ist aus Performance-Gründen aus.
- Eigenständige App (Standalone) zum Testen ohne FL.
- Feedback des Nutzers aus dem ersten Test in FL steht noch aus.
