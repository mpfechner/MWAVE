# DROMEDAR

A big analog-style polysynth by **swtdr34mz**, in the spirit of the Alesis Andromeda A6 – as a desktop instrument
without keys: two oscillators per voice with their waves switched in together, a sub under each, ring and noise,
FILTER 1 (2-pole, low / high / band pass at once) and FILTER 2 (4-pole) fed from the mix, FILTER 1's notch or its band
pass, the post filter mix, three seven-stage envelopes with LOOP, three LFOs and a sample & hold, an eight-slot
matrix, poly / mono / unison, the ribbon, the arpeggiator and five effects – up to 32 voices, MPE.
VST3 for Windows, VST3 / AU / Standalone for the Mac (with an installer), VST3 / LV2 / Standalone for Linux.

![DROMEDAR](docs/panel.png)

Unofficial and independent – not affiliated with Alesis. No factory sounds of the original are included.

## Klang

- **OSC 1 / OSC 2:** SQR, SAW, TRI und SINE einzeln schaltbar – beliebig viele gleichzeitig; PULSE WIDTH, PWM (von
  LFO 2), SEMITONE (±24), CENTS (±50), FINE (±10 Cent). OSC 1: OSC 2 FM (linear, im Audiobereich). OSC 2: ENV 1 AMOUNT
  (Pitch-Hüllkurve auf OSC 1, OSC 2 oder beide). SYNC dazwischen: HARD oder SOFT.
- **PRE FILTER MIX:** OSC 1, SUB 1, RING MOD, NOISE (white / pink / red), OSC 2, SUB 2 und FEEDBACK (der Ausgang der
  Stimme zurück in die Filter: Biss und Knurren).
- **FILTER 1 (12 dB):** State-Variable-Filter, Low-, High- und Bandpass gleichzeitig; FREQ, RESONANCE, ENV 2 AMOUNT,
  KEY TRACK.
- **FILTER 2 (24 dB):** Ladder-Tiefpass; F2 INPUT: MIX (parallel), NOTCH (seriell hinter LP + HP von Filter 1) oder BP;
  FILTER BYPASS.
- **POST FILTER MIX:** F1 LOW / HIGH / BAND PASS (BP INVERT), F2 LOW PASS, PRE FILTER (Sinus von OSC 1 oder 2, Ring
  oder der ungefilterte Mix).
- **ENV 1 (PITCH), ENV 2 (FILTER), ENV 3 (AMP):** DELAY, ATTACK, DECAY 1 → D2 LEVEL, DECAY 2 → SUSTAIN, RELEASE 1 →
  R2 LEVEL, RELEASE 2; LOOP und DYNAMICS.
- **LFO 1–3 und S&H:** RATE und AMOUNT auf dem Panel; VIEW zeigt Form, Sync, Trigger (free / key / random) und Ziel im
  Display.
- **MOD MATRIX:** acht Slots (Quelle, Ziel, Amount) – Quellen u. a. Mod-Rad, Velocity, Pressure, Slide, Key, Ribbon,
  LFOs, S&H, alle drei Hüllkurven.
- **KBD MODE:** POLY, MONO, UNISON (2–16 Stimmen pro Taste, DETUNE); PORTAMENTO (immer oder legato).
- **CLOCK / ARP:** Up, Down, Up&Down, Chord, Random über 1–3 Oktaven, 16 Patterns, eigenes Tempo oder das der DAW.
- **EFFECTS:** Analog Distortion, Phaser, Chorus / Flanger, Delay (Ping-Pong), Reverb.
- Jede Stimme ist ein wenig anders – Oszillatoren minimal verstimmt und langsam wandernd, Filter leicht versetzt.

## Bedienung

- **Display mit 8 Soft-Knöpfen:** GLOBAL, MATRIX (nochmal drücken: Quelle → Ziel → Amount), ARP-VIEW, die VIEW-Tasten
  der LFOs und die Effekt-Tasten wählen, was die acht Knöpfe einstellen. Ein gedrehter Panel-Knopf zeigt seinen Wert
  unten im Display. Klick ins Display: die Programmliste.
- **Oben links:** PHONE (Handy-Fernbedienung per QR-Code), FADERS (alle Parameter auf einer Seite), 2 ROWS (zweizeilige
  Ansicht für kleinere Bildschirme), DARK (helles gebürstetes oder schwarz eloxiertes Panel), BLUE LCD (gelbes oder
  blaues Display) – alles wird gespeichert.
- Klick auf einen Sektionsnamen vergrößert die Sektion. Rechtsklick auf einen Regler: das Menü der DAW (MIDI Learn).
  CC 74 verschiebt die Filter um die Knopfstellung herum. Tooltips und **?** oben in der Mitte.
- **STORE** speichert eigene Programme (Documents/DROMEDAR/Programs).

## Bauen

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

Tests der Engine: `cd tests && cc -O2 -o demo demo.c ../dsp/*.c -lm && ./demo`
