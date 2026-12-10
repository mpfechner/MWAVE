# MWave – changes

The newest first. Pull requests write their notes under "## Unreleased" and leave VERSION alone: after the merge
into main the release is made by itself (auto-release.yml), the downloads are built into it, and the website and
the Discord post follow.

## Unreleased
- MWave now installs alongside OASE with its own plug-in identity and user program folder. Copy existing OASE .slova programs into the MWave folder to import them.

## 0.3.0
- Fix: FADERS page - a lit LED's glow is no longer cut off at the list's edge
- Delay: ping-pong now even on both sides, new PONG-PING mode, the right side at its own time (3/4, 2/3, 1/2 … 2x), and a MONO switch – on the fader page and the DELAY page

## 0.2.3
- New: VCM (the programs menu): every voice gets its own small, fixed character - a few cents off, a filter a little brighter or darker, a touch louder or quieter - like a real instrument built from voice cards. OFF by default, so existing sounds stay as they are
- New: CLAP version in every download (Windows: put the .clap into C:\Program Files\Common Files\CLAP, Linux: ~/.clap; the Mac installer does it for you)
<!-- no-announce -->

## 0.2.2
- Fader page tidied up: the display sits big in the first row (as large as on the panel), the LED switches stacked in pairs, longer faders, larger print; the help key no longer covers the display
- The display behind glass: a soft reflection of the studio's ceiling lamp and a little dust; every fader cap sits and wears a little differently; light wear and dust over the whole surface

## 0.2.1
- Panel light: a softbox up on the left - soft shadows falling down to the right, no longer cut off under the big knobs; the knob names sit a little lower; more room at the bottom of the CONTROL section; the swtdr34mz tag now sits over the EFFECTS
- The swtdr34mz mark larger, printed in black; the SD/OASE logo smaller and aged like a 30-year-old sticker (flat colours, dull chrome, rubbed through, chipped edges); the cup ring, pedal feet and pen marks are gone, the metal round it just scuffed and lightly scratched

## 0.2.0
 New look: silver metal with neon fields grown round the controls, in the spirit of the original's panel - NEON CYAN, or NEON ORANGE with the new ORANGE key. Knobs as on the original (deep flutes, flat white caps, a white dot as pointer), larger print everywhere, a 90s logo, one 16:9 window with the ribbon long along the bottom.
- Mod matrix on the display: click a slot's SRC or DST for its list, drag its AMT up and down (Shift: fine, double-click: none). A click on the matrix no longer opens the programs - only the display's top line does there. (Thanks Emiliohlz22!)

## 0.1.6
- Fix: turning the chorus mix up from zero no longer clicks: its line keeps taking the sound while it is out.
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.1.5
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.1.4
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.1.3
- Fix: your own patches stay selected. After WRITE (or loading one of yours) the panel no longer jumps back to the last factory patch, and a project or DAW preset now remembers which patch was open, yours included (Cubase). (Thanks for the reports on Discord!)
- The release now follows each merge by itself (as in the other plugins). <!-- no-announce -->
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 0.1.2
- EFFECTS: the LEDs now show which effects are on (lit = its MIX is up and the effects are on), clearly - before, the open page lit and an effect in use only glowed faintly. The key of the open effect page stays held down.
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.1.1
The display sharp at every window size: its dots sit on whole screen pixels, no more stripes over the text and the lit bars.


## 0.1.0
First release: a big analog-style polysynth, a desktop instrument without keys.
Two oscillators per voice: SQR, SAW, TRI and SINE switched in together, pulse width and PWM, semitone, cents, fine, OSC 2 FM, hard or soft sync.
SOURCES: both oscillators, a sub under each, ring mod, white / pink / red noise and FEEDBACK.
FILTER 1 (2-pole: low, high and band pass at once) and FILTER 2 (4-pole), fed from the mix, FILTER 1's notch or its band pass; filter bypass.
OUTPUT mix with band pass invert and an unfiltered DIRECT signal.
Three seven-stage envelopes (delay, attack, decay 1, D2 level, decay 2, sustain, release 1, R2 level, release 2) with LOOP and DYNAMICS.
Three LFOs and a sample & hold, an eight-slot modulation matrix, the ribbon.
POLY, MONO and UNISON (2 to 16 voices a key), portamento, the arpeggiator, up to 32 voices, MPE.
Analog distortion, phaser, chorus / flanger, delay and reverb.
The graphic display with eight soft knobs, in yellow-green or blue.
The panel in champagne brushed aluminium or graphite, as the long top or compact (three rows, fits 1920 x 1080); the fader page with every parameter.
Ten factory programs of our own, your own programs, phone remote, tooltips and the ? manual.
