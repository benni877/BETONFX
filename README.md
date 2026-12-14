# BETONFX

Audio-Effekt-Plugin (VST3 + AU) mit JUCE/C++. Es baut eine eingehende Melodie zu einer neuen, eigenständigen Melodie um: zerschneiden, umsortieren, transponieren (in der Tonart), dehnen, körnen und in einen Raum stellen.

![BETONFX](docs/screenshot.png)

Optik: Beton, Brutalismus und Industrie-Ästhetik. Die Wand aus Schalbeton hat Schalungsfugen, Ankerlöcher und Rostspuren unter den Schrauben. Dazu kommen Bakelit-Drehknöpfe, Kippschalter, Step-Tasten mit Glühlampen, analoge VU-Meter, ein Tonband-Fenster und polierte Metall-Typenschilder. Alle Beschriftungen sind englisch, in Schablonenschrift.

**Standard-Look:**
- glatter heller Sichtbeton
- Chicken-Head-Drehknöpfe
- Wippschalter (rot, I/O)
- beleuchtete Step-Tasten
- runde Lampenlinsen
- schwarz emaillierte Typenschilder
- schwarze Zählwerkwalzen
- cremefarbene VU-Skalen
- schwarzes Logo mit rotem Band
- Schablonenschrift

Für jedes dieser 10 Elemente gibt es 4 Varianten. Sie werden im Plugin-Zustand gespeichert (siehe `BetonLookAndFeel::StyleElement`). `BETONFX_Snapshot --variants <ordner>` rendert alle Varianten zum Vergleich.

**Bewegte Details:**
- Die Lauflampe der Step-Matrix leuchtet nach wie eine Glühbirne.
- Beim Würfeln läuft ein Lichtlauf über alle Lampen, und die Zählwerke rollen auf die neuen Werte.
- Kippschalter klappen, Lampen glühen auf und kühlen langsam ab.
- Die VU-Zeiger schwingen mit Feder-Masse-Physik und leichtem Überschwingen.
- Die Tonbandspulen drehen sich mit dem Lesekopf: rückwärts bei Reverse-Steps, langsamer bei Half-Time, sie bremsen beim Tape-Stop.
- Drehknöpfe drehen sich beim Preset-Wechsel sichtbar auf ihre neue Stellung.
- Ockerfarbene Bögen zeigen, wohin ein Makro einen Regler gerade schiebt.

---

## Signalkette

```
Eingang ─┬─► [01 SLICER] ─► [02 PITCH] ─► [04 GRAIN] ─► [05 SPACE: Delay → Reverb] ─┬─► Dry/Wet ─► Output
         │       ▲ [03 TIME] steuert den Lesekopf des Puffers                          │
         └──────────── Dry-Signal (latenzkompensiert, 50 ms) ──────────────────────────┘
```

| Modul | Was es tut | Technik |
|---|---|---|
| **01 SLICER** | Ringpuffer nimmt laufend die letzten 1/2/4 Takte auf und teilt sie in 8/16/32 Steps. Pro Step gibt es diese Einstellungen: Quell-Slice, Reverse, Repeat (1x/2x/4x), Mute. | Läuft synchron zur Host-Playhead. Steht der Transport, läuft eine interne Uhr weiter. Crossfades von 1–5 ms. Liegt ein Slice in der Zukunft, kommt er aus dem vorigen Durchlauf. |
| **02 PITCH** | Pro Step ein Offset von −24 bis +24 Halbtönen. Tonart und Skala wählbar (Dur, Moll, Dorisch, Phrygisch, Harm. Moll, Pentatonik Dur/Moll, Chromatisch). | Eigener granularer Pitch-Shifter mit WSOLA-Ausrichtung. **DET (Standard):** Ein Pitch-Tracker misst alle 10 ms den gespielten Ton im 50-ms-Vorlauf des Shifters. Jeder Ton landet als *Ton + Offset* exakt auf einem Ton der Tonart, auch wenn er mitten im Step wechselt. Die natürliche Intonation bleibt, Verstimmungen durch Stretch werden herausgerechnet. **INT:** feste Intervalle ohne Tonerkennung, für Drums oder Akkorde. |
| **03 TIME** | Half-Time, Stretch 0.5x–2x, Pitch-Lock, Tape-Stop per Knopf oder pro Step. | Wirkt direkt auf den Lesekopf des Ringpuffers. |
| **04 GRAIN** | Korngröße 10–500 ms, Dichte, Scatter, Pitch-Jitter (optional in der Skala), Stereo-Breite, Mix. | Bis zu 64 Körner aus einem 4-s-Puffer. |
| **05 SPACE** | Sync-Delay mit Feedback und Ping-Pong. Reverb mit Size, Decay, Damping und Freeze. | Delay mit Sättigung im Feedback. Der Reverb ist ein FDN mit 8 Delay-Leitungen. |
| **06 MACRO** | 4 Makros, jeder mit bis zu 4 Zielen und Tiefe ±100 %. | Lock-frei über Atomics. |

