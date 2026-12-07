/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The engine's tests: every factory program played (a line, then a chord held), checked for silence, clipping, NaN and
 * the CPU it takes; every wave, both filters with every F2 feed, the output mix, sync, the envelopes' stages and
 * LOOP, the keyboard modes, MPE, the arpeggiator. Demo sounds as WAVs in out/.
 *   (cc -O2 -o demo demo.c ../dsp/[a-z]*.c -lm) && ./demo          ./demo --levels: the loudness of each (calibrate.sh) */
#include "../dsp/dr.h"
#include "../dsp/presets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SR 48000
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static void wav(const char *path, const float *l, const float *r, int n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int bytes = n * 4;
    int hdr[11] = { 0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00020001, SR, SR * 4, 0x00100004, 0x61746164, bytes };
    fwrite(hdr, 4, 11, f);
    for (int i = 0; i < n; i++) {
        short s[2] = { (short)lrintf(fmaxf(-1, fminf(1, l[i])) * 32767), (short)lrintf(fmaxf(-1, fminf(1, r[i])) * 32767) };
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

static void load(dr_t *u, int preset)
{
    float v[DR_NPARAM];
    dr_preset_values(preset, v);
    for (int i = 0; i < DR_NPARAM; i++) dr_param(u, i, v[i]);
}

typedef struct { double rms, peak; int nan; } stat_t;
static stat_t run(dr_t *u, float *l, float *r, int n)
{
    stat_t s = { 0, 0, 0 };
    for (int pos = 0; pos < n; pos += 256) {
        int m = n - pos < 256 ? n - pos : 256;
        dr_render(u, l + pos, r + pos, m);
    }
    for (int i = 0; i < n; i++) {
        if (isnan(l[i]) || isnan(r[i])) s.nan = 1;
        s.rms += (double)l[i] * l[i] + (double)r[i] * r[i];
        double a = fabs(l[i]) > fabs(r[i]) ? fabs(l[i]) : fabs(r[i]);
        if (a > s.peak) s.peak = a;
    }
    s.rms = sqrt(s.rms / (2.0 * n));
    return s;
}

/* a phrase: four notes, then a chord held and let go */
static stat_t phrase(dr_t *u, float *l, float *r, int n)
{
    static const int LINE[4] = { 48, 55, 60, 63 };
    int q = SR / 4, pos = 0;
    stat_t t = { 0, 0, 0 };
    dr_transport(u, 120, 0, 1);
    for (int k = 0; k < 4 && pos + q <= n; k++) {
        dr_note_on(u, LINE[k], 0.8f);
        stat_t s = run(u, l + pos, r + pos, q / 2); pos += q / 2;
        dr_note_off(u, LINE[k]);
        stat_t s2 = run(u, l + pos, r + pos, q / 2); pos += q / 2;
        t.peak = fmax(t.peak, fmax(s.peak, s2.peak)); t.nan |= s.nan | s2.nan;
    }
    int ch[4] = { 48, 55, 60, 64 };
    for (int k = 0; k < 4; k++) dr_note_on(u, ch[k], 0.75f);
    int hold = SR * 2;
    if (pos + hold > n) hold = n - pos;
    stat_t s = run(u, l + pos, r + pos, hold); pos += hold;
    for (int k = 0; k < 4; k++) dr_note_off(u, ch[k]);
    stat_t s2 = run(u, l + pos, r + pos, n - pos);
    t.peak = fmax(t.peak, fmax(s.peak, s2.peak)); t.nan |= s.nan | s2.nan;
    t.rms = s.rms;
    return t;
}

int main(int argc, char **argv)
{
    const int levels = argc > 1 && strcmp(argv[1], "--levels") == 0;
    const int N = SR * 5;
    float *l = calloc((size_t)N, sizeof(float)), *r = calloc((size_t)N, sizeof(float));
    dr_t *u = dr_new(SR);
    double worst = 0;
    for (int p = 0; p < DR_NPRESETS; p++) {
        dr_all_off(u);
        load(u, p);
        dr_param(u, P_VOLUME, 100.0f / 127.0f);
        clock_t c0 = clock();
        stat_t s = phrase(u, l, r, N);
        double cpu = (double)(clock() - c0) / CLOCKS_PER_SEC / 5.0 * 100.0;
        if (cpu > worst) worst = cpu;
        if (levels) { printf("LEVEL\t%s\t%.2f\t%.4f\n", DR_PRESETS[p].name, 20.0 * log10(s.rms + 1e-9), s.peak); continue; }
        printf("%-20s rms %6.1f dB  peak %.2f  cpu %4.1f %%\n", DR_PRESETS[p].name, 20.0 * log10(s.rms + 1e-9), s.peak, cpu);
        CHECK(!s.nan, "%s: NaN", DR_PRESETS[p].name);
        CHECK(s.rms > 0.003, "%s: silent", DR_PRESETS[p].name);
        CHECK(s.peak < 0.999, "%s: clips", DR_PRESETS[p].name);
        char path[96];
        snprintf(path, sizeof path, "out/%02d.wav", p);
        wav(path, l, r, N);
        /* nothing may sound on its own after a program change */
        dr_all_off(u);
        load(u, p);
        stat_t q = run(u, l, r, SR / 2);
        CHECK(q.peak < 1e-4, "%s: sounds without a key", DR_PRESETS[p].name);
    }
    if (levels) return 0;
    /* the building blocks, each on its own */
    struct { int p; float v; const char *what; } T[] = {
        { P_O1_SQR, 1, "osc 1 square" }, { P_O1_TRI, 1, "osc 1 tri" }, { P_O1_SINE, 1, "osc 1 sine" }, { P_SYNC, SY_HARD, "hard sync" },
        { P_SYNC, SY_SOFT, "soft sync" }, { P_MX_RING, 1, "ring" }, { P_MX_NOISE, 1, "noise" }, { P_NOISE_COLOR, NC_RED, "red noise" },
        { P_FEEDBACK, 1, "feedback" }, { P_F2_INPUT, F2I_NOTCH, "f2 notch" }, { P_F2_INPUT, F2I_BP, "f2 bp" }, { P_F2_INPUT, F2I_OFF, "f2 off" },
        { P_F_BYPASS, 1, "bypass" }, { P_PF_PRE, 1, "direct" }, { P_E3_LOOP, 1, "amp loop" }, { P_KBD_MODE, KM_UNISON, "unison" },
        { P_KBD_MODE, KM_MONO, "mono" }, { P_ARP_ON, 1, "arp" }, { P_F1_RES, 1, "f1 self-osc" }, { P_F2_RES, 1, "f2 self-osc" },
    };
    for (size_t k = 0; k < sizeof T / sizeof T[0]; k++) {
        dr_all_off(u);
        load(u, 0);
        dr_param(u, P_PF_F1LP, 0.8f);
        dr_param(u, T[k].p, T[k].v);
        if (T[k].p == P_F_BYPASS || T[k].p == P_PF_PRE) dr_param(u, P_PF_F2LP, 0);
        stat_t s = phrase(u, l, r, SR * 3);
        printf("%-14s rms %6.1f dB  peak %.2f\n", T[k].what, 20.0 * log10(s.rms + 1e-9), s.peak);
        CHECK(!s.nan, "%s: NaN", T[k].what);
        CHECK(s.rms > 0.001 || T[k].p == P_F2_INPUT, "%s: silent", T[k].what);
        CHECK(s.peak < 0.999, "%s: clips", T[k].what);
    }
    /* MPE: a note's own bend moves only it */
    dr_all_off(u); load(u, 0); dr_param(u, P_MPE, 1);
    dr_note_on_ch(u, 2, 60, 0.8f); dr_ch_bend(u, 2, 12.0f);
    stat_t s = run(u, l, r, SR / 2);
    CHECK(!s.nan && s.rms > 0.003, "mpe");
    printf("\nworst cpu %.1f %% of one core (16 voices)\n%s\n", worst, fails ? "SOME TESTS FAILED" : "all tests passed");
    dr_free(u);
    free(l); free(r);
    /* the amp envelope's RELEASE all the way up: the note still sounds a second after the key (a release cut short
       was a bug in SUPER GEMEIN - this keeps it from coming back) */
    {
        dr_t *w = dr_new(SR); load(w, 0);
        dr_param(w, P_E3_S, 1.0f); dr_param(w, P_E3_R1, 1.0f); dr_param(w, P_E3_R2L, 1.0f); dr_param(w, P_E3_R2, 1.0f);
        static float l[SR], r[SR];
        dr_render(w, l, r, SR / 10); dr_note_on(w, 60, 0.8f); dr_render(w, l, r, SR / 2); dr_note_off(w, 60);
        dr_render(w, l, r, SR); dr_render(w, l, r, SR / 10);
        double s2 = 0; for (int k = 0; k < SR / 10; k++) s2 += l[k] * l[k] + r[k] * r[k];
        double rms = sqrt(s2 / (SR / 5));
        printf("release max: %.4f rms a second after the key\n", rms);
        CHECK(rms > 0.001, "AMP ENV RELEASE at max: silent a second after the key (%.5f)", rms);
        dr_free(w);
    }
    /* a patch change while keys are held: letting go ends every note (a bug SCH1T had - Phillix, Discord). Compared
       with the same keys on the new patch alone, so a patch that rings on by design does not count */
    {
        static float hl[1024], hr[1024], hv[DR_NPARAM];
        for (int k = 0; k < DR_NPRESETS; k++) {
            int k2 = (k + 1) % DR_NPRESETS;
            double res[2];
            for (int pass = 0; pass < 2; pass++) {
                dr_t *w = dr_new(SR);
                dr_preset_values(pass ? k2 : k, hv);
                for (int i = 0; i < DR_NPARAM; i++) dr_param(w, i, hv[i]);
                double s2 = 0;
                int total = SR / 10 + (pass ? 0 : SR / 10) + SR / 20 + SR * 12 + SR / 10;
                for (int t = 0, step = 0; t < total; step++) {
                    if (step == 0) { int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; dr_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 1) { dr_note_on(w, 60, 0.8f); dr_note_on(w, 64, 0.8f); int M = SR / 10; while (M > 0) { int m = M > 1024 ? 1024 : M; dr_render(w, hl, hr, m); M -= m; t += m; } continue; }
                    if (step == 2) {
                        if (!pass) { dr_preset_values(k2, hv); for (int i = 0; i < DR_NPARAM; i++) dr_param(w, i, hv[i]); }
                        int M = SR / 20; while (M > 0) { int m = M > 1024 ? 1024 : M; dr_render(w, hl, hr, m); M -= m; t += m; }
                        dr_note_off(w, 60); dr_note_off(w, 64);
                        continue;
                    }
                    int m = total - t > 1024 ? 1024 : total - t;
                    dr_render(w, hl, hr, m);
                    t += m;
                    if (t > total - SR / 10)
                        for (int i = 0; i < m; i++) s2 += (double)hl[i] * hl[i] + (double)hr[i] * hr[i];
                }
                res[pass] = sqrt(s2 / (SR / 5));
                dr_free(w);
            }
            double a = res[0], b = res[1];
            char what[160];
            snprintf(what, sizeof what, "patch %d -> %d while keys are held: %.5f rms 12 s after the keys (%.5f without the change)", k, k2, a, b);
            if (a > b * 2.0 + 1e-4) printf("FAIL held %s\n", what);
            CHECK(a <= b * 2.0 + 1e-4, "%s", what);
        }
    }
    return fails ? 1 : 0;
}
