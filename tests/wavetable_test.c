/* SPDX-License-Identifier: MPL-2.0 */
#define _POSIX_C_SOURCE 200809L
#include "wavetable.h"
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef WT_TEST_DONOR
/* Compile the pinned engine in this translation unit to exercise its actual
 * static control and lookup functions, without filters or decimation. */
#include "um.c"
#endif

#define TEST(condition) do { \
    if (!(condition)) { fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } \
} while (0)

enum { INIT_THREADS = 8 };
static atomic_int allocations, init_waiting, init_go;
static const wt_bank_t *banks[INIT_THREADS];

/* Only the tested module's malloc is redirected by the runner. */
void *wt_test_malloc(size_t size)
{
    if (atomic_fetch_add(&allocations, 1) == 0) return NULL;
    return malloc(size);
}

static double now(void)
{
    struct timespec time;
    TEST(clock_gettime(CLOCK_MONOTONIC, &time) == 0);
    return (double)time.tv_sec + (double)time.tv_nsec * 1e-9;
}

static void *initialize(void *arg)
{
    const wt_bank_t **bank = arg;
    atomic_fetch_add(&init_waiting, 1);
    while (!atomic_load(&init_go)) sched_yield();
    *bank = wt_bank_init();
    /* Inspect a period from the far end of the published allocation. */
    TEST(*bank && isfinite(wt_bank_period(*bank, 95, 63, 6)[127]));
    return NULL;
}

static const wt_bank_t *test_init(void)
{
    TEST(wt_bank_init() == NULL);
    pthread_t workers[INIT_THREADS];
    for (int i = 0; i < INIT_THREADS; i++)
        TEST(pthread_create(&workers[i], NULL, initialize, &banks[i]) == 0);
    while (atomic_load(&init_waiting) != INIT_THREADS) sched_yield();
    const double start = now();
    atomic_store(&init_go, 1);
    for (int i = 0; i < INIT_THREADS; i++) {
        TEST(pthread_join(workers[i], NULL) == 0);
        TEST(banks[i] == banks[0]);
    }
    printf("Initialisierung (%d Threads): %.2f ms\n", INIT_THREADS, (now() - start) * 1000.0);
    TEST(wt_bank_init() == banks[0] && atomic_load(&allocations) == 2);
    return banks[0];
}

static void test_bank(const wt_bank_t *bank)
{
    TEST(WT_TABLE_COUNT == 96 && WT_FRAME_COUNT == 64 && WT_LEVEL_COUNT == 7
         && WT_PERIOD_LENGTH == 128 && sizeof(float) == 4);
    uint64_t hash = UINT64_C(14695981039346656037);
    size_t count = 0;
#ifdef WT_TEST_DONOR
    float donor_max_error = 0;
    size_t differing_periods = 0;
    um_tables_init();
    TEST(um__mip(0, 0, 0) != NULL);
#endif
    for (int t = 0; t < WT_TABLE_COUNT; t++)
        for (int f = 0; f < WT_FRAME_COUNT; f++)
            for (int l = 0; l < WT_LEVEL_COUNT; l++) {
                const float *period = wt_bank_period(bank, t, f, l);
                TEST(period == wt_bank_period(bank, 0, 0, 0) + count);
#ifdef WT_TEST_DONOR
                const float *donor = um__mip(t, f, l);
                if (memcmp(period, donor, WT_PERIOD_LENGTH * sizeof(float)) != 0) {
                    ++differing_periods;
                    for (int i = 0; i < WT_PERIOD_LENGTH; ++i) {
                        const float error = fabsf(period[i] - donor[i]);
                        donor_max_error = fmaxf(donor_max_error, error);
                        if (!(error <= 1e-6f)) {
                            fprintf(stderr, "Donor-Bank %d/%d/%d/%d: Fehler %.9g\n", t, f, l, i, error);
                            exit(1);
                        }
                    }
                }
#endif
                for (int i = 0; i < WT_PERIOD_LENGTH; i++) {
                    uint32_t bits;
                    TEST(isfinite(period[i]));
                    memcpy(&bits, period + i, sizeof bits);
                    hash = (hash ^ bits) * UINT64_C(1099511628211);
                }
                count += WT_PERIOD_LENGTH;
            }
    printf("Bank-Fingerprint: %016llx, %zu float-Samples, %zu Bytes\n",
           (unsigned long long)hash, count, count * sizeof(float));
#ifdef WT_TEST_DONOR
    printf("Donor-Bank: %zu Perioden mit Bitabweichung, maximaler Fehler %.9g\n",
           differing_periods, donor_max_error);
#endif
}

static float sample(const wt_bank_t *bank, wt_wave_t wave, float frame, float hz, float phase)
{
    wt_osc_t osc;
    wt_reset(&osc, phase);
    TEST(wt_prepare(&osc, bank, 0, wave, frame, hz, 48000));
    return wt_render(&osc, 1);
}