**Global:**
- RANDOMIZE mit Stärke 0–100 %, bleibt immer in der Tonart.
- Dry/Wet, Output-Gain, Bypass pro Modul, Host-Bypass.
- Alle rund 240 Parameter sind automatisierbar.

**Qualität:**
- Im Audio-Thread gibt es keine Allokation und keine Locks; ein Test prüft das.
- Gain, Mix, Feedback, Delay-Zeit, Reverb-Größe und Stretch werden geglättet.
- Die Latenz von 50 ms wird an den Host gemeldet.
- pluginval läuft mit Strictness 10.

---

## Presets: 6 Kategorien × 20 (+ Init)

| Kategorie | Charakter | Beispiele |
|---|---|---|
| **Shuffle** | Slices umsortieren, rückwärts, verschränken | Slab Shuffle, Panel Reverse, Grid Plan, Rebar Weave |
| **Melodic** | neue Melodielinien über Pitch-Konturen (Treppen, Arpeggien, Oktaven, Frage/Antwort) | Stairway, Signal Minor, Arch Line, Pylon Song |
| **Rhythm** | Ratchets, Gates, euklidische Mutes, Stutter | Crane Ratchet, Steel Stutter, Jackhammer, Morse Relay |
| **Tape & Time** | Half-Time, Stretch, Tape-Stops pro Takt | Half Factory, Tape Stop Bar, Brake Test, Inertia |
| **Texture** | Granularwolken von fein bis grob | Grain Concrete, Rust Bloom, Sandblast, Swarm |
| **Space** | Hall- und Echoräume, lange Fahnen | Launch Pad, Metro Echo, Bunker Hall, Frozen Hall |

**Tonart und Skala bleiben beim Preset-Wechsel erhalten.** Du stellst sie einmal passend zu deinem Song ein, und alle Presets transponieren darin. Im Preset-Menü sind die Kategorien Untermenüs. Die Pfeile **<** und **>** blättern durch alle Presets. In FLs Preset-Liste heißen sie „Kategorie - Name“.

---

## Preset-Generator

**GENERATE** in der Preset-Zeile baut ein neues Preset aus **Bausteinen**: 18 Unter-Presets pro Modul für SLICER, PITCH, TIME, GRAIN und SPACE, insgesamt 90. Es wird nicht jeder Parameter einzeln gewürfelt.
- **Charakter:** Shuffle, Melodic, Rhythm, Tape & Time, Texture, Space oder Surprise. Er bestimmt das Fokus-Modul, das einen starken Baustein bekommt. 1–2 Nebenmodule bekommen mittlere Bausteine, der Rest bleibt dezent.
- **WILDNESS:** verschiebt die Stärke der Bausteine und das Gesamtbudget.
- **Regeln:**
  - kein Half-Time zusammen mit dichten Ratchets
  - wildes Pitch nur mit ruhigem Slicer
  - nicht doppelt tief
  - Grain-, Hall- und Echo-Anteil zusammen höchstens 110 %
  - Tape-Stops nie auf stummen Steps
  - bei langem Hall begrenztes Echo-Feedback
