# BETONFX

Audio-Effekt-Plugin (VST3 + AU) mit JUCE/C++. Es baut eine eingehende Melodie zu einer neuen, eigenständigen Melodie um: zerschneiden, umsortieren, transponieren (in der Tonart), dehnen, körnen und in einen Raum stellen.

![BETONFX](docs/screenshot.png)

Optik: Beton, Brutalismus und sowjetische Industrie-Ästhetik. Bakelit-Drehknöpfe, Kippschalter, Step-Tasten mit Kontrolllampen, analoge VU-Meter und zweisprachige Schablonenschrift (kyrillisch + lateinisch). Politische Symbole kommen nicht vor.

---

## Signalkette

```
Eingang ─┬─► [01 PUFFER + SLICER] ─► [02 PITCH] ─► [04 GRANULAR] ─► [05 RAUM: Delay → Reverb] ─┬─► Dry/Wet ─► Output-Gain
         │        ▲ [03 ZEIT] steuert den Lesekopf des Puffers                                 │
         └──────────────────── Dry-Signal (latenzkompensiert, 50 ms) ──────────────────────────┘
```

| Modul | Was es tut | Technik |
|---|---|---|
| **01 НАРЕЗКА / SLICER** | Ringpuffer nimmt laufend die letzten 1/2/4 Takte auf und teilt sie in 8/16/32 Steps. Pro Step gibt es diese Einstellungen: Quell-Slice, Reverse, Repeat (1x/2x/4x Ratchet), Mute. | Läuft synchron zur Host-Playhead (PPQ, Tempo, Taktart). Steht der Transport, läuft eine interne Uhr weiter. Crossfades von 1–5 ms an jeder Slice-Grenze. Liegt ein Slice in der Zukunft, kommt er aus dem vorigen Durchlauf. |
| **02 ВЫСОТА / PITCH** | Pro Step ein Offset von −24 bis +24 Halbtönen. Tonart und Skala wählbar (Dur, Moll, Dorisch, Phrygisch, Harm. Moll, Pentatonik Dur/Moll, Chromatisch). | Eigener granularer Pitch-Shifter: Hann-Körner mit WSOLA-Korrelationsausrichtung, damit die Tonhöhe exakt sitzt. Modus *INT*: Der Offset rastet als Intervall auf die Skala ein. Modus *DET*: Die Tonhöhe des Slices wird erkannt (YIN), danach wird *Ton + Offset* auf die Tonart gerastet. |
| **03 ВРЕМЯ / TIME** | Half-Time, Stretch 0.5x–2x, Pitch-Lock und Tape-Stop (per Knopf oder pro Step, Dauer 20–2000 ms). | Wirkt direkt auf den Lesekopf des Ringpuffers, weil Half-Time und Stretch Material aus der Vergangenheit brauchen. Pitch-Lock gleicht die Tonhöhe über den Pitch-Shifter aus. |
| **04 ЗЕРНО / GRAIN** | Korngröße 10–500 ms, Dichte, Positions-Jitter, Pitch-Jitter (optional in der Skala), Stereo-Breite, Mix. | Bis zu 64 Körner aus einem 4-s-Puffer. |
| **05 ПРОСТРАНСТВО / SPACE** | Tempo-synchrones Delay (1/32 bis 1/1, triolisch/punktiert) mit Feedback und Ping-Pong. Algorithmischer Reverb mit Größe, Decay, Damping und Freeze. | Delay mit Sättigung und Ton-Filter im Feedback. Der Reverb ist ein FDN mit 8 Delay-Leitungen, Hadamard-Matrix, Diffusion und Modulation. |
| **06 МАКРО / MACRO** | 4 Makro-Regler, jeder mit bis zu 4 frei wählbaren Zielen und eigener Tiefe (±100 %). | Die Modulation wird auf den normierten Parameterwert addiert, lock-frei über Atomics. |

**Global:** RANDOMIZE mit Stärke 0–100 % (würfelt Slices, Reverse, Repeats und Pitches, immer in der Tonart), Dry/Wet, Output-Gain, Bypass pro Modul (klickfrei), Host-Bypass, 14 Factory-Presets und User-Presets. Alle rund 240 Parameter sind automatisierbar (AudioProcessorValueTreeState).