static void test_interpolation(const wt_bank_t *bank)
{
    const float phase = 127.5f / WT_PERIOD_LENGTH;
    const float *period = wt_bank_period(bank, 0, 0, 0);
    TEST(fabsf(sample(bank, WT_SCAN, 0, 100, phase) - 0.5f * (period[127] + period[0])) < 1e-7f);
    TEST(sample(bank, WT_SCAN, -1, 100, phase) == sample(bank, WT_SCAN, 0, 100, phase));
    TEST(sample(bank, WT_SCAN, 61, 100, phase) == sample(bank, WT_SCAN, 60, 100, phase));
    const float first = sample(bank, WT_SCAN, 29, 100, phase);
    const float second = sample(bank, WT_SCAN, 30, 100, phase);
    TEST(fabsf(first - second) > 1e-5f);
    TEST(fabsf(sample(bank, WT_SCAN, 29.5f, 100, phase) - (first + second) * 0.5f) < 1e-7f);

    const float band_phase = 15.0f / WT_PERIOD_LENGTH;
    for (int w = WT_TRIANGLE; w <= WT_SAW; w++) {
        TEST(sample(bank, (wt_wave_t)w, NAN, 100, band_phase) == wt_bank_period(bank, 0, w, 0)[15]);
        TEST(sample(bank, (wt_wave_t)w, 60, 100, band_phase) == sample(bank, (wt_wave_t)w, 0, 100, band_phase));
    }
    const float a = wt_bank_period(bank, 0, WT_SAW, 3)[15];
    const float b = wt_bank_period(bank, 0, WT_SAW, 4)[15];
    const float hz = 18500.0f / (64.0f / exp2f(3.5f));
    TEST(fabsf(a - b) > 1e-5f);
    TEST(fabsf(sample(bank, WT_SAW, 0, hz, band_phase) - (a + b) * 0.5f) < 1e-6f);
}

static void test_voice(const wt_bank_t *bank)
{
    const float rates[] = {44100, 48000, 96000};
    for (unsigned r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        wt_osc_t a, b;
        wt_reset(&a, 0.975f);
        wt_reset(&b, -0.75f);
        TEST(wt_prepare(&a, bank, 0, WT_SAW, 0, rates[r] / 20, rates[r]));
        TEST(wt_prepare(&b, bank, 1, WT_TRIANGLE, 0, 100, rates[r]));
        wt_render(&a, 1);
        TEST(fabsf(a.phase - 0.025f) < 1e-6f && b.phase == 0.25f);
        TEST(wt_prepare(&a, bank, 0, WT_SCAN, 0, rates[r] / 10, rates[r]));
        for (int i = 0; i < 16; i++)
            wt_render(&a, (float)i / 16);
        /* 0.025 + 16 * 0.05 + 0.05 * (0+...+15)/16, modulo one cycle. */
        TEST(fabsf(a.phase - 0.2f) < 2e-6f);
        int wraps = 0;
        for (int i = 0; i < (int)rates[r]; i++) {
            const float previous = b.phase;
            wt_render(&b, 1);
            wraps += b.phase < previous;
        }
        TEST(wraps == 100 && fabsf(b.phase - 0.25f) < 0.001f);
    }

    wt_osc_t osc;
    wt_reset(&osc, -1e-12f);
    TEST(osc.phase >= 0 && osc.phase < 1 && wt_render(&osc, 1) == 0);
    TEST(!wt_prepare(&osc, bank, -1, WT_SCAN, 0, 440, 48000));
    TEST(!wt_prepare(&osc, bank, 96, WT_SCAN, 0, 440, 48000));
    TEST(!wt_prepare(&osc, bank, 0, (wt_wave_t)60, 0, 440, 48000));
    TEST(!wt_prepare(&osc, bank, 0, WT_SCAN, NAN, 440, 48000));
    TEST(!wt_prepare(&osc, bank, 0, WT_SCAN, 0, INFINITY, 48000));
    TEST(!wt_prepare(&osc, bank, 0, WT_SCAN, 0, 0, 48000));
    TEST(!wt_prepare(&osc, bank, 0, WT_SCAN, 0, 440, NAN));
    TEST(!wt_prepare(&osc, bank, 0, WT_SCAN, 0, 440, 0));
    TEST(!wt_prepare(&osc, NULL, 0, WT_SCAN, 0, 440, 48000));
    TEST(wt_render(&osc, 1) == 0);
    TEST(wt_prepare(&osc, bank, 0, WT_TRIANGLE, 0, 220, 44100));
    TEST(osc.increment == osc.previous_increment);
    TEST(!wt_bank_period(bank, 0, 64, 0) && !wt_bank_period(bank, 0, 0, 7));
}

