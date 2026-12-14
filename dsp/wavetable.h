/* SPDX-License-Identifier: MPL-2.0
 * Modern wavetable port from UNFASSBAR M (see wavetable.c for provenance). */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum {
    WT_TABLE_COUNT = 96,
    WT_FRAME_COUNT = 64,
    WT_LEVEL_COUNT = 7,
    WT_PERIOD_LENGTH = 128,
    WT_SCAN_LAST = 60
};

typedef enum {
    WT_SCAN = 0,
    WT_TRIANGLE = 61,
    WT_SQUARE = 62,
    WT_SAW = 63
} wt_wave_t;

typedef struct wt_bank wt_bank_t;

/* Voice-local state. Initialize with wt_reset or zero initialization. */
typedef struct {
    const float *periods[4];
    float phase;
    float previous_increment, increment;
    float frame_mix, level_mix;
} wt_osc_t;

/* Non-audio threads only. Returns the same immutable bank on success.
 * NULL means allocation failed. A later call can retry.
 * The bank and all period pointers live until the module unloads. */
const wt_bank_t *wt_bank_init(void);

/* A read-only WT_PERIOD_LENGTH-sample period, or NULL for invalid input. */
const float *wt_bank_period(const wt_bank_t *bank, int table, int frame, int level);

/* Sets initial phase in cycles (wrapped; nonfinite becomes zero). */
void wt_reset(wt_osc_t *osc, float phase);

/* Control-rate update. A finite scan position is clamped to 0..60 and
 * ignored for fixed waves. Frequency must be positive and finite, host
 * rate finite and >= 3 Hz. Invalid input returns 0 and silences the oscillator.
 * The first valid update after reset or invalid input starts at the target increment. */
int wt_prepare(wt_osc_t *osc, const wt_bank_t *bank, int table, wt_wave_t wave,
               float position, float hz, float sample_rate);

/* Read then advance one host sample. Pass i / n as ramp for a section
 * of n samples (i = 0..n-1), or 1 to use the target increment immediately.
 * Values outside [0, 1] are clamped; NaN selects the previous increment.
 * An unprepared oscillator returns zero and retains its phase. */
float wt_render(wt_osc_t *osc, float ramp);

#ifdef __cplusplus
}
#endif
