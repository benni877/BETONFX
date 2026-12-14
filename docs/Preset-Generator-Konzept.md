# BETONFX – Konzept: Preset-Generator

## Ziel
Ein Knopf **GENERATE** erzeugt neue Presets, die wie von Hand gebaut klingen. Dafür wird nicht jeder Parameter einzeln gewürfelt. Stattdessen werden **fertige Bausteine** (Unter-Presets) der einzelnen Module nach Regeln kombiniert. Jeder Baustein ist für sich musikalisch geprüft, und die Regeln sorgen dafür, dass die Kombination zusammenpasst.

---

## 1. Bausteine: 5 Module × 18 = 90 Unter-Presets

Ein Baustein setzt nur die Parameter seines Moduls. Tonart und Skala bleiben unangetastet.

Jeder Baustein bekommt Eigenschaften, mit denen der Generator plant:
- **Energie 0–5:** wie stark der Baustein das Signal verändert (0 = aus/neutral, 5 = extrem).
- **Tags**, z. B. *rhythmisch*, *melodisch*, *Raum*, *Glitch*, *ruhig*, *dicht*, *Zeitverzerrung*, *Mutes*, *Tape-Stop*.

Die Pitch- und Time-Muster werden automatisch auf die Step-Zahl des Slicer-Bausteins (8/16/32) umgerechnet.

### 01 SLICER – Muster

| # | Baustein | Was er macht | E |
|---|---|---|---|
| 1 | Straight | Originalreihenfolge | 0 |
| 2 | Pair Swap | Nachbar-Slices tauschen | 1 |
| 3 | Quarter Rotate | Takt um ein Viertel versetzt | 1 |
| 4 | Half Repeat | erste Takthälfte zweimal | 1 |
| 5 | Backwards Bar | Slices in umgekehrter Reihenfolge | 2 |
| 6 | Interleave | beide Takthälften verzahnt | 2 |
| 7 | Group Mirror | 4er-Gruppen gespiegelt | 2 |
| 8 | Stutter Pairs | jeder Slice doppelt (1,1,3,3 …) | 2 |
| 9 | Ratchet Tail | Taktende mit 2x/4x-Wiederholungen | 2 |
| 10 | Offbeat Reverse | Offbeats rückwärts | 2 |
| 11 | Call & Answer | 2 Takte, zweite Hälfte variiert | 2 |
| 12 | Skip Three | jeder 3. Slice (Permutation) | 3 |
| 13 | Skip Five | jeder 5. Slice (Permutation) | 3 |
| 14 | Euclid Gate | euklidische Mutes (z. B. 5 aus 8) | 3 |
| 15 | Sparse Drops | einzelne Steps stumm | 3 |
| 16 | Long Collage | 4-Takt-Quelle, gemischt | 3 |
| 17 | Reverse Swells | jeder 4. Step rückwärts + Repeat | 3 |
| 18 | Machine Gun | 32 Steps, viele Ratchets | 5 |

### 02 PITCH – Melodie-Konturen

| # | Baustein | Was er macht | E |
|---|---|---|---|
| 1 | Unison | keine Transposition | 0 |
| 2 | Detect Correct | Detect-Modus: rastet die Melodie sauber in die Tonart | 1 |
| 3 | Sparse Accents | nur 2–3 Steps verändert | 1 |
| 4 | Octave Lift | jeder 4. Step +12 | 2 |
| 5 | Sub Drop | Schwerpunkte −12 | 2 |
| 6 | Pedal Fifth | Wechsel 0 / +7 | 2 |
| 7 | Neighbour Tones | ±1 Skalenstufe | 2 |
| 8 | Thirds Harmony | durchgehend eine Terz höher | 2 |
| 9 | Stairway Up | Tonleiter aufwärts | 3 |
| 10 | Stairway Down | Tonleiter abwärts | 3 |
| 11 | Pendulum | auf und ab | 3 |
| 12 | Call & Response | Frage-Antwort-Phrase | 3 |
| 13 | Fourths Riff | Quarten-Figur | 3 |
| 14 | Dorian Riff | modale Figur | 3 |
| 15 | Drone Bass | −12 / −5 im Wechsel | 3 |
| 16 | Arpeggio | Dreiklang-Arpeggio | 4 |
| 17 | Leap & Fall | Oktavsprung, dann Abstieg | 4 |
| 18 | Octave Jumps | ±12 im Wechsel | 5 |

### 03 TIME – Zeit und Band

