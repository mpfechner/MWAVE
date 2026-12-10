# OASE DSP regression baseline

Phase 1A pins the reference engine to Git commit `29b029faca77a885b35a559b19c1daae8af5d46f` on `develop`. The working tree was clean before the baseline work. Run the tests from the MWave repository root.

## Exact sample comparison

```sh
python3 tests/run_regression.py
```

Requirements are Python 3, Git with the reference commit available locally, and a GCC- or Clang-compatible C compiler on a little-endian IEEE binary32 target. Set `CC` to choose another compiler. The runner extracts only the pinned commit's `dsp/` files into a temporary directory, builds them and the working-tree DSP against the same harness, renders both, and compares every sample bit for bit. It reports the first changed frame and channel per differing fixture, and exits nonzero on any failure. Reference hashes go to standard output and diagnostics go to standard error. The temporary builds and renders are removed on exit.

To check the recorded hashes on the original toolchain, first run the regression, then compare its output. The same-host reference comparison is the test to use on other toolchains.

```sh
hashes=$(mktemp)
python3 tests/run_regression.py > "$hashes" && diff -u tests/regression-reference.sha256 "$hashes"
rm -f "$hashes"
```

The pinned revision supplies the reference audio on demand. Keep it available in the repository history. The SHA-256 manifest records the original run without storing WAVs or float buffers. Compiler, CPU architecture, OS and math library changes can alter float bits, so the recorded hashes are specific to the capture environment. Comparing two builds on a new platform establishes a same-platform result.

### Fixture contract

| Setting | Value |
|---|---|
| Render configurations | 44,100 Hz with maximum block 63; 48,000 Hz with maximum block 256 |
| Events | At multiples of 2,048 frames. Block requests are split at event boundaries. Each block sequence starts afresh at the next event. |
| Render length and format | 16,384 stereo frames per fixture, interleaved left/right little-endian float32, no header or quantization |
| Compiler flags | `-std=c11 -O2 -Wall -Wextra -fno-fast-math -ffp-contract=off`, linked with `-lm` |
| Engine state | Fresh `dr_new` per fixture and configuration. INIT plus the explicit overrides in `regression.c`. Effects, arp, portamento, and VCM are disabled. |
| Random state | The pinned engine's `dr_new` uses global seed `0x9E3779B9` and per-slot seed `0x1234567 × (slot + 1)` with unsigned 32-bit arithmetic. The harness uses no external RNG. |
| Capture environment | Apple clang 21.0.0 (`clang-2100.4.1.1`), target `arm64-apple-darwin27.2.0`, macOS 27.2.1 build 26B131, system math library |

The 32 fixtures cover all four waves on each VA oscillator, both subs, a two-oscillator bypass control, hard and soft sync, linear FM, isolated ring and all three noise colors, all four Filter 2 feeds, F1 band-pass inversion, all four DIRECT sources, feedback, four-voice unison, and allocation at 8, 16, and 32 voices. Allocation fills the pool, forces a steal with all voices held, forces a second steal with a release tail present, then checks panic and subsequent note allocation. Voice counts and finite, audible renders are asserted. The exact stereo comparison captures the audible choice of stolen voice.

### Recorded result

64 of 64 renders matched bit for bit, covering 2,097,152 individual channel samples per run. Both builds completed without warnings or failures on the capture toolchain. A second run reproduced all 64 reference hashes. A scratch-only 1% reduction of Oscillator 1 output triggered 42 render mismatches and a failing comparison.

## Existing DSP suite

This runs the same C sources and compiler flags as the existing CI DSP job. The demo writes 16-bit listening WAVs under the temporary run directory.

```sh
demo_dir=$(mktemp -d)
mkdir "$demo_dir/out"
${CC:-cc} -O2 -Wall -o "$demo_dir/demo" tests/demo.c dsp/dr.c dsp/params.c dsp/presets.c dsp/fx.c -lm &&
  (cd "$demo_dir" && ./demo)
```

The baseline run exited **0** with no compiler warnings and no failing checks. It reported worst factory-program CPU of **2.5% of one core** in its 16-voice configuration, VCM repeat delta **0.000000**, maximum amp release RMS **0.0435** one second after note-off, and worst click ratio **4.3×** for `PH_MIX IN`, below the suite's **20×** threshold. CPU is a single local measurement, not a performance threshold. The suite prints its initial pass summary before the release, parameter stress, click, and held-note preset-change checks. Use the process exit code to determine the overall result.

The new runner covers the C DSP entry points. Plug-in wrappers, DAW session recall, and UI tests are outside this baseline.