**Qualität:**
- Im Audio-Thread gibt es keine Allokation und keine Locks. Der Test-Runner prüft das, indem er `operator new` überwacht.
- Gain, Mix, Feedback, Delay-Zeit, Reverb-Größe und Stretch werden geglättet.
- Die Latenz von 50 ms (Pitch-Shifter) wird an den Host gemeldet. Das Dry-Signal wird um denselben Wert verzögert.
- pluginval läuft mit Strictness 10.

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
- `build/BETONFX_Tests_artefacts/Release/BETONFX_Tests`: Offline-Tests (44 Checks). Mit `--render <ordner>` erzeugt das Programm Hörbeispiele (Test-Melodie durch mehrere Factory-Presets).

Optionen:
- `-DBETONFX_GENERIC_EDITOR=ON` baut mit der Standard-GUI von JUCE (Funktionstest ohne eigene Oberfläche).
- `-DBETONFX_COPY_AFTER_BUILD=ON` kopiert das Plugin nach dem Bauen in den System-Plugin-Ordner.
- `-DBETONFX_BUILD_SNAPSHOT=ON` baut ein Tool, das die GUI als PNG rendert (100/150/200 %).

**GitHub Actions** (`.github/workflows/build.yml`) baut bei jedem Push für Windows (VST3), macOS (VST3 + AU, Universal Binary) und Linux. Dabei laufen die Tests, pluginval und auval. Die fertigen Plugins findest du als Artefakte unter *Actions → letzter Lauf → Artifacts*.

**pluginval lokal:**
```bash
pluginval --strictness-level 10 --validate-in-process build/BETONFX_artefacts/Release/VST3/BETONFX.vst3
```

---

## In FL Studio testen (Windows)

