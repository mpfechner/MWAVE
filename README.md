# MWave

MWave is an independent fork of OASE by **swtdr34mz**. The OASE synthesis engine and factory programs are included under the [Mozilla Public License 2.0](LICENSE).

A big analog-style polysynth by **swtdr34mz**, a desktop instrument without keys: two oscillators per voice with their waves switched in together, a sub under each, ring and noise,
FILTER 1 (2-pole, low / high / band pass at once) and FILTER 2 (4-pole) fed from the mix, FILTER 1's notch or its band
pass, the output mix, three seven-stage envelopes with LOOP, three LFOs and a sample & hold, an eight-slot
matrix, poly / mono / unison, the ribbon, the arpeggiator and five effects – up to 32 voices, MPE.
VST3 for Windows, VST3 / AU / Standalone for the Mac (with an installer), VST3 / LV2 / Standalone for Linux.

![Original OASE panel, for reference](docs/panel.png)

## Klang

- **OSC 1 / OSC 2:** SQR, SAW, TRI und SINE einzeln schaltbar – beliebig viele gleichzeitig; PULSE WIDTH, PWM (von
  LFO 2), SEMITONE (±24), CENTS (±50), FINE (±10 Cent). OSC 1: OSC 2 FM (linear, im Audiobereich). OSC 2: ENV 1 AMOUNT
  (Pitch-Hüllkurve auf OSC 1, OSC 2 oder beide). SYNC dazwischen: HARD oder SOFT.
- **SOURCES:** OSC 1, SUB 1, RING MOD, NOISE (white / pink / red), OSC 2, SUB 2 und FEEDBACK (der Ausgang der
  Stimme zurück in die Filter: Biss und Knurren).
- **FILTER 1 (12 dB):** State-Variable-Filter, Low-, High- und Bandpass gleichzeitig; FREQ, RESONANCE, ENV 2 AMOUNT,
  KEY TRACK.
- **FILTER 2 (24 dB):** Ladder-Tiefpass; F2 FEED: MIX (parallel), NOTCH (seriell hinter LP + HP von Filter 1) oder BP;
  FILTER BYPASS.
- **OUTPUT:** F1 LOW / HIGH / BAND PASS (BP INVERT), F2 LOW PASS, DIRECT (Sinus von OSC 1 oder 2, Ring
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
- **STORE** speichert eigene Programme (Documents/MWave/Programs).

## Installation alongside OASE

The builds produce `MWave.vst3`, `MWave.clap`, `MWave.component` (macOS), `MWave.lv2` (Linux), and the MWave standalone app or executable. Install them alongside the corresponding OASE bundles. Keep OASE installed for DAW projects that reference its original plug-in IDs.

The macOS installer stages only MWave bundles and can install for the current user or for all users. It puts the bundles under `Library/Audio/Plug-Ins/VST3/SWTDR34MZ`, `Library/Audio/Plug-Ins/Components`, and `Library/Audio/Plug-Ins/CLAP`, with the standalone app under `Applications`. For a per-user install these paths are under your home folder.

| Format | Identity |
| --- | --- |
| AU | Music Device, subtype `MWav`, manufacturer `Swtd` |
| VST3 | JUCE class IDs derived from manufacturer `Swtd` and plug-in code `MWav` |
| CLAP and macOS bundles | `io.github.mpfechner.mwave` |
| LV2 | `https://github.com/mpfechner/MWAVE` |

### Importing OASE programs

1. Create `Documents/MWave/Programs` if it does not exist.
2. Copy the desired `.slova` files from `Documents/OASE/Programs` into that folder. Keep existing files when prompted unless you intend to replace them.
3. Reopen MWave. The copied programs appear after the factory programs.

MWave accepts OASE's `OASEPROGRAM` files and writes `MWAVEPROGRAM` files when you use STORE. The program files carry patch parameters. Instrument-wide settings and DAW automation remain with their original instance or project. For a manually migrated track, add MWave as a new instrument and recall the copied program there.

## Bauen

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

Tests der Engine: `cd tests && cc -O2 -o demo demo.c ../dsp/*.c -lm && ./demo`

Exact DSP regression tests and their build settings are described in [tests/REGRESSION.md](tests/REGRESSION.md).