- **Variation:** ±12 % auf stetige Werte, leichte Musterverschiebungen. Tonart und Skala bleiben unangetastet.
- **Panel „...“** neben GENERATE: Charakter, WILDNESS, **LOCK** pro Modul (gesperrte Module behalten ihre Einstellungen), **Verlauf** der letzten 16 Würfe und die „Rezeptur“ des aktuellen Presets.
- **Modul-Presets von Hand:** Ein Klick auf das Typenschild eines Moduls (mit ▼) öffnet seine 18 Bausteine, sortiert nach Subtle, Medium und Strong.
- Generierte Presets tragen einen Namen wie „Grey Silo 14 *“. Mit SAVE werden sie zum User-Preset.

Das ausführliche Konzept mit allen Bausteinen steht in `docs/Preset-Generator-Konzept.md`.

---

## Bauen

Voraussetzungen: CMake ≥ 3.22 und ein C++17-Compiler (Visual Studio 2022, Xcode oder GCC/Clang). JUCE 8.0.4 wird automatisch geladen, oder du legst eine Kopie in `./JUCE` ab.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Die Ergebnisse liegen hier:
- `build/BETONFX_artefacts/Release/VST3/BETONFX.vst3`
- `build/BETONFX_artefacts/Release/AU/BETONFX.component` (nur macOS)
- `build/BETONFX_Tests_artefacts/Release/BETONFX_Tests`: Offline-Tests (62 Checks, inkl. 2000 generierter Presets und einer Tonart-Prüfung mit einer Melodie, deren Töne quer über die Steps laufen). Mit `--render <ordner>` erzeugt das Programm Hörbeispiele.

Optionen:
- `-DBETONFX_GENERIC_EDITOR=ON` baut mit der Standard-GUI von JUCE.
- `-DBETONFX_COPY_AFTER_BUILD=ON` kopiert das Plugin in den System-Plugin-Ordner.
- `-DBETONFX_BUILD_SNAPSHOT=ON` baut ein Tool, das die GUI als PNG rendert (`--anim <ordner>` erzeugt Animations-Frames).

**GitHub Actions** (`.github/workflows/build.yml`) baut Windows (VST3), macOS (VST3 + AU, Universal Binary) und Linux. Dabei laufen die Tests, pluginval und auval. Die Plugins findest du unter *Actions → Artifacts*.

---

## In FL Studio testen (Windows)