**Installation:** Kopiere `BETONFX.vst3` (den ganzen Ordner) nach `C:\Program Files\Common Files\VST3\`. In FL Studio öffnest du *Options → Manage plugins → Find installed plugins*. Danach ist BETONFX unter *Effects* zu finden.

**Grundaufbau zum Testen:** Lege eine Melodie in ein Pattern, z. B. FLEX oder 3xOsc mit Monophon-Lead. Route den Kanal auf eine Mixer-Spur und lade BETONFX in einen Insert-Slot. Starte die Wiedergabe im Song- oder Pattern-Modus mit Loop.

### Schritt 1: Plugin lädt, Latenz
- Lade das Preset **Init / ИСХОДНЫЙ**. Der Ausgang klingt dann wie der Eingang.
- Das Plugin meldet 50 ms Latenz, und FL gleicht sie automatisch aus (Plugin Delay Compensation). Ein Vergleich mit Bypass zeigt keinen Versatz.
- VU-Meter IN und OUT schlagen aus.

### Schritt 2: Puffer + Slicer (Modul 01)
- Die rote Lampe in der Zeile **ШАГ/STEP** läuft im Takt mit FL mit.
- Ziehe die Zählwerke in der Zeile **ФРАГМ./SLICE** nach oben oder unten, so dass z. B. Step 1 Slice 4 spielt. Die Melodie wird umsortiert. Doppelklick setzt den Wert zurück.
- Teste die Tasten **РЕВЕРС** (rückwärts), **ПОВТОР** (1x → 2x → 4x Ratchet) und **ТИШИНА** (Mute).
- Schalte **ТАКТЫ/BARS** auf 1, 2 oder 4 und **ШАГИ/STEPS** auf 8, 16 oder 32. Mit **ПЕРЕХОД/XFADE** (1–5 ms) kannst du Klicks bei perkussivem Material gegenprüfen.
- Ändere das Tempo in FL. Der Slicer folgt sofort.

### Schritt 3: Pitch + Skala (Modul 02)
- Wähle **ТОНИКА/KEY** und **ЛАД/SCALE** passend zur Melodie, z. B. A und Moll.
- Ziehe die Zähler in der Zeile **ВЫСОТА/PITCH** (−24 bis +24). Rot dargestellte Werte liegen nicht in der Skala und werden beim Abspielen auf den nächsten Skalenton gerastet.
- Kippschalter **ДЕТ/ИНТ**: Oben (*DETECT*) wird jeder Slice analysiert, und das Ergebnis landet exakt auf Tönen der Tonart. Das funktioniert am besten mit monophonen Melodien.

### Schritt 4: Zeit (Modul 03), Granular (Modul 04), Raum (Modul 05)
- **ПОЛТЕМПА/HALF** halbiert die Geschwindigkeit (eine Oktave tiefer). Mit **ФИКС. ТОН/LOCK** bleibt die Tonhöhe erhalten.
- **РАСТЯЖЕНИЕ/STRETCH**: Unter 1x wird das Material schneller gelesen, über 1x langsamer.
- Den roten Knopf **СТОП/TAPE STOP** gedrückt halten: Das Band bremst über die eingestellte **ДЛИТЕЛЬН.** ab. Alternativ setzt du in der Zeile **СТОП** einen Step, dann passiert es automatisch.
- Granular: **СМЕСЬ/MIX** auf 20–40 %, dann SIZE, DENSITY und die beiden Jitter-Regler drehen. Mit **ЛАД/QUANT** bleibt der Pitch-Jitter in der Tonart.
- Raum: **ХОЛЛ** (Reverb-Mix) und **ЭХО** (Delay-Mix) aufdrehen. **ЗАМОРОЗКА/FREEZE** hält die Hallfahne. Mit **ПИНГ-ПОНГ** springt das Echo zwischen links und rechts.
- Jeder Modul-Schalter **ВКЛ/ВЫКЛ** (oben rechts) schaltet das Modul klickfrei ab.

### Schritt 5: Randomize, Makros, Presets
- **СИЛА/AMOUNT** auf ca. 30 %, dann **СЛУЧАЙ/RANDOM** drücken: Es entsteht eine neue Variation in der Tonart. Mit 100 % wird alles neu gewürfelt. Wenn du den alten Stand behalten willst, speichere ihn vorher als Preset.
- Makros: Unter einem Makro auf **НАЗН./ASSIGN** klicken, ein Ziel aus dem Menü wählen und die Tiefe einstellen (auch negativ möglich). Die Lampen zeigen, wie viele Ziele belegt sind. Im Init-Preset sind die Makros so belegt: M1 = Atmosphäre (Grain + Reverb), M2 = Stretch, M3 = Echo, M4 = Chaos.
- Presets: Mit **СОХР./SAVE** speicherst du nach `Dokumente\BETONFX\Presets\*.betonfx`. Mit **<** und **>** blätterst du. Die Factory-Presets erscheinen außerdem im Preset-Menü von FL (Plugin-Fenster → Pfeil oben links).

### Automation in FL
Bewege einen Regler und wähle in FL *Tools → Last tweaked → Create automation clip*. Alternativ findest du alle Parameter im Plugin-Menü unter *Browse parameters*. Alle Parameter sind automatisierbar, auch jeder einzelne Step (*Step N Pitch*, *Step N Slice* usw.), die Makros und der Randomize-Trigger.

### Fenstergröße
Mit den Tasten **100 % / 150 % / 200 %** im Header änderst du die Größe. Die Einstellung wird im Projekt gespeichert.

---

## Projektstruktur

```
Source/
  PluginProcessor.*      Signalkette, Host-Clock, State, Programme
  Parameters.*           alle Parameter (IDs, Bereiche, Snapshot fürs Audio-Thread)
  Macros.*  Presets.*  Randomizer.*
  dsp/LoopEngine.h       Ringpuffer, Slicer, Zeit-Modul (Half-Time, Stretch, Tape-Stop)
  dsp/PitchShifter.h     granularer Pitch-Shifter (WSOLA-ausgerichtet)
  dsp/PitchDetector.h    YIN-Tonhöhenerkennung (Detect-Modus)
  dsp/Scale.h            Skalen und Einrasten
  dsp/Granular.h         Körnerwolke
  dsp/Space.h            Sync-Delay + FDN-Reverb
  gui/                   LookAndFeel, prozedurale Betontextur, Widgets, Step-Matrix, Makros, Editor
tests/DspTests.cpp       Offline-Tests (Timing, Slicing, Pitch, Zeit, RT-Sicherheit, State, Presets)
tests/Snapshot.cpp       rendert die GUI als PNG
```

## Lizenzen
- **Eigener Code:** Alle DSP-Algorithmen (Pitch-Shifter, Reverb, Granular, Erkennung) sind selbst implementiert. Es werden keine GPL-Bibliotheken eingebunden.
- **JUCE 8** ist dual lizenziert: AGPLv3 oder kommerzielle JUCE-Lizenz. Wenn du das Plugin closed-source veröffentlichen oder verkaufen willst, brauchst du eine passende JUCE-Lizenz. Für kleine Umsätze gibt es eine kostenlose Variante; die aktuellen Bedingungen stehen auf juce.com.
- **Fonts:** *Russo One* und *Black Ops One* stehen unter der SIL Open Font License 1.1 (`Resources/Fonts/OFL-*.txt`). Die Schablonen-Stege in der kyrillischen Beschriftung werden zur Laufzeit aus Russo One geschnitten.
- Die Betontextur wird prozedural erzeugt. Es werden keine Bilddateien verwendet.