| # | Baustein | Was er macht | E |
|---|---|---|---|
| 1 | Off | Zeitmodul neutral | 0 |
| 2 | Gentle Stretch | Stretch 1.1x | 1 |
| 3 | Slow Drift | Stretch 1.25x, Tonhöhe gehalten | 1 |
| 4 | Half-Time Lock | Half-Time, Tonhöhe gehalten | 2 |
| 5 | Lazy Lock | Stretch 1.5x mit Lock | 2 |
| 6 | Fast Lock | Stretch 0.8x mit Lock | 2 |
| 7 | Bar Brake | Tape-Stop am Taktende (400 ms) | 2 |
| 8 | Half-Time | Half-Time, eine Oktave tiefer | 3 |
| 9 | Heavy Drag | Stretch 2.0x | 3 |
| 10 | Rush | Stretch 0.66x mit Lock | 3 |
| 11 | Double Brake | Stops auf Step 8 und 16 | 3 |
| 12 | Short Brakes | kurze Stops (120 ms) auf Offbeats | 3 |
| 13 | Long Brake | langer Stop (1,5 s) | 3 |
| 14 | Brake Fill | Stops auf den letzten beiden Steps | 3 |
| 15 | Stop on One | kurzer Stop auf Step 1 | 3 |
| 16 | Half Gentle | Half-Time + Lock + kurzer Stop | 3 |
| 17 | Half Drag | Half-Time + Stretch 1.25x | 4 |
| 18 | Half + Brake | Half-Time + Tape-Stop | 4 |

### 04 GRAIN – Körnung

| # | Baustein | Was er macht | E |
|---|---|---|---|
| 1 | Off | aus | 0 |
| 2 | Dust | Mix 10 %, kleine Körner, wenig Dichte | 1 |
| 3 | Haze | Mix 20 %, 200-ms-Körner | 1 |
| 4 | Chorus Grains | minimaler Pitch-Jitter, breiter | 1 |
| 5 | Octave Halo | Körner eine Oktave höher, leise | 2 |
| 6 | Wide Air | Spread 100 %, dezent | 2 |
| 7 | Gravel | 60 ms, mittel | 2 |
| 8 | Granite | 120 ms, schmal | 2 |
| 9 | Underlay | Mix 30 %, lange Körner | 2 |
| 10 | Shimmer Up | Pitch-Jitter in der Skala nach oben | 3 |
| 11 | Cloud | Mix 45 %, 300 ms, dicht | 3 |
| 12 | Scatter Spray | hohe Positions-Streuung | 3 |
| 13 | Pentatonic Rain | Pitch-Jitter ±7, in der Skala | 3 |
| 14 | Smear | 400 ms, verschmiert | 3 |
| 15 | Swarm | sehr klein, sehr dicht | 4 |
| 16 | Glitch Grains | 25 ms, wenig Dichte, harte Streuung | 4 |
| 17 | Sparks | 10–20 ms, hohe Streuung | 4 |
| 18 | Thick Fog | Mix 70 % | 5 |

### 05 SPACE – Raum und Echo

| # | Baustein | Was er macht | E |
|---|---|---|---|
| 1 | Dry | kein Raum | 0 |
| 2 | Small Booth | kurzer Raum, wenig Mix | 1 |
| 3 | Concrete Room | mittlerer Raum | 2 |
| 4 | Slap 1/16 | kurzes Slapback | 2 |
| 5 | Dotted Echo | 1/8 punktiert | 2 |
| 6 | Room + Slap | Raum + Slapback | 2 |
| 7 | Dark Plate | stark gedämpfter Hall | 2 |
| 8 | Bright Air | heller Hall, mittlerer Mix | 2 |
| 9 | Bunker Hall | großer Hall | 3 |
| 10 | Ping-Pong 1/8 | Stereo-Echo | 3 |
| 11 | Triplet Echo | triolisches Echo | 3 |
| 12 | Hall + Dotted | Hall + punktiertes Echo | 3 |
| 13 | Echo Chamber | 1/4-Echo + Hall | 3 |
| 14 | Silo | großer, dunkler Hall | 4 |
| 15 | Dub Throw | 1/4 punktiert, viel Feedback | 4 |
| 16 | Long Tunnel | 1/2-Echo + Hall | 4 |
| 17 | Cathedral | Decay 12 s | 5 |
| 18 | Endless | Decay 20 s, sehr nass | 5 |

Die Makros bleiben in jedem generierten Preset auf der Standardbelegung (Atmosphäre, Stretch, Echo, Chaos).

---

## 2. Kombinationslogik: so entstehen sinnvolle Presets

**Schritt 1: Charakter wählen.** Zur Auswahl stehen *Shuffle, Melodic, Rhythm, Tape & Time, Texture, Space* und *Surprise* (zufälliger Charakter). Der Charakter legt das **Fokus-Modul** fest, also das, was das Preset ausmacht:

