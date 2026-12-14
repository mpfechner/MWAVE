/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The engine: voices (two oscillators with their waves switched in together and a sub under each, the ring, the noise,
 * FILTER 1 - a 2-pole state-variable filter with all three outputs - and FILTER 2 - a 4-pole ladder fed by the mix,
 * FILTER 1's notch or its band pass -, the output mix, three seven-stage envelopes, three LFOs and a sample &
 * hold, the modulation matrix), POLY / MONO / UNISON, portamento, MPE, the arpeggiator, the effects.
 * Each voice is a little its own, as on an analog instrument: its oscillators a hair off and drifting slowly, its
 * filters a touch higher or lower. */
#include "dr.h"
#include "wavetable.h"
#include "fx.h"
#include "swtd_vcm.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TWO_PI 6.28318530718f
#define PI_F 3.14159265359f
#define CHUNK 16                         /* samples between the modulation's updates */

/* an envelope: 0 idle, 1 delay, 2 attack, 3 decay 1, 4 decay 2, 5 sustain, 6 release 1, 7 release 2 */
typedef struct { int stage; float lvl, t; } env_t;
typedef struct { float s[4]; } ladder_t;

typedef struct {
    int on, gate, note, ch, held_by_pedal;
    unsigned age;
    float vel, rnd_note, det, pan_off;   /* det: cents (unison), pan_off: -1..1 (unison, spread) */
    float pitch, target;                 /* semitones (portamento) */
    wt_osc_t osc3, osc3_from;
    float osc3_level, osc3_position, osc3_increment, osc3_fade;
    int osc3_table, osc3_mode;
    float ph1, ph2, phs1, phs2, dir1;    /* dir1: OSC 1's direction (soft sync turns it back) */
    float s1, s2;                        /* FILTER 1's state */
    ladder_t f2;
    env_t env[3];
    float envout[3];
    float lph[3], lsa[3], lsb[3], lval[3], shv, sht, shph;
    float since;                         /* seconds since the key (LFO 1's delay) */
    float mbend, mpress, mslide;         /* MPE: its own */
    float gain, pl, pr;                  /* the amp, its pan's gains (smoothed) */
    float fb;                            /* its own output, a sample ago (FEEDBACK) */
    float ugain;                         /* (a unison stack: each voice quieter, the whole as loud as one) */
    float pk[7], red;                    /* pink and red noise */
    float drift1, drift2, cutoff_off;    /* the analog in it: its own small offsets */
    float dph;                           /* its drift's slow phase */
    float mlast[NMD];                    /* the matrix a chunk ago (for what modulates the LFOs) */
    uint32_t rnd;
} voice_t;

typedef struct { float gate[16], vel[16]; } pattern_t;

struct dr {
    float sr, v[DR_NPARAM];
    voice_t vo[DR_MAXVOICE];
    const wt_bank_t *wavetable;
    int nvoice;
    swtd_vcm_card_t vcm[DR_MAXVOICE];   /* VCM: each voice its own fixed character */
    float vcm_amt;
    unsigned clock;
    float bend, wheel, press, bright;
    float chbend[17], chpress[17], chslide[17];
    int sustain;
    int stack[128], stack_ch[128], nstack;
    float stack_vel[128];
    float last_pitch;
    int newest;
    /* LFOs (their free-running phase), S&H */
    float gph[3], gsa[3], gsb[3], gval[3];
    float gshph, gshv, gsht, gshval;
    uint32_t rnd;
    double bpm, ppq; int playing;
    /* arpeggiator */
    int arp_notes[128]; float arp_vel[128]; int arp_n;
    int arp_latched, arp_keys_down;
    double arp_t;
    int arp_step, arp_pos, arp_dir, arp_shown;
    int arp_cur[32], arp_ncur;
    double arp_off_at; int arp_sounding;
    double last_ppq; int was_playing;
    dr_fx_t fx;
    float out_level, overload_t;
    unsigned char kcount[16 * 128];   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned kagain[16 * 128];   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyclock;
};

