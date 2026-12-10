/* SPDX-License-Identifier: MPL-2.0 */
#include "dr.h"
#include "presets.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { FRAMES = 16384, EVENT_STEP = 2048, MAX_BLOCK = 256 };
enum { SINGLE, UNISON, ALLOCATION };

typedef struct { int param; float value; } setting_t;
typedef struct {
    const char *name;
    int scenario;
    setting_t settings[12]; /* zero parameter terminates the list */
} fixture_t;

#define WAVE(name, wave, mix) { name, SINGLE, {{wave, 1}, {mix, 0.8f}} }
#define SUB(name, mix) { name, SINGLE, {{mix, 0.8f}} }
#define PAIR {P_O1_SAW, 1}, {P_O2_SQR, 1}, {P_O2_SEMI, 31}
#define BOTH {P_MX_O1, 0.55f}, {P_MX_O2, 0.35f}
#define FILTERS {P_F_BYPASS, 0}, {P_PF_F1LP, 0.45f}, {P_PF_F1HP, 0.25f}, \
                {P_PF_F1BP, 0.2f}, {P_PF_F2LP, 0.65f}
#define ROUTE(name, feed) { name, SINGLE, {PAIR, BOTH, FILTERS, {P_F2_INPUT, feed}} }
#define DIRECT(name, source) { name, SINGLE, {PAIR, {P_F_BYPASS, 0}, {P_MX_O1, 0.55f}, \
                             {P_MX_RING, 0.35f}, {P_PF_PRE, 0.8f}, {P_PF_SRC, source}} }
#define NOISE(name, color) { name, SINGLE, {{P_MX_NOISE, 0.75f}, {P_NOISE_COLOR, color}} }
#define POLY(name, count) { name, ALLOCATION, {{P_O1_TRI, 1}, {P_MX_O1, 0.18f}, {P_VOICES, count}, \
                           {P_E3_R1, 0.75f}} }

static const fixture_t fixtures[] = {
    WAVE("osc1_square", P_O1_SQR, P_MX_O1),
    WAVE("osc1_saw", P_O1_SAW, P_MX_O1),
    WAVE("osc1_triangle", P_O1_TRI, P_MX_O1),
    WAVE("osc1_sine", P_O1_SINE, P_MX_O1),
    WAVE("osc2_square", P_O2_SQR, P_MX_O2),
    WAVE("osc2_saw", P_O2_SAW, P_MX_O2),
    WAVE("osc2_triangle", P_O2_TRI, P_MX_O2),
    WAVE("osc2_sine", P_O2_SINE, P_MX_O2),
    SUB("sub1", P_MX_SUB1),
    SUB("sub2", P_MX_SUB2),
    { "va_pair_bypass", SINGLE, {PAIR, BOTH} },
    { "sync_hard", SINGLE, {PAIR, BOTH, {P_SYNC, SY_HARD}} },
    { "sync_soft", SINGLE, {PAIR, BOTH, {P_SYNC, SY_SOFT}} },
    { "linear_fm", SINGLE, {PAIR, BOTH, {P_O1_FM, 0.72f}} },
    { "ring_only", SINGLE, {PAIR, {P_MX_RING, 0.9f}} },
    NOISE("noise_white", NC_WHITE),
    NOISE("noise_pink", NC_PINK),
    NOISE("noise_red", NC_RED),
    ROUTE("f2_mix_parallel", F2I_MIX),
    ROUTE("f2_notch_serial", F2I_NOTCH),
    ROUTE("f2_bp_serial", F2I_BP),
    ROUTE("f2_off", F2I_OFF),
    { "f1_bp_inverted", SINGLE, {PAIR, BOTH, FILTERS, {P_BP_INVERT, 1}} },
    DIRECT("direct_osc1_sine", PS_O1SINE),
    DIRECT("direct_osc2_sine", PS_O2SINE),
    DIRECT("direct_ring", PS_RING),
    DIRECT("direct_mix", PS_MIX),
    { "feedback", SINGLE, {PAIR, BOTH, FILTERS, {P_FEEDBACK, 0.85f}} },
    { "unison_4", UNISON, {{P_O1_SAW, 1}, {P_MX_O1, 0.55f}, {P_UNI_VOICES, 2},
                           {P_UNI_DETUNE, 0.8f}, {P_SPREAD, 0.85f}} },
    POLY("allocate_8", 0),
    POLY("allocate_16", 1),
    POLY("allocate_32", 2),
};