| Charakter | Fokus | bevorzugte Nebenmodule |
|---|---|---|
| Shuffle | Slicer | Space, Pitch |
| Melodic | Pitch | Space, Grain |
| Rhythm | Slicer (rhythmische Tags) | Space, Time |
| Tape & Time | Time | Slicer, Space |
| Texture | Grain | Space, Pitch |
| Space | Space | Grain, Time |

**Schritt 2: Energie verteilen.**
- Das Fokus-Modul bekommt einen starken Baustein (Energie 3–5).
- 1–2 Nebenmodule bekommen mittlere Bausteine (Energie 1–3).
- Die restlichen Module bleiben dezent (Energie 0–1).
- Der Regler **WILDNESS** (0–100 %) verschiebt diese Bereiche und das Gesamtbudget. Die Summe der Energien liegt bei 0 % bei höchstens etwa 6, bei 100 % bei höchstens etwa 14. So entsteht nie „alles gleichzeitig auf Anschlag“.

**Schritt 3: Verträglichkeitsregeln.** Kombinationen, die sich gegenseitig zerstören, werden ausgeschlossen oder abgemildert:
1. **Nur ein Zeitverzerrer:** Half-Time nicht zusammen mit Machine Gun oder dichten 32-Step-Ratchets.
2. **Melodie bleibt erkennbar:** Pitch-Energie 4–5 nur mit ruhigem Slicer (Energie ≤ 2) und umgekehrt.
3. **Nicht doppelt tief:** Half-Time ohne Lock wird nicht mit Sub Drop oder Drone Bass kombiniert.
4. **Tape-Stops und Mutes:** Stops landen nie auf stummen Steps. Sie werden auf den nächsten hörbaren Step verschoben.
5. **Effekt-Summe:** Grain-Mix + Hall-Mix + Delay-Mix bleibt unter einer Grenze. Sonst wird das Nebenmodul leiser gemischt, damit das Original-Material hörbar bleibt.
6. **Kein Feedback-Brei:** Bei einem Hall-Decay über 8 s wird das Delay-Feedback begrenzt.
7. **Detect nur bei Melodie:** Der Detect-Modus bleibt nur bei melodischen Pitch-Bausteinen aktiv.
8. **Keine Wiederholung:** Dieselbe Kombination wie in den letzten 16 Würfen wird nicht erneut erzeugt.

**Schritt 4: Feinvariation.**
- Stetige Werte (Mix, Größe, Decay, Dichte …) variieren um ±10–15 %.
- Slice- und Pitch-Muster werden leicht variiert, z. B. einzelne Steps gespiegelt oder verschoben.
- Alles bleibt in der Skala, und Tonart/Skala werden nie geändert.

**Schritt 5: Name.** Der Name entsteht aus Industrie- und Architekturbegriffen, z. B. „Grey Silo 14“ oder „Wet Rebar 03“. Bis zum Speichern trägt er ein `*`.

---

## 3. Bedienung

- **Preset-Zeile:** `<  >  GENERATE ▾  SAVE  DEL`. Ein Klick auf **GENERATE** erzeugt sofort ein neues Preset, mit Lichtlauf und rollenden Zählwerken. Der Pfeil **▾** öffnet das Generator-Panel.
- **Generator-Panel (aufklappbar):**
  - Charakter-Tasten (Shuffle … Surprise)
  - Regler **WILDNESS**
  - 5 **LOCK**-Tasten mit Lampe, eine pro Modul. Ein gesperrtes Modul behält seine aktuellen Einstellungen, z. B. „nur Raum und Pitch neu würfeln“.
  - **Verlauf ◄ ►**: Die letzten 16 Würfe lassen sich zurückholen.
  - Anzeige, aus welchen Bausteinen das Preset besteht, z. B. „SLICER Skip Three · PITCH Pendulum · TIME Off · GRAIN Dust · SPACE Dotted Echo“.
- **Modul-Presets direkt wählen:** Ein Klick auf das Typenschild eines Moduls öffnet ein Menü mit seinen 18 Bausteinen. So kann man ein Preset auch von Hand aus Bausteinen zusammensetzen.
- Gespeichert wird wie gewohnt mit **SAVE**.

---

## 4. Qualitätssicherung (automatisch)
Ein Test erzeugt 2000 Presets über alle Charaktere und WILDNESS-Stufen und prüft dabei:
- Das Signal ist hörbar, endlich und übersteuert nicht.
- Die Verträglichkeitsregeln sind eingehalten.
- Tonart und Skala sind unverändert.
- Es gibt keine Allokation im Audio-Thread.
- Die Presets unterscheiden sich ausreichend voneinander.

Dazu rendere ich Hörbeispiele: pro Charakter mehrere generierte Presets auf derselben Test-Melodie.