/* ----------------------------------------------------------------------------------- helpers --- */
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float u(const dr_t *s, int p) { return s->v[p]; }
static inline float bp(const dr_t *s, int p) { return dr_bip(s->v[p]); }
static inline int ch(const dr_t *s, int p) { return (int)lrintf(s->v[p]); }
static inline float frand(uint32_t *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return (float)(*r >> 8) / 16777216.0f; }
static inline float sgnsq(float x) { return x * fabsf(x); }
static inline float fast_tanh(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float n2f(float n) { return 440.0f * exp2f((n - 69.0f) / 12.0f); }
static inline float wrap1(float t) { return t - floorf(t); }

static inline float blep(float t, float dt)
{
    if (t < dt) { float x = t / dt; return x + x - x * x - 1.0f; }
    if (t > 1.0f - dt) { float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}
static inline float saw_bl(float t, float dt) { return 1.0f - 2.0f * t + blep(t, dt); }
static inline float sqr_bl(float t, float dt, float pw)
{
    float y = t < pw ? 1.0f : -1.0f;
    y += blep(t, dt);
    float t2 = t - pw; if (t2 < 0) t2 += 1.0f;
    y -= blep(t2, dt);
    return y;
}
static inline float tri_of(float t) { return 1.0f - 4.0f * fabsf(t - 0.5f); }
/* (a sine with the hardware's slight lean: a breath of second harmonic) */
static inline float sine_of(float t) { float s = sinf(TWO_PI * t); return s + 0.03f * s * s - 0.015f; }

/* ------------------------------------------------------------------------------- the patterns --- */
#define G1 { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
static const pattern_t PATTERNS[DR_NPATTERN] = {
    { G1, G1 },
    { G1, { 1, .6f, .6f, .6f, 1, .6f, .6f, .6f, 1, .6f, .6f, .6f, 1, .6f, .6f, .6f } },
    { G1, { 1, .6f, .6f, 1, .6f, .6f, 1, .6f, 1, .6f, .6f, 1, .6f, .6f, 1, .6f } },
    { { 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1 }, G1 },
    { { 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1 }, { 1, .6f, 0, .8f, 1, .6f, 0, .8f, 1, .6f, 0, .8f, 1, .6f, 0, .8f } },
    { { 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0 }, G1 },
    { { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0 }, G1 },
    { { 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0 }, { 1, 0, 0, .8f, 0, 0, 1, 0, 0, 0, .8f, 0, 1, 0, 0, 0 } },
    { { 1, .5f, 1, 0, 1, .5f, 0, 1, 1, .5f, 1, 0, 1, 0, 1, .5f }, G1 },
    { { 1, 1, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0 }, G1 },
    { { 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 1, .6f, .6f, 1, .6f, .6f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
    { G1, { 1, .5f, .75f, .5f, 1, .5f, .75f, .5f, 1, .5f, .75f, .5f, 1, .5f, .75f, .5f } },
    { { 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1 }, { 1, 0, .6f, .8f, 1, 0, .6f, .8f, 1, 0, .6f, .8f, 1, 0, .6f, .8f } },
    { { 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0 }, G1 },
    { G1, { 1, .45f, .55f, .65f, .75f, .85f, .95f, .5f, 1, .45f, .55f, .65f, .75f, .85f, .95f, .5f } },
    { G1, G1 },
};
#undef G1
static const float DIV_BEATS[NAD] = { 1.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f };

/* ------------------------------------------------------------------------------------- setup --- */
static const int VOICES[] = { 8, 16, 32 };
static const int UNIV[] = { 2, 3, 4, 6, 8, 16 };

dr_t *dr_new(float sr)
{
    dr_t *s = (dr_t *)calloc(1, sizeof(dr_t));
    if (!s) return 0;
    for (int p = 0; p < DR_NPARAM; p++) s->v[p] = dr_param_info(p)->def;
    s->wavetable = wt_bank_init();
    s->rnd = 0x9E3779B9u;
    s->bright = 0.5f;
    for (int c = 0; c < 17; c++) s->chslide[c] = 0.5f;
    s->nvoice = 16;
    s->vcm_amt = -1.0f;
    dr_vcm(s, 0.0f);
    s->last_pitch = 60;
    for (int i = 0; i < DR_MAXVOICE; i++) {
        voice_t *v = &s->vo[i];
        v->rnd = 0x1234567u * (uint32_t)(i + 1);
        /* each voice its own: a few cents off, its filters a little apart (as on an analog polysynth's voice cards) */
        v->drift1 = (frand(&v->rnd) - 0.5f) * 3.0f;
        v->drift2 = (frand(&v->rnd) - 0.5f) * 3.0f;
        v->cutoff_off = (frand(&v->rnd) - 0.5f) * 0.8f;
        v->dph = frand(&v->rnd);
    }
    if (!dr_fx_init(&s->fx, sr)) { free(s); return 0; }
    dr_set_rate(s, sr);
    return s;
}

void dr_free(dr_t *s)
{
    if (!s) return;
    dr_fx_free(&s->fx);
    free(s);
}

void dr_set_rate(dr_t *s, float sr)
{
    if (sr < 8000.0f) sr = 44100.0f;
    if (sr != s->sr) { dr_fx_free(&s->fx); dr_fx_init(&s->fx, sr); }
    s->sr = sr;
    for (int i = 0; i < DR_MAXVOICE; i++) {
        voice_t *v = &s->vo[i];
        v->on = 0; v->gate = 0;
        for (int e = 0; e < 3; e++) { v->env[e].stage = 0; v->env[e].lvl = 0; }
    }
    s->arp_n = 0; s->arp_sounding = 0; s->nstack = 0;
    dr_fx_clear(&s->fx);
}

static void voice_release(dr_t *s, voice_t *v);

void dr_param(dr_t *s, int p, float v)
{
    if (p < 0 || p >= DR_NPARAM) return;
    if (p >= P_MX_O3 && !isfinite(v)) v = dr_param_info(p)->def;
    s->v[p] = clampf(v, 0.0f, dr_param_max(p));
    if (p == P_VOICES) {
        int n = VOICES[ch(s, P_VOICES)];
        for (int i = n; i < DR_MAXVOICE; i++) s->vo[i].on = 0;
        s->nvoice = n;
    }
    if (p == P_ARP_ON && s->v[p] < 0.5f) {
        for (int i = 0; i < s->nvoice; i++) if (s->vo[i].gate) voice_release(s, &s->vo[i]);
        s->arp_sounding = 0; s->arp_latched = 0; s->arp_n = 0; s->arp_ncur = 0;
    }
}
float dr_get(const dr_t *s, int p) { return p >= 0 && p < DR_NPARAM ? s->v[p] : 0.0f; }

void dr_transport(dr_t *s, double bpm, double ppq, int playing) { s->bpm = bpm; s->ppq = ppq; s->playing = playing; }

float dr_tempo(const dr_t *s)
{
    if (ch(s, P_ARP_SYNC) && s->bpm > 0) return (float)s->bpm;
    return dr_tempo_of(u(s, P_ARP_TEMPO));
}

/* -------------------------------------------------------------------------------- envelopes --- */
/* the seven stages: each runs toward its target as a capacitor charges (the attack toward a little above the top, so
   it is nearly straight, as on an analog envelope); a time of OFF skips its stage. LOOP: from the sustain back to the
   attack while the key is held. */
typedef struct { float delay, a, d1, d2l, d2, s, r1, r2l, r2; int loop; } envp_t;

static void envp(const dr_t *s, int e, envp_t *o)
{
    const float *p = &s->v[P_E1_DELAY + DR_ENVP * e];
    o->delay = dr_env_time(p[0]);
    o->a = fmaxf(0.002f, dr_env_time(p[1]));
    o->d1 = dr_env_time(p[2]); o->d2l = p[3];
    o->d2 = dr_env_time(p[4]); o->s = p[5];
    o->r1 = dr_env_time(p[6]); o->r2l = p[7];
    o->r2 = fmaxf(0.002f, dr_env_time(p[8]));
    o->loop = p[9] > 0.5f;
}

static inline int toward(env_t *e, float target, float T, float dt)
{
    if (T <= 0.0f) { e->lvl = target; return 1; }
    float c = 1.0f - expf(-dt * 4.0f / T);
    e->lvl += (target - e->lvl) * c;
    if (fabsf(e->lvl - target) < 2e-3f) { e->lvl = target; return 1; }
    return 0;
}

static float env_tick(env_t *e, const envp_t *p, float dt)
{
    switch (e->stage) {
    case 1:
        e->t += dt;
        if (e->t >= p->delay) e->stage = 2;
        break;
    case 2: {
        /* (toward 1.35: a gently bowed, nearly straight rise) */
        float c = 1.0f - expf(-dt * 1.1f / p->a);
        e->lvl += (1.35f - e->lvl) * c;
        if (e->lvl >= 1.0f) { e->lvl = 1.0f; e->stage = 3; }
        break;
    }
    case 3: if (toward(e, p->d2l, p->d1, dt)) e->stage = 4; break;
    case 4: if (toward(e, p->s, p->d2, dt)) e->stage = 5; break;
    case 5:
        toward(e, p->s, 0.02f, dt);
        if (p->loop) { e->stage = 2; }
        break;
    case 6: if (toward(e, p->r2l, p->r1, dt)) e->stage = 7; break;
    case 7:
        if (toward(e, 0.0f, p->r2, dt) || e->lvl < 1e-4f) { e->lvl = 0; e->stage = 0; }
        break;
    default: e->lvl = 0;
    }
    return e->lvl;
}
static void env_gate(env_t *e, const envp_t *p) { e->t = 0; e->stage = p->delay > 0.0f ? 1 : 2; }
static void env_release(env_t *e) { if (e->stage) e->stage = 6; }

/* -------------------------------------------------------------------------------------- LFOs --- */
static const int LB[3] = { P_L1_SHAPE, P_L2_SHAPE, P_L3_SHAPE };
static inline float lfo_shape(int shape, float t, float sa, float sb)
{
    switch (shape) {
    case 0: return sinf(TWO_PI * t);
    case 1: return 1.0f - 4.0f * fabsf(wrap1(t + 0.25f) - 0.5f);
    case 2: return 2.0f * t - 1.0f;
    case 3: return 1.0f - 2.0f * t;
    case 4: return t < 0.5f ? 1.0f : -1.0f;
    case 5: return t < 0.2f ? 1.0f : -1.0f;
    case 6: return sa;
    default: { float k = 0.5f - 0.5f * cosf(PI_F * t); return sa + (sb - sa) * k; }
    }
}
float dr_lfo_shape_at(int shape, float t)
{
    static const float R[9] = { 0.6f, -0.4f, 0.9f, -0.8f, 0.2f, -0.1f, 0.7f, -0.6f, 0.6f };
    float k = t * 8.0f; int a = (int)k;
    if (a > 7) a = 7;
    if (shape == 7) return lfo_shape(7, k - (float)a, R[a], R[a + 1]);
    return lfo_shape(shape, wrap1(t), R[a], R[a + 1]);
}
static float lfo_rate(const dr_t *s, int l, float mod)
{
    int sy = ch(s, LB[l] + 2);
    if (sy > 0) return dr_tempo(s) / 60.0f / DR_SYNC_BEATS[sy];
    return dr_lfo_rate_hz(clampf(u(s, LB[l] + 1) + mod, 0.0f, 1.0f));
}
static float sh_rate(const dr_t *s)
{
    int sy = ch(s, P_SH_SYNC);
    if (sy > 0) return dr_tempo(s) / 60.0f / DR_SYNC_BEATS[sy];
    return dr_lfo_rate_hz(u(s, P_SH_RATE));
}

static void lfo_run(dr_t *s, int n)
{
    float dt = (float)n / s->sr;
    for (int l = 0; l < 3; l++) {
        float prev = s->gph[l];
        int sy = ch(s, LB[l] + 2);
        if (sy > 0 && s->playing && s->bpm > 0) s->gph[l] = (float)fmod(s->ppq / DR_SYNC_BEATS[sy], 1.0);
        else s->gph[l] = wrap1(s->gph[l] + lfo_rate(s, l, 0.0f) * dt);
        if (s->gph[l] < prev) { s->gsa[l] = s->gsb[l]; s->gsb[l] = frand(&s->rnd) * 2.0f - 1.0f; }
        s->gval[l] = lfo_shape(ch(s, LB[l]), s->gph[l], s->gsa[l], s->gsb[l]);
    }
    /* the S&H: a new value of noise at each tick, SMOOTH gliding to it */
    float prev = s->gshph;
    s->gshph = wrap1(s->gshph + sh_rate(s) * dt);
    if (s->gshph < prev) s->gsht = frand(&s->rnd) * 2.0f - 1.0f;
    float sm = u(s, P_SH_SMOOTH);
    if (sm <= 0.001f) s->gshv = s->gsht;
    else s->gshv += (s->gsht - s->gshv) * (1.0f - expf(-dt / (0.002f + 0.6f * sm * sm)));
    s->gshval = s->gshv;
}

/* ------------------------------------------------------------------------------ the filters --- */
/* FILTER 2: a ladder (four one-pole stages, zero-delay feedback), its fourth stage out */
typedef struct { float G, k, comp; } ladder_c;
static void ladder_coef(ladder_c *c, float fc, float res, float sr)
{
    float g = tanf(PI_F * clampf(fc, 10.0f, sr * 0.45f) / sr);
    c->G = g / (1.0f + g);
    c->k = 4.15f * res * res;
    c->comp = 1.0f + 0.55f * c->k;
}
static inline float ladder_run(ladder_t *f, const ladder_c *c, float x)
{
    const float G = c->G;
    float S = G * G * G * f->s[0] + G * G * f->s[1] + G * f->s[2] + f->s[3];
    float G4 = G * G * G * G;
    float y4est = (G4 * x + S * (1.0f - G)) / (1.0f + c->k * G4);
    float xx = fast_tanh((x - c->k * y4est) * 0.8f) * 1.25f;
    for (int i = 0; i < 4; i++) {
        float v = (xx - f->s[i]) * G;
        float o = v + f->s[i];
        f->s[i] = o + v;
        xx = o;
    }
    return xx * c->comp * 0.8f;
}

/* FILTER 1: a state-variable filter (trapezoidal), its band pass held in by a soft limit as an OTA's is; LP, HP and
   BP out at once */
typedef struct { float g, k, a1; } svf_c;
static void svf_coef(svf_c *c, float fc, float res, float sr)
{
    c->g = tanf(PI_F * clampf(fc, 10.0f, sr * 0.45f) / sr);
    c->k = 2.0f - 1.96f * res;                    /* (2: no resonance; near 0: it rings on its own) */
    c->a1 = 1.0f / (1.0f + c->g * (c->g + c->k));
}
static inline void svf_run(voice_t *v, const svf_c *c, float x, float *lp, float *bpo, float *hp)
{
    float h = (x - (c->g + c->k) * v->s1 - v->s2) * c->a1;
    float b = c->g * h + v->s1;
    float l = c->g * b + v->s2;
    v->s1 = fast_tanh((c->g * h + b) * 0.5f) * 2.0f;
    v->s2 = c->g * b + l;
    *lp = l; *bpo = b; *hp = h;
}

/* -------------------------------------------------------------------------------- the voice --- */
static const int LT2MD[NLT] = { MD_OFF, MD_PITCH, MD_O1_PITCH, MD_O2_PITCH, -1, MD_O1_FM, MD_F1_FREQ, MD_F2_FREQ, MD_FILTERS,
                                MD_F1_RES, MD_F2_RES, MD_AMP, MD_PAN };

/* OSC3 controls run once per chunk. An inaudible oscillator advances phase
 * without preparing table pointers or interpolating any wavetable samples. */
static int osc3_control(const dr_t *s, voice_t *v, float base, int n, float *level_step)
{
    if (!s->wavetable) return 0;
    const float sr = s->sr;
    const float hz = n2f(base + (float)(ch(s, P_O3_SEMI) - 24)
                         + (u(s, P_O3_FINE) - 0.5f) * 2.0f);
    const float goal = clampf(hz, 1.0f, sr * 0.45f) / sr;
    const float before = v->osc3_increment > 0.0f ? v->osc3_increment : goal;
    const float smoothing = -expm1f(-(float)n / (0.008f * sr));
    const float increment = before + (goal - before) * smoothing;
    v->osc3_increment = increment;
    const float level = u(s, P_MX_O3);
    if (level == 0.0f && v->osc3_level == 0.0f) {
        v->osc3.phase = wrap1(v->osc3.phase + (float)n * before
                           + (increment - before) * (float)(n - 1) * 0.5f);
        v->osc3.periods[0] = NULL;
        v->osc3_fade = 0.0f;
        v->osc3_position = u(s, P_O3_POSITION) * 60.0f;
        return 0;
    }

    const float slew = 1.0f / (0.005f * sr);
    *level_step = clampf((level - v->osc3_level) / (float)n, -slew, slew);
    const int table = ch(s, P_O3_TABLE), mode = ch(s, P_O3_MODE);
    if (!v->osc3.periods[0]) {
        v->osc3_table = table;
        v->osc3_mode = mode;
    } else if (v->osc3_fade <= 0.0f && (table != v->osc3_table || mode != v->osc3_mode)) {
        v->osc3_from = v->osc3;
        v->osc3_fade = 1.0f;
        v->osc3_table = table;
        v->osc3_mode = mode;
    }
    const float position = u(s, P_O3_POSITION) * 60.0f;
    v->osc3_position += (position - v->osc3_position) * smoothing;
    const wt_wave_t wave = v->osc3_mode ? (wt_wave_t)(WT_TRIANGLE + v->osc3_mode - 1) : WT_SCAN;
    if (!wt_prepare(&v->osc3, s->wavetable, v->osc3_table, wave, v->osc3_position, increment * sr, sr))
        return 0;
    v->osc3.previous_increment = before;
    return 1;
}

static void voice_render(dr_t *s, voice_t *v, float *l, float *r, int n)
{
    const float sr = s->sr, dt1 = 1.0f / sr, cdt = (float)n / sr;
    const float vel = v->vel;
    v->since += cdt;
    /* ------------------------------------------------ portamento */
    if (v->pitch != v->target) {
        float t = u(s, P_PORTA_TIME);
        float tau = (0.001f + 4.0f * t * t) * 0.35f;
        v->pitch = v->target + (v->pitch - v->target) * expf(-cdt / tau);
        if (fabsf(v->pitch - v->target) < 0.002f) v->pitch = v->target;
    }
    v->dph = wrap1(v->dph + cdt * (0.07f + 0.05f * v->cutoff_off));
    const float drift = sinf(TWO_PI * v->dph) * 0.6f;      /* (cents: a warm voice wanders) */
    /* ------------------------------------------------ the envelopes (1, 2 by the chunk; 3 by the sample) */
    envp_t ep[3];
    for (int e = 0; e < 3; e++) envp(s, e, &ep[e]);
    const swtd_vcm_card_t *vk = &s->vcm[v - s->vo];
    for (int e = 0; e < 3; e++) {
        ep[e].a *= vk->env; ep[e].d1 *= vk->env; ep[e].d2 *= vk->env; ep[e].r1 *= vk->env; ep[e].r2 *= vk->env;
    }
    for (int e = 0; e < 2; e++) {
        float lv = env_tick(&v->env[e], &ep[e], cdt);
        float dyn = u(s, P_E1_DYN + DR_ENVP * e);
        v->envout[e] = lv * (1.0f - dyn + dyn * vel);
    }
    const float e1 = v->envout[0], e2 = v->envout[1];
    const float dyn3 = u(s, P_E3_DYN), vgain3 = 1.0f - dyn3 + dyn3 * vel;
    /* ------------------------------------------------ the LFOs and the S&H, as this voice hears them */
    float lfo[3];
    for (int k = 0; k < 3; k++) {
        int mode = ch(s, LB[k] + 3);
        float rmod = k == 0 ? v->mlast[MD_L1_RATE] * 0.5f : k == 1 ? v->mlast[MD_L2_RATE] * 0.5f : 0.0f;
        if (mode == LM_FREE && rmod == 0.0f) lfo[k] = s->gval[k];
        else {
            float prev = v->lph[k];
            v->lph[k] = wrap1(v->lph[k] + lfo_rate(s, k, rmod) * cdt);
            if (v->lph[k] < prev) { v->lsa[k] = v->lsb[k]; v->lsb[k] = frand(&v->rnd) * 2.0f - 1.0f; }
            lfo[k] = lfo_shape(ch(s, LB[k]), v->lph[k], v->lsa[k], v->lsb[k]);
        }
        v->lval[k] = lfo[k];
    }
    {
        float d1 = u(s, P_L1_DELAY);
        if (d1 > 0) lfo[0] *= clampf(v->since / (5.0f * d1 * d1 + 1e-4f), 0.0f, 1.0f);
    }
    const float sh = s->gshval;
    /* ------------------------------------------------ the modulation matrix (and the LFOs' own targets) */
    const int mpe = ch(s, P_MPE);
    float press = mpe ? fmaxf(v->mpress, s->press) : s->press;
    float slide = mpe ? v->mslide : s->bright;
    float src[NMS] = { 0, s->wheel, vel, press, slide, ((float)v->note - 60.0f) / 60.0f, u(s, P_RIBBON), lfo[0], lfo[1], lfo[2], sh,
                       e1, e2, v->envout[2], v->rnd_note };
    float md[NMD];
    memset(md, 0, sizeof md);
    for (int k = 0; k < DR_NSLOT; k++) {
        int sc = ch(s, P_M1_SRC + 3 * k), ds = ch(s, P_M1_DST + 3 * k);
        if (sc == MS_OFF || ds == MD_OFF) continue;
        md[ds] += src[sc] * sgnsq(bp(s, P_M1_AMT + 3 * k));
    }
    memcpy(v->mlast, md, sizeof md);
    for (int k = 0; k < 4; k++) {
        int dst = ch(s, k < 3 ? LB[k] + 5 : P_SH_DST);
        float amt = sgnsq(bp(s, k < 3 ? LB[k] + 4 : P_SH_AMT));
        if (k == 0) amt = clampf(amt + md[MD_L1_AMT], -1.0f, 1.0f);
        float val = (k < 3 ? lfo[k] : sh) * amt;
        if (dst == LT_OFF) continue;
        if (dst == LT_PW) { md[MD_O1_PW] += val; md[MD_O2_PW] += val; }
        else if (dst == LT_PITCH || dst == LT_O1_PITCH || dst == LT_O2_PITCH) md[LT2MD[dst]] += val * 0.25f;   /* (+-6 semitones) */
        else md[LT2MD[dst]] += val;
    }
    /* ------------------------------------------------ pitch */
    float bend = s->bend * (float)ch(s, P_BEND) + (mpe ? v->mbend : 0.0f);
    float base = v->pitch + bend + bp(s, P_TUNE) * 0.5f + v->det * 0.01f + vk->cents * 0.01f + md[MD_PITCH] * 24.0f;
    const float env1 = sgnsq(bp(s, P_O2_ENV1)) * 48.0f * e1;
    const int ed = ch(s, P_ENV1_DEST);
    float p1 = base + (float)(ch(s, P_O1_SEMI) - 24) + bp(s, P_O1_CENTS) * 0.5f + bp(s, P_O1_FINE) * 0.1f + md[MD_O1_PITCH] * 24.0f
             + (v->drift1 + drift) * 0.01f + (ed != ED_OSC2 ? env1 : 0.0f);
    float p2 = base + (float)(ch(s, P_O2_SEMI) - 24) + bp(s, P_O2_CENTS) * 0.5f + bp(s, P_O2_FINE) * 0.1f + md[MD_O2_PITCH] * 24.0f
             + (v->drift2 - drift) * 0.01f + (ed != ED_OSC1 ? env1 : 0.0f);
    const float inc1 = clampf(n2f(p1), 1.0f, sr * 0.45f) / sr, inc2 = clampf(n2f(p2), 1.0f, sr * 0.45f) / sr;
    const float incs1 = inc1 * 0.5f, incs2 = inc2 * 0.5f;
    /* the waves switched in (each at full level, the sum kept in reach) */
    const int w1[4] = { ch(s, P_O1_SQR), ch(s, P_O1_SAW), ch(s, P_O1_TRI), ch(s, P_O1_SINE) };
    const int w2[4] = { ch(s, P_O2_SQR), ch(s, P_O2_SAW), ch(s, P_O2_TRI), ch(s, P_O2_SINE) };
    const int n1 = w1[0] + w1[1] + w1[2] + w1[3], n2 = w2[0] + w2[1] + w2[2] + w2[3];
    const float g1 = n1 > 1 ? 1.0f / sqrtf((float)n1) : 1.0f, g2 = n2 > 1 ? 1.0f / sqrtf((float)n2) : 1.0f;
    const float pw1 = clampf(u(s, P_O1_PW) * 0.96f + 0.02f + u(s, P_O1_PWM) * 0.46f * lfo[1] + md[MD_O1_PW] * 0.45f, 0.02f, 0.98f);
    const float pw2 = clampf(u(s, P_O2_PW) * 0.96f + 0.02f + u(s, P_O2_PWM) * 0.46f * lfo[1] + md[MD_O2_PW] * 0.45f, 0.02f, 0.98f);
    const float fm = clampf(u(s, P_O1_FM) + md[MD_O1_FM], 0.0f, 1.0f), fm_amt = fm * fm * 4.0f;
    const int sync = ch(s, P_SYNC);
    /* the sources */
    const float mo1 = clampf(u(s, P_MX_O1) + md[MD_MX_O1], 0, 1), mo2 = clampf(u(s, P_MX_O2) + md[MD_MX_O2], 0, 1);
    const float ms1 = clampf(u(s, P_MX_SUB1) + md[MD_MX_SUBS], 0, 1), ms2 = clampf(u(s, P_MX_SUB2) + md[MD_MX_SUBS], 0, 1);
    const float mrg = clampf(u(s, P_MX_RING) + md[MD_MX_RING], 0, 1), mns = clampf(u(s, P_MX_NOISE) + md[MD_MX_NOISE], 0, 1);
    const int ncol = ch(s, P_NOISE_COLOR);
    const float fbk = clampf(u(s, P_FEEDBACK) + md[MD_FEEDBACK], 0.0f, 1.0f), fbg = fbk * fbk * 2.2f;
    /* ------------------------------------------------ the filters */
    const float key = v->pitch - 60.0f;
    const float common = (s->bright - 0.5f) * 72.0f + (mpe ? (v->mslide - 0.5f) * 72.0f : 0.0f) + md[MD_FILTERS] * 96.0f + v->cutoff_off;
    float c1 = 16.0f + 120.0f * u(s, P_F1_FREQ) + sgnsq(bp(s, P_F1_ENV)) * 100.0f * e2 + u(s, P_F1_KEY) * 2.0f * key * 0.5f + common + md[MD_F1_FREQ] * 96.0f + vk->cutoff * 12.0f;
    float c2 = 16.0f + 120.0f * u(s, P_F2_FREQ) + sgnsq(bp(s, P_F2_ENV)) * 100.0f * e2 + u(s, P_F2_KEY) * 2.0f * key * 0.5f + common + md[MD_F2_FREQ] * 96.0f + vk->cutoff2 * 12.0f;
    svf_c F1; ladder_c F2;
    svf_coef(&F1, n2f(c1), clampf(u(s, P_F1_RES) + md[MD_F1_RES] + vk->reso, 0.0f, 1.0f), sr);
    ladder_coef(&F2, n2f(c2), clampf(u(s, P_F2_RES) + md[MD_F2_RES] + vk->reso, 0.0f, 1.0f), sr);
    const int f2in = ch(s, P_F2_INPUT), bypass = ch(s, P_F_BYPASS);
    /* the output mix */
    const float a_lp = u(s, P_PF_F1LP), a_hp = u(s, P_PF_F1HP);
    const float a_bp = clampf(u(s, P_PF_F1BP) + md[MD_PF_F1], 0, 1) * (ch(s, P_BP_INVERT) ? -1.0f : 1.0f);
    const float a_f2 = clampf(u(s, P_PF_F2LP) + md[MD_PF_F2], 0, 1), a_pre = u(s, P_PF_PRE);
    const int psrc = ch(s, P_PF_SRC);
    /* ------------------------------------------------ the amp */
    float lev = u(s, P_LEVEL);
    float gain = lev * lev * vgain3 * clampf(1.0f + md[MD_AMP], 0.0f, 2.0f) * v->ugain * vk->level;
    float pan = clampf(bp(s, P_PAN) + v->pan_off + md[MD_PAN], -1.0f, 1.0f);
    float pl1 = cosf((pan + 1.0f) * PI_F * 0.25f), pr1 = sinf((pan + 1.0f) * PI_F * 0.25f);
    float g0 = v->gain, pl0 = v->pl, pr0 = v->pr;
    const float dg = (gain - g0) / (float)n, dpl = (pl1 - pl0) / (float)n, dpr = (pr1 - pr0) / (float)n;

    float osc3_step = 0.0f;
    const float old_position = v->osc3_position;
    const int old_mode = v->osc3_mode;
    wt_osc_t old_scan = v->osc3;
    const int osc3_audible = osc3_control(s, v, base, n, &osc3_step);
    const int smooth_scan = osc3_audible && old_scan.periods[0] && old_mode == 0
                         && v->osc3_mode == 0 && v->osc3_fade == 0.0f
                         && old_position != v->osc3_position;
    const float osc3_fade_step = dt1 / 0.005f;
    const float chunk_fraction = 1.0f / (float)n;
    for (int i = 0; i < n; i++) {
        /* OSC 2 first (OSC 1 hears it: sync, FM, the ring) */
        float o2 = 0;
        const float t2 = v->ph2;
        if (w2[0]) o2 += sqr_bl(t2, inc2, pw2);
        if (w2[1]) o2 += saw_bl(t2, inc2);
        if (w2[2]) o2 += tri_of(t2);
        if (w2[3]) o2 += sine_of(t2);
        o2 *= g2;
        float p2n = v->ph2 + inc2;
        int wrap2 = p2n >= 1.0f;
        v->ph2 = p2n - (float)wrap2;
        /* OSC 1 (linear FM from OSC 2) */
        float i1 = inc1 * (1.0f + fm_amt * o2);
        float ai = fabsf(i1) + 1e-6f;
        const float t1 = v->ph1;
        float o1 = 0;
        if (w1[0]) o1 += sqr_bl(t1, ai, pw1);
        if (w1[1]) o1 += saw_bl(t1, ai);
        if (w1[2]) o1 += tri_of(t1);
        if (w1[3]) o1 += sine_of(t1);
        o1 *= g1;
        v->ph1 = wrap1(v->ph1 + i1 * v->dir1);
        if (wrap2) {
            if (sync == SY_HARD) { float k = v->ph2 * (inc1 / (inc2 + 1e-9f)); v->ph1 = k - floorf(k); v->dir1 = 1.0f; }
            else if (sync == SY_SOFT) v->dir1 = -v->dir1;
        } else if (sync != SY_SOFT) v->dir1 = 1.0f;
        /* the subs: squares an octave down */
        float sub1 = ms1 > 0 ? sqr_bl(v->phs1, incs1, 0.5f) : 0.0f, sub2 = ms2 > 0 ? sqr_bl(v->phs2, incs2, 0.5f) : 0.0f;
        v->phs1 = wrap1(v->phs1 + incs1); v->phs2 = wrap1(v->phs2 + incs2);
        /* the noise */
        float nz = 0;
        if (mns > 0 || psrc == PS_MIX) {
            float w = frand(&v->rnd) * 2.0f - 1.0f;
            if (ncol == NC_WHITE) nz = w * 0.6f;
            else if (ncol == NC_PINK) {
                float *b = v->pk;
                b[0] = 0.99886f * b[0] + w * 0.0555179f; b[1] = 0.99332f * b[1] + w * 0.0750759f; b[2] = 0.96900f * b[2] + w * 0.1538520f;
                b[3] = 0.86650f * b[3] + w * 0.3104856f; b[4] = 0.55000f * b[4] + w * 0.5329522f; b[5] = -0.7616f * b[5] - w * 0.0168980f;
                nz = (b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f) * 0.13f;
                b[6] = w * 0.115926f;
            } else { v->red = v->red * 0.985f + w * 0.12f; nz = v->red * 1.4f; }
        }
        const float ring = o1 * o2 * 0.8f;
        float x = o1 * mo1 + sub1 * ms1 * 0.8f + ring * mrg + nz * mns + o2 * mo2 + sub2 * ms2 * 0.8f;
        if (osc3_audible) {
            v->osc3_level = clampf(v->osc3_level + osc3_step, 0.0f, 1.0f);
            const float ramp = (float)i * chunk_fraction;
            const float phase = v->osc3.phase;
            if (v->osc3_level == 0.0f) {
                const float advance = v->osc3.previous_increment
                                    + (v->osc3.increment - v->osc3.previous_increment) * ramp;
                v->osc3.phase = wrap1(phase + advance);
                v->osc3_fade = 0.0f;
            } else {
                const float next = wt_render(&v->osc3, ramp);
                float wave = next;
                if (v->osc3_fade > 0.0f) {
                    v->osc3_from.phase = phase;
                    wave += (wt_render(&v->osc3_from, 1.0f) - next) * v->osc3_fade;
                    v->osc3_fade = fmaxf(0.0f, v->osc3_fade - osc3_fade_step);
                } else if (smooth_scan) {
                    old_scan.phase = phase;
                    wave += (wt_render(&old_scan, 1.0f) - next)
                          * (1.0f - (float)(i + 1) * chunk_fraction);
                }
                x += wave * v->osc3_level;
            }
        }
        x *= 0.36f;
        if (fbg > 0) x += fast_tanh(v->fb * fbg);
        float out;
        if (bypass) out = x * 1.4f;
        else {
            /* FILTER 1: all three out; FILTER 2 fed by the mix, the notch (LP + HP after their knobs) or the band pass */
            float lp, bpf, hp;
            svf_run(v, &F1, fast_tanh(x * 1.2f) * 0.95f, &lp, &bpf, &hp);
            const float notch = lp * a_lp + hp * a_hp;
            float f2x = f2in == F2I_MIX ? x : f2in == F2I_NOTCH ? notch : f2in == F2I_BP ? bpf : 0.0f;
            float f2 = f2in == F2I_OFF ? 0.0f : ladder_run(&v->f2, &F2, f2x);
            out = (f2in == F2I_NOTCH ? 0.0f : notch) + bpf * a_bp + f2 * a_f2;
        }
        if (a_pre > 0) {
            float pre = psrc == PS_O1SINE ? sinf(TWO_PI * t1) : psrc == PS_O2SINE ? sinf(TWO_PI * t2) : psrc == PS_RING ? ring : x * 2.0f;
            out += pre * a_pre * 0.5f;
        }
        v->fb = out;
        float ae = env_tick(&v->env[2], &ep[2], dt1);
        g0 += dg; pl0 += dpl; pr0 += dpr;
        float a = ae * g0;
        l[i] += out * a * pl0;
        r[i] += out * a * pr0;
    }
    if (osc3_audible && fabsf(v->osc3_level - u(s, P_MX_O3)) < 1e-6f)
        v->osc3_level = u(s, P_MX_O3);
    v->envout[2] = v->env[2].lvl * vgain3;
    v->gain = gain; v->pl = pl1; v->pr = pr1;
    if (v->env[2].stage == 0) v->on = 0;
}

/* ---------------------------------------------------------------------------------- voices --- */
static int find_voice(dr_t *s, const int *avoid, int navoid)
{
    int best = -1; unsigned oldest = 0xffffffffu;
    for (int i = 0; i < s->nvoice; i++) {
        int skip = 0; for (int k = 0; k < navoid; k++) if (avoid[k] == i) skip = 1;
        if (!skip && !s->vo[i].on) return i;
    }
    float q = 2.0f;
    for (int i = 0; i < s->nvoice; i++) {
        int skip = 0; for (int k = 0; k < navoid; k++) if (avoid[k] == i) skip = 1;
        if (!skip && !s->vo[i].gate && s->vo[i].env[2].lvl < q) { q = s->vo[i].env[2].lvl; best = i; }
    }
    if (best >= 0) return best;
    for (int i = 0; i < s->nvoice; i++) {
        int skip = 0; for (int k = 0; k < navoid; k++) if (avoid[k] == i) skip = 1;
        if (!skip && s->vo[i].age < oldest) { oldest = s->vo[i].age; best = i; }
    }
    return best < 0 ? 0 : best;
}

/* how many voices a key takes, and the k-th one's place among them (-1..1) */
static int stack_n(const dr_t *s)
{
    if (ch(s, P_KBD_MODE) != KM_UNISON) return 1;
    int n = UNIV[ch(s, P_UNI_VOICES)];
    return n > s->nvoice ? s->nvoice : n;
}
static float stack_pos(int k, int n) { return n <= 1 ? 0.0f : (float)k / (float)(n - 1) * 2.0f - 1.0f; }

static void voice_start(dr_t *s, voice_t *v, int vi, int chn, int note, float vel, int k, int nk, float from, int retrig)
{
    int was = v->on;
    v->on = 1; v->gate = 1; v->note = note; v->ch = chn; v->vel = vel; v->held_by_pedal = 0;
    v->age = ++s->clock;
    v->target = (float)note;
    v->pitch = from;
    float sp = stack_pos(k, nk);
    float ud = u(s, P_UNI_DETUNE);
    v->det = sp * ud * ud * 60.0f;
    /* SPREAD: the voices across the field (each card its side), the unison's wider still */
    float side = nk > 1 ? sp : ((vi & 1) ? 1.0f : -1.0f) * (0.4f + 0.6f * (float)((vi * 7) % 5) / 4.0f);
    v->pan_off = side * u(s, P_SPREAD);
    v->ugain = nk > 1 ? 1.3f / sqrtf((float)nk) : 1.0f;
    if (chn >= 1 && chn <= 16) { v->mbend = s->chbend[chn]; v->mpress = s->chpress[chn]; v->mslide = s->chslide[chn]; }
    else { v->mbend = 0; v->mpress = 0; v->mslide = 0.5f; }
    s->newest = vi;
    if (retrig || !was) {
        envp_t ep;
        for (int e = 0; e < 3; e++) { envp(s, e, &ep); env_gate(&v->env[e], &ep); }
        v->since = 0;
        v->rnd_note = frand(&v->rnd) * 2.0f - 1.0f;
        for (int q = 0; q < 3; q++) {
            int mode = ch(s, LB[q] + 3);
            if (mode == LM_KEY) v->lph[q] = 0.0f;
            else if (mode == LM_RANDOM || mode == LM_FREE) v->lph[q] = mode == LM_FREE ? s->gph[q] : frand(&v->rnd);
            v->lsa[q] = frand(&v->rnd) * 2.0f - 1.0f; v->lsb[q] = frand(&v->rnd) * 2.0f - 1.0f;
        }
        if (!was) {
            wt_reset(&v->osc3, 0.0f);
            v->osc3_level = v->osc3_fade = v->osc3_increment = 0.0f;
            v->osc3_position = u(s, P_O3_POSITION) * 60.0f;
            v->gain = 0;
            v->pl = v->pr = 0.7071f;
            v->s1 = v->s2 = 0; memset(&v->f2, 0, sizeof v->f2); v->fb = 0;
            for (int e = 0; e < 3; e++) v->env[e].lvl = 0;
            /* free-running oscillators: every voice its own phases */
            v->ph1 = frand(&v->rnd); v->ph2 = frand(&v->rnd); v->phs1 = frand(&v->rnd); v->phs2 = frand(&v->rnd);
            v->dir1 = 1.0f;
        }
    }
}

static void voice_release(dr_t *s, voice_t *v)
{
    if (s->sustain) { v->held_by_pedal = 1; return; }
    v->gate = 0;
    for (int e = 0; e < 3; e++) env_release(&v->env[e]);
}

static int glide_on(const dr_t *s) { return ch(s, P_PORTA_ON) && u(s, P_PORTA_TIME) > 0.004f; }

static void play_on(dr_t *s, int chn, int note, float vel)
{
    int nk = stack_n(s);
    int held = 0;
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate) held = 1;
    int glide = glide_on(s) && (ch(s, P_PORTA_MODE) == PM_ALWAYS || held);
    if (ch(s, P_KBD_MODE) == KM_MONO) {
        int legato = s->vo[0].on && s->vo[0].gate;
        voice_t *v = &s->vo[0];
        float from = glide ? (v->on ? v->pitch : s->last_pitch) : (float)note;
        voice_start(s, v, 0, chn, note, vel, 0, 1, from, !legato);
        for (int k = 1; k < s->nvoice; k++) if (s->vo[k].on && s->vo[k].gate) voice_release(s, &s->vo[k]);
    } else {
        int used[16], nu = 0;
        for (int k = 0; k < nk; k++) {
            int idx = find_voice(s, used, nu);
            used[nu++] = idx;
            voice_t *v = &s->vo[idx];
            v->on = 0;
            voice_start(s, v, idx, chn, note, vel, k, nk, glide ? s->last_pitch : (float)note, 1);
        }
    }
    s->last_pitch = (float)note;
}

static void play_off(dr_t *s, int chn, int note)
{
    if (ch(s, P_KBD_MODE) == KM_MONO) {
        if (s->nstack > 0) {
            int top = s->stack[s->nstack - 1];
            if (top != note || s->stack_ch[s->nstack - 1] != chn) {
                voice_t *v = &s->vo[0];
                if (v->on && v->gate) { v->target = (float)top; v->note = top; v->ch = s->stack_ch[s->nstack - 1]; if (!glide_on(s)) v->pitch = (float)top; }
                else voice_start(s, v, 0, s->stack_ch[s->nstack - 1], top, s->stack_vel[s->nstack - 1], 0, 1, v->pitch, 1);
                s->last_pitch = (float)top;
                return;
            }
        }
        for (int k = 0; k < s->nvoice; k++) if (s->vo[k].on && s->vo[k].gate && s->vo[k].note == note) voice_release(s, &s->vo[k]);
        return;
    }
    for (int i = 0; i < s->nvoice; i++)
        if (s->vo[i].on && s->vo[i].gate && s->vo[i].note == note && (s->vo[i].ch == chn || chn == 0)) voice_release(s, &s->vo[i]);
}

static void stack_remove(dr_t *s, int chn, int note)
{
    for (int i = 0; i < s->nstack; i++)
        if (s->stack[i] == note && s->stack_ch[i] == chn) {
            memmove(&s->stack[i], &s->stack[i + 1], sizeof(int) * (size_t)(s->nstack - i - 1));
            memmove(&s->stack_ch[i], &s->stack_ch[i + 1], sizeof(int) * (size_t)(s->nstack - i - 1));
            memmove(&s->stack_vel[i], &s->stack_vel[i + 1], sizeof(float) * (size_t)(s->nstack - i - 1));
            s->nstack--;
            return;
        }
}
static void stack_add(dr_t *s, int chn, int note, float vel)
{
    stack_remove(s, chn, note);
    if (s->nstack < 128) { s->stack[s->nstack] = note; s->stack_ch[s->nstack] = chn; s->stack_vel[s->nstack] = vel; s->nstack++; }
}

/* -------------------------------------------------------------------------------- arpeggiator --- */
static int arp_sorted(const dr_t *s, int *out)
{
    int n = s->arp_n;
    for (int i = 0; i < n; i++) out[i] = s->arp_notes[i];
    for (int i = 1; i < n; i++) { int x = out[i], j = i - 1; while (j >= 0 && out[j] > x) { out[j + 1] = out[j]; j--; } out[j + 1] = x; }
    return n;
}
static void arp_note_off(dr_t *s)
{
    if (s->arp_sounding) { for (int i = 0; i < s->arp_ncur; i++) play_off(s, 1, s->arp_cur[i]); s->arp_ncur = 0; s->arp_sounding = 0; }
}
static void arp_fire(dr_t *s, double now)
{
    const pattern_t *pt = &PATTERNS[ch(s, P_ARP_PATTERN)];
    int step = s->arp_step & 15;
    s->arp_shown = step;
    arp_note_off(s);
    s->arp_step++;
    if (s->arp_n == 0) return;
    float gate = pt->gate[step];
    int list[128], n = arp_sorted(s, list);
    int oct = ch(s, P_ARP_RANGE) + 1, total = n * oct, mode = ch(s, P_ARP_MODE);
    switch (mode) {
    case AM_DOWN: s->arp_pos = s->arp_pos <= 0 ? total - 1 : s->arp_pos - 1; break;
    case AM_UPDOWN:
        if (total <= 1) s->arp_pos = 0;
        else {
            s->arp_pos += s->arp_dir ? -1 : 1;
            if (s->arp_pos >= total) { s->arp_pos = total - 2; s->arp_dir = 1; }
            if (s->arp_pos < 0) { s->arp_pos = 1; s->arp_dir = 0; }
        }
        break;
    case AM_RANDOM: s->arp_pos = (int)(frand(&s->rnd) * (float)total); break;
    case AM_CHORD: s->arp_pos = 0; break;
    default: s->arp_pos = s->arp_pos + 1 >= total ? 0 : s->arp_pos + 1; break;
    }
    if (s->arp_pos >= total || s->arp_pos < 0) s->arp_pos = 0;
    if (gate <= 0.0f) return;
    float pv = ch(s, P_ARP_PATTERN) == DR_NPATTERN - 1 ? 0.35f + 0.65f * frand(&s->rnd) : pt->vel[step];
    if (pv <= 0.0f) return;
    s->arp_ncur = 0;
    if (mode == AM_CHORD) {
        for (int i = 0; i < n && s->arp_ncur < 32; i++) {
            int note = list[i] + 12 * (int)(frand(&s->rnd) * (float)oct);
            if (note > 127) note = 127;
            s->arp_cur[s->arp_ncur++] = note;
            play_on(s, 1, note, clampf(s->arp_vel[0] * pv, 0.05f, 1.0f));
        }
    } else {
        int note = list[s->arp_pos % n] + 12 * (s->arp_pos / n);
        if (note > 127) note = 127;
        s->arp_cur[s->arp_ncur++] = note;
        play_on(s, 1, note, clampf(s->arp_vel[s->arp_pos % n] * pv, 0.05f, 1.0f));
    }
    s->arp_sounding = 1;
    float g = 0.05f + 0.95f * u(s, P_ARP_GATE);
    s->arp_off_at = now + DIV_BEATS[ch(s, P_ARP_DIV)] * g * (gate < 1.0f ? gate : 1.0f);
}
static void arp_run(dr_t *s, int n)
{
    if (!ch(s, P_ARP_ON)) return;
    double len = DIV_BEATS[ch(s, P_ARP_DIV)];
    double bpm = dr_tempo(s);
    double beats = (double)n / s->sr * bpm / 60.0;
    double t0 = s->arp_t, t1 = t0 + beats;
    if (ch(s, P_ARP_SYNC) && s->playing && s->bpm > 0) {
        if (!s->was_playing || fabs(s->ppq - s->last_ppq) > 0.5) { t0 = s->ppq; s->arp_step = (int)floor(s->ppq / len); }
        else t0 = s->arp_t;
        t1 = t0 + beats;
    }
    s->was_playing = s->playing;
    s->last_ppq = s->ppq;
    if (s->arp_n == 0) { arp_note_off(s); s->arp_t = t1; s->arp_shown = -1; return; }
    if (s->arp_sounding && t1 >= s->arp_off_at) arp_note_off(s);
    long k0 = (long)floor(t0 / len), k1 = (long)floor(t1 / len);
    for (long k = k0; k <= k1; k++) {
        double at = (double)k * len;
        if (at >= t0 && at < t1) arp_fire(s, at);
    }
    if (s->arp_sounding && t1 >= s->arp_off_at) arp_note_off(s);
    s->arp_t = t1;
}
static void arp_key(dr_t *s, int note, float vel, int on)
{
    if (on) {
        if (s->arp_keys_down == 0 && (ch(s, P_ARP_HOLD) || s->arp_latched)) s->arp_n = 0;
        s->arp_keys_down++;
        for (int i = 0; i < s->arp_n; i++) if (s->arp_notes[i] == note) return;
        if (s->arp_n == 0) {
            s->arp_pos = -1; s->arp_dir = 0;
            if (!(ch(s, P_ARP_SYNC) && s->playing && s->bpm > 0)) { s->arp_step = 0; s->arp_t = -1e-9; }
        }
        if (s->arp_n < 128) { s->arp_notes[s->arp_n] = note; s->arp_vel[s->arp_n] = vel; s->arp_n++; }
        s->arp_latched = ch(s, P_ARP_HOLD);
    } else {
        if (s->arp_keys_down > 0) s->arp_keys_down--;
        if (ch(s, P_ARP_HOLD)) return;
        for (int i = 0; i < s->arp_n; i++)
            if (s->arp_notes[i] == note) {
                memmove(&s->arp_notes[i], &s->arp_notes[i + 1], sizeof(int) * (size_t)(s->arp_n - i - 1));
                memmove(&s->arp_vel[i], &s->arp_vel[i + 1], sizeof(float) * (size_t)(s->arp_n - i - 1));
                s->arp_n--;
                break;
            }
    }
}

/* ------------------------------------------------------------------------------------ input --- */
static void dr_note_off_ch_k(dr_t *s, int chn, int note);
static void dr_note_on_ch_k(dr_t *s, int chn, int note, float vel)
{
    if (vel <= 0.0f) { dr_note_off_ch_k(s, chn, note); return; }
    note &= 127;
    vel = clampf(vel, 0.0f, 1.0f);
    if (ch(s, P_ARP_ON)) { arp_key(s, note, vel, 1); return; }
    stack_add(s, chn, note, vel);
    play_on(s, chn, note, vel);
}
static void dr_note_off_ch_k(dr_t *s, int chn, int note)
{
    note &= 127;
    if (ch(s, P_ARP_ON)) { arp_key(s, note, 0, 0); return; }
    stack_remove(s, chn, note);
    play_off(s, chn, note);
}
void dr_note_on(dr_t *s, int note, float vel) { dr_note_on_ch(s, 1, note, vel); }
void dr_note_off(dr_t *s, int note) { dr_note_off_ch(s, 1, note); }
void dr_pressure(dr_t *s, float v) { s->press = clampf(v, 0, 1); }
void dr_bend(dr_t *s, float v) { s->bend = clampf(v, -1, 1); }
void dr_modwheel(dr_t *s, float v) { s->wheel = clampf(v, 0, 1); }
void dr_brightness(dr_t *s, float v) { s->bright = clampf(v, 0, 1); }
void dr_ch_bend(dr_t *s, int c, float semis)
{
    if (c < 1 || c > 16) return;
    s->chbend[c] = clampf(semis, -96.0f, 96.0f);
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].ch == c) s->vo[i].mbend = s->chbend[c];
}
void dr_ch_pressure(dr_t *s, int c, float v)
{
    if (c < 1 || c > 16) return;
    s->chpress[c] = clampf(v, 0, 1);
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate && s->vo[i].ch == c) s->vo[i].mpress = s->chpress[c];
}
void dr_ch_slide(dr_t *s, int c, float v)
{
    if (c < 1 || c > 16) return;
    s->chslide[c] = clampf(v, 0, 1);
    for (int i = 0; i < s->nvoice; i++) if (s->vo[i].on && s->vo[i].gate && s->vo[i].ch == c) s->vo[i].mslide = s->chslide[c];
}
void dr_sustain(dr_t *s, int on)
{
    s->sustain = on;
    if (!on)
        for (int i = 0; i < s->nvoice; i++)
            if (s->vo[i].on && s->vo[i].held_by_pedal) { s->vo[i].held_by_pedal = 0; voice_release(s, &s->vo[i]); }
}
void dr_all_off(dr_t *s)
{
    memset(s->kcount, 0, sizeof s->kcount);
    for (int i = 0; i < DR_MAXVOICE; i++) {
        s->vo[i].on = 0; s->vo[i].gate = 0;
        for (int e = 0; e < 3; e++) { s->vo[i].env[e].stage = 0; s->vo[i].env[e].lvl = 0; }
    }
    s->nstack = 0; s->arp_n = 0; s->arp_sounding = 0; s->arp_keys_down = 0; s->arp_latched = 0; s->arp_ncur = 0;
    s->sustain = 0;
    for (int c = 0; c < 17; c++) { s->chbend[c] = 0; s->chpress[c] = 0; s->chslide[c] = 0.5f; }
    dr_fx_clear(&s->fx);
}