#ifdef WT_TEST_DONOR
static void test_donor(const wt_bank_t *bank)
{
    const float rates[] = {44100, 48000, 96000};
    const float positions[] = {0, 0.25f, 23.625f, 59.875f, 60, 61, 62, 63};
    float max_error = 0;
    size_t compared = 0;
    um_t *u = um_new(48000);
    TEST(u);
    for (unsigned r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        um_set_rate(u, rates[r]);
        u->osr = u->sr; /* Match MWave's host-rate oscillator for this isolated comparison. */
        um_param(u, P_OSCMODE, MODE_MODERN);
        for (int table = 0; table < WT_TABLE_COUNT; table++) {
            for (unsigned f = 0; f < sizeof positions / sizeof positions[0]; f++) {
                const float position = positions[f];
                const wt_wave_t wave = position > 60 ? (wt_wave_t)(int)position : WT_SCAN;
                um_param(u, P_OSC1 + OP_WT, (float)table);
                um_param(u, P_OSC1 + OP_WAVE, floorf(position));
                u->ps[P_OSC1 + OP_WAVE] = position;
                voice_t *v = &u->v[0];
                v->gate = 1;
                v->dt0[0] = -1;
                wt_osc_t osc;
                wt_reset(&osc, 0.99f);
                float phase = osc.phase;
                for (int note = 45; note <= 129; note += 12) {
                    v->target = (float)note;
                    voice_control(u, v, 0.0f);
                    TEST(wt_prepare(&osc, bank, table, wave, position, mtof((float)note), rates[r]));
                    for (int i = 0; i < 16; i++) {
                        const float ramp = (float)i / 16;
                        const float expected = read_modern(v, 0, phase);
                        const float actual = wt_render(&osc, ramp);
                        max_error = fmaxf(max_error, fabsf(expected - actual));
                        TEST(fabsf(expected - actual) <= 1e-6f);
                        ++compared;
                        phase += v->dt0[0] + (v->dt[0] - v->dt0[0]) * ramp;
                        if (phase >= 1.0f) phase -= 1.0f;
                        TEST(fabsf(phase - osc.phase) <= 1e-7f);
                    }
                }
            }
        }
    }
    um_free(u);
    printf("Donor-Abtastung: %zu Samples, maximaler Fehler %.9g\n", compared, max_error);
}
#endif

static double spectral_bin(const float *samples, int count, float hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < count; i++) {
        const double phase = 6.283185307179586 * hz * i / 48000;
        re += samples[i] * cos(phase);
        im += samples[i] * sin(phase);
    }
    return hypot(re, im) * 2.0 / count;
}

static void test_spectrum(const wt_bank_t *bank)
{
    enum { N = 4800 };
    float samples[N];
    wt_osc_t osc;
    wt_reset(&osc, 0);
    TEST(wt_prepare(&osc, bank, 0, WT_SAW, 0, 100, 48000));
    for (int i = 0; i < N; i++) samples[i] = wt_render(&osc, 1);
    const double low = spectral_bin(samples, N, 300) / spectral_bin(samples, N, 100);
    TEST(isfinite(low) && low > 0.25 && low < 0.4);

    wt_reset(&osc, 0);
    TEST(wt_prepare(&osc, bank, 0, WT_SAW, 0, 15000, 48000));
    for (int i = 0; i < N; i++) samples[i] = wt_render(&osc, 1);
    const double high = spectral_bin(samples, N, 18000) / spectral_bin(samples, N, 15000);
    TEST(isfinite(high) && high < 0.17);
    printf("Spektrum bei 48 kHz: 100Hz H3 %.2f dBc; 15kHz H2-Alias %.2f dBc\n",
           20 * log10(low), 20 * log10(high));
}

static void benchmark(const wt_bank_t *bank)
{
    const int counts[] = {1, 8, 16, 32};
    for (unsigned t = 0; t < sizeof counts / sizeof counts[0]; t++) {
        enum { FRAMES = 480000, SECTION = 16 };
        const int count = counts[t];
        wt_osc_t osc[32] = {0};
        double sum = 0;
        const double start = now();
        for (int pos = 0; pos < FRAMES; pos += SECTION) {
            for (int v = 0; v < count; v++)
                TEST(wt_prepare(&osc[v], bank, v * 3, WT_SCAN,
                                (float)((pos / SECTION + v * 7) % 600) * 0.1f,
                                210.0f + v * 83.0f + (float)(pos % 112), 48000));
            for (int i = 0; i < SECTION; i++)
                for (int v = 0; v < count; v++)
                    sum += wt_render(&osc[v], (float)i / SECTION);
        }
        const double elapsed = now() - start;
        printf("%2d Oszillatoren: %7.2f ms, %6.2f ns/Oszillator-Sample, %.2f%% Echtzeit (Prüfsumme %.4f)\n",
               count, elapsed * 1000.0, elapsed * 1e9 / (FRAMES * count),
               elapsed * 48000 / FRAMES * 100, sum);
    }
}

int main(int argc, char **argv)
{
    (void)argv;
    const wt_bank_t *bank = test_init();
    test_bank(bank);
    test_interpolation(bank);
    test_voice(bank);
    test_spectrum(bank);
#ifdef WT_TEST_DONOR
    test_donor(bank);
#endif
    if (argc == 1) benchmark(bank);
    TEST(atomic_load(&allocations) == 2);
    puts("Wavetable-Tests bestanden");
    return 0;
}