static void configure(dr_t *engine, const fixture_t *fixture)
{
    float values[DR_NPARAM];
    dr_preset_values(0, values);
    const int disabled[] = {
        P_O1_SQR, P_O1_SAW, P_O1_TRI, P_O1_SINE,
        P_O2_SQR, P_O2_SAW, P_O2_TRI, P_O2_SINE,
        P_MX_O1, P_MX_O2, P_MX_SUB1, P_MX_SUB2, P_MX_NOISE, P_MX_RING,
        P_FEEDBACK, P_FX_ON, P_ARP_ON, P_PORTA_ON, P_O1_PWM, P_O2_PWM,
        P_PF_PRE, P_PF_F1LP, P_PF_F1HP, P_PF_F1BP, P_PF_F2LP, P_E3_LOOP
    };
    for (size_t i = 0; i < sizeof disabled / sizeof disabled[0]; i++)
        values[disabled[i]] = 0;
    values[P_F_BYPASS] = 1;
    values[P_KBD_MODE] = fixture->scenario == UNISON ? KM_UNISON : KM_POLY;
    values[P_O1_SEMI] = values[P_O2_SEMI] = 24;
    values[P_F1_FREQ] = 0.66f;
    values[P_F2_FREQ] = 0.74f;
    values[P_E3_DELAY] = values[P_E3_A] = 0;
    values[P_E3_D2L] = values[P_E3_S] = 1;
    values[P_E3_R1] = values[P_E3_R2] = 0.2f;
    values[P_E3_R2L] = 0;
    values[P_VOLUME] = 0.6f;
    for (int p = 0; p < DR_NPARAM; p++)
        dr_param(engine, p, values[p]);
    for (const setting_t *s = fixture->settings; s->param; s++)
        dr_param(engine, s->param, s->value);
    dr_vcm(engine, 0);
}

static int event(dr_t *engine, const fixture_t *fixture, int step)
{
    if (fixture->scenario != ALLOCATION) {
        if (step == 0) dr_note_on(engine, 53, 0.8f);
        if (step == 4) dr_note_off(engine, 53);
        return step == 0 ? (fixture->scenario == UNISON ? 4 : 1) : -1;
    }

    const int count = 8 << (int)dr_get(engine, P_VOICES);
    switch (step) {
    case 0:
        for (int i = 0; i < count; i++) dr_note_on(engine, 36 + i, 0.65f);
        return count;
    case 1:
        dr_note_on(engine, 84, 0.85f); /* full, with no released voices */
        return count;
    case 2:
        dr_note_off(engine, 38);
        return count; /* release tail stays allocated */
    case 3:
        dr_note_on(engine, 87, 0.75f); /* full, with one released voice */
        return count;
    case 4:
        dr_all_off(engine);
        return 0;
    case 5:
        dr_note_on(engine, 57, 0.85f);
        return 1;
    case 6:
        dr_note_off(engine, 57);
        return -1;
    default:
        return -1;
    }
}

static int render(const fixture_t *fixture, int rate, int block, FILE *output)
{
    dr_t *engine = dr_new((float)rate);
    if (!engine) return 0;
    configure(engine, fixture);
    float left[MAX_BLOCK], right[MAX_BLOCK], stereo[2 * MAX_BLOCK];
    float peak = 0;
    int ok = 1;
    for (int pos = 0; pos < FRAMES && ok;) {
        if (pos % EVENT_STEP == 0) {
            int expected = event(engine, fixture, pos / EVENT_STEP);
            if (expected >= 0 && dr_active(engine) != expected) {
                fprintf(stderr, "%s at frame %d: expected %d active voices, got %d\n",
                        fixture->name, pos, expected, dr_active(engine));
                ok = 0;
                break;
            }
        }
        int until_event = EVENT_STEP - pos % EVENT_STEP;
        int n = block < until_event ? block : until_event;
        dr_render(engine, left, right, n);
        for (int i = 0; i < n; i++) {
            if (!isfinite(left[i]) || !isfinite(right[i])) ok = 0;
            peak = fmaxf(peak, fmaxf(fabsf(left[i]), fabsf(right[i])));
            stereo[2 * i] = left[i];
            stereo[2 * i + 1] = right[i];
        }
        if (fwrite(stereo, sizeof(float), (size_t)(2 * n), output) != (size_t)(2 * n))
            ok = 0;
        pos += n;
    }
    dr_free(engine);
    return ok && peak > 0.0001f;
}

int main(int argc, char **argv)
{
    const uint16_t endian = 1;
    if (argc != 2 || sizeof(float) != 4 || FLT_RADIX != 2 || FLT_MANT_DIG != 24 ||
        *(const unsigned char *)&endian != 1) {
        fprintf(stderr, "Usage: regression OUTPUT_DIR (little-endian binary32 required)\n");
        return 1;
    }
    const int rates[] = {44100, 48000};
    const int blocks[] = {63, 256};
    for (size_t i = 0; i < sizeof fixtures / sizeof fixtures[0]; i++) {
        for (size_t j = 0; j < sizeof rates / sizeof rates[0]; j++) {
            char path[4096];
            int len = snprintf(path, sizeof path, "%s/%s-%d-%d.f32",
                               argv[1], fixtures[i].name, rates[j], blocks[j]);
            if (len < 0 || (size_t)len >= sizeof path) return 1;
            FILE *output = fopen(path, "wb");
            if (!output) { perror(path); return 1; }
            int ok = render(&fixtures[i], rates[j], blocks[j], output);
            if (fclose(output) != 0 || !ok) {
                fprintf(stderr, "Failed to render %s\n", path);
                return 1;
            }
        }
    }
    return 0;
}