/* ---------------------------------------------------------------------------------- render --- */
void dr_render(dr_t *s, float *l, float *r, int n)
{
    s->keyclock += (unsigned)n;
    int pos = 0;
    while (pos < n) {
        int m = n - pos < CHUNK ? n - pos : CHUNK;
        float *L = l + pos, *R = r + pos;
        for (int i = 0; i < m; i++) L[i] = R[i] = 0.0f;
        arp_run(s, m);
        lfo_run(s, m);
        for (int vi = 0; vi < s->nvoice; vi++) if (s->vo[vi].on) voice_render(s, &s->vo[vi], L, R, m);
        dr_fx_run(&s->fx, s->v, dr_tempo(s), L, R, m);
        float vol = u(s, P_VOLUME);
        vol = vol * vol * 1.25f;
        float pk = 0;
        for (int i = 0; i < m; i++) {
            float a = L[i] * vol, b = R[i] * vol;
            if (fabsf(a) > 0.95f || fabsf(b) > 0.95f) s->overload_t = 0.6f;
            L[i] = fabsf(a) < 0.9f ? a : (a > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * fast_tanh((fabsf(a) - 0.9f) * 10.0f));
            R[i] = fabsf(b) < 0.9f ? b : (b > 0 ? 1.0f : -1.0f) * (0.9f + 0.1f * fast_tanh((fabsf(b) - 0.9f) * 10.0f));
            float q = fabsf(L[i]) > fabsf(R[i]) ? fabsf(L[i]) : fabsf(R[i]);
            if (q > pk) pk = q;
        }
        float dt = (float)m / s->sr;
        s->out_level = pk > s->out_level ? pk : s->out_level * expf(-dt * 3.0f);
        if (s->overload_t > 0) s->overload_t -= dt;
        pos += m;
    }
}