**Installation:** Kopiere `BETONFX.vst3` (den ganzen Ordner) nach `C:\Program Files\Common Files\VST3\`. In FL öffnest du *Options → Manage plugins → Find installed plugins*. BETONFX steht dann unter *Effects*.

**Aufbau:** Lege eine Melodie in ein Pattern, z. B. FLEX oder 3xOsc mit monophonem Lead. Route den Kanal auf eine Mixer-Spur, lade BETONFX in einen Insert-Slot und spiele im Loop ab.

1. **Laden und Latenz:** Mit dem Preset **Init** klingt der Ausgang wie der Eingang. FL gleicht die 50 ms automatisch aus. Die VU-Meter schlagen aus, die SIGNAL-Lampe leuchtet.
2. **SLICER:**
   - Die rote Lampe in der Zeile **STEP** läuft im Takt mit.
   - In **SLICE** ziehst du die Zählwerke hoch oder runter. Doppelklick setzt zurück.
   - Teste die Tasten **REVERSE**, **REPEAT** (1x → 2x → 4x) und **MUTE**.
   - **BARS** und **STEPS** umschalten, mit **XFADE** gegen Klicks prüfen.
3. **PITCH:**
   - **KEY** und **SCALE** passend zur Melodie wählen.
   - Die Werte in der Zeile **PITCH** ziehen. Rot dargestellte Werte werden beim Abspielen auf die Skala gerastet.
   - Schalter **DET/INT**: **DET** (Standard) erkennt laufend den gespielten Ton, jedes Ergebnis landet auf einem Ton der Tonart. Das ist ideal für einstimmige Melodien. **INT** verschiebt um feste Intervalle ohne Tonerkennung, für Drums, Akkorde oder Geräusche. Achtung: Bei einer Melodie kann INT Töne außerhalb der Tonart erzeugen.
   - Auch die Körner von GRAIN (Schalter **QUANT**) landen im DET-Modus auf Tönen der Tonart.
4. **TIME, GRAIN, SPACE:**
   - **HALF** halbiert die Geschwindigkeit (eine Oktave tiefer), **LOCK** hält die Tonhöhe.
   - **STRETCH** ändert die Lesegeschwindigkeit. Die Spulen im Tonband-Fenster zeigen die Bewegung des Lesekopfs.
   - Den roten Knopf **TAPE STOP** halten oder in der Zeile **STOP** Steps setzen. Die Dauer stellst du mit **STOP TIME** ein.
   - GRAIN: **MIX** auf 20–40 %, dann SIZE, DENSITY, SCATTER und PITCH JIT drehen.
   - SPACE: Reverb- und Delay-**MIX** aufdrehen, **FREEZE** hält die Hallfahne, **PING-PONG** verteilt das Echo im Stereobild.
   - Jeder Modul-Schalter (ON/OFF, oben rechts) schaltet das Modul klickfrei ab.
5. **RANDOMIZE, GENERATE, Makros, Presets:**
   - **GENERATE** drücken und mehrmals würfeln. Im Panel „...“ Charakter, WILDNESS und LOCKs einstellen. Mit **<** und **>** im Panel kommst du zu früheren Würfen zurück.
   - Auf ein Typenschild klicken, z. B. SPACE, und einen Baustein wie „Dub Throw“ wählen.
   - **AMOUNT** auf ca. 30 %, dann **RANDOMIZE** drücken.
   - Unter einem Makro **ASSIGN** wählen, ein Ziel aussuchen und die Tiefe einstellen. Die ockerfarbenen Bögen an den Reglern zeigen die Modulation.
   - Mit **SAVE** speicherst du nach `Dokumente\BETONFX\Presets`.

**Automation:** Einen Regler bewegen, dann *Tools → Last tweaked → Create automation clip*. Alle Parameter sind auch im Plugin-Menü unter *Browse parameters* zu finden, inklusive jedes einzelnen Steps.

**Fenstergröße:** Über die Tasten **100 % / 150 % / 200 %** unter UI SIZE. Die Einstellung wird im Projekt gespeichert.

---

## Projektstruktur

```
Source/
  PluginProcessor.*      Signalkette, Host-Clock, State, Programme
  Parameters.*           alle Parameter (IDs, Bereiche, Snapshot fürs Audio-Thread)
  Macros.*  Presets.*  Randomizer.*  PresetGenerator.*  PatternLib.h
  dsp/                   LoopEngine (Slicer + Time), PitchShifter, PitchDetector, Scale, Granular, Space
  gui/                   LookAndFeel, prozedurale Betontextur, Widgets (Knöpfe, Schalter, Zählwerke,
                         VU, Tonband), Step-Matrix, Makros, Editor (60-fps-Animationstakt)
tests/DspTests.cpp       Offline-Tests + Hörbeispiel-Renderer
tests/Snapshot.cpp       rendert die GUI als PNG bzw. Animations-Frames
```

## Lizenzen
- **Eigener Code:** Alle DSP-Algorithmen sind selbst implementiert. Es werden keine GPL-Bibliotheken eingebunden.
- **JUCE 8** ist dual lizenziert: AGPLv3 oder kommerzielle JUCE-Lizenz. Für eine closed-source Veröffentlichung oder einen Verkauf brauchst du eine passende JUCE-Lizenz.
- **Fonts:** *Russo One* und *Black Ops One* stehen unter der SIL Open Font License 1.1 (`Resources/Fonts/OFL-*.txt`).
- Die Texturen werden prozedural erzeugt. Es werden keine Bilddateien verwendet.