int dr_active(const dr_t *s) { int k = 0; for (int i = 0; i < s->nvoice; i++) k += s->vo[i].on; return k; }
float dr_level(const dr_t *s) { return s->out_level; }
int dr_overload(const dr_t *s) { return s->overload_t > 0.0f; }
int dr_arp_step(const dr_t *s) { return ch(s, P_ARP_ON) && s->arp_n > 0 ? s->arp_shown : -1; }
float dr_lfo_now(const dr_t *s, int l) { return l >= 0 && l < 3 ? s->gval[l] : l == 3 ? s->gshval : 0.0f; }
float dr_env_now(const dr_t *s, int e)
{
    const voice_t *v = &s->vo[s->newest];
    if (e < 0 || e > 2 || !v->on) return 0.0f;
    return v->env[e].lvl;
}

/* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off): the key
   counts twice, and the old note-off does not cut the new note (in the arpeggio or a voice) */
void dr_note_on_ch(dr_t *s, int chn, int note, float vel)
{
    if (vel <= 0.0f) { dr_note_off_ch(s, chn, note); return; }
    int k_ = ((chn) & 15) * 128 + ((note) & 127);
    if (s->kcount[k_] > 0) s->kagain[k_] = s->keyclock;
    if (s->kcount[k_] < 255) s->kcount[k_]++;
    dr_note_on_ch_k(s, chn, note, vel);
}
void dr_note_off_ch(dr_t *s, int chn, int note)
{
    int k_ = ((chn) & 15) * 128 + ((note) & 127);
    if (s->kcount[k_] > 1 && s->keyclock - s->kagain[k_] < 1024u) { s->kcount[k_]--; return; }
    s->kcount[k_] = 0;
    dr_note_off_ch_k(s, chn, note);
}

void dr_vcm(dr_t *s, float amount)
{
    if (amount < 0) amount = 0; else if (amount > 1) amount = 1;
    if (amount == s->vcm_amt) return;
    s->vcm_amt = amount;
    swtd_vcm_make(s->vcm, DR_MAXVOICE, 1, swtd_vcm_seed("oase"), amount);
}
