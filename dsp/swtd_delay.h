/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SWTD AUDIO) */
/* The shared stereo delay: the same delay in every synth that has a simple one. Its own time for each side,
 * STEREO / PING-PONG / PONG-PING, and a MONO switch. The panel's TIME stays the left side's time; the right side
 * runs at a ratio of it (R = L, 3/4, 2/3, 1/2 ...), so it stays musical when the delay follows the tempo.
 *
 * Plain C, header only: for C engines and C++ alike. Use:
 *
 *     swtd_delay_t dl;  swtd_delay_init(&dl, sr, 2.8f);      (max. seconds of the longest time; 0: no memory)
 *     swtd_delay_cfg_t c = { time_s, SWTD_DL_RATIO[ratio_idx], fb, mode, mono, 6500.0f };
 *     per sample: swtd_delay_tick(&dl, &c, xl, xr, &wl, &wr);          (wl, wr: the wet signal only)
 *                 l = xl * (1 - mix) + wl * mix * gain;  r = ...        (the plugin keeps its own mix and level)
 *     swtd_delay_clear(&dl) on reset, swtd_delay_free(&dl) at the end.
 *
 * In PING-PONG the input goes in on the left and each repeat crosses over (PONG-PING: right first). The side that
 * comes second is a feedback quieter by nature; the output evens that out, so the echoes sit as loud on each side.
 * MONO puts the wet signal in the middle (the rhythm of both times stays). Time changes glide, no clicks. */
#ifndef SWTD_DELAY_H
#define SWTD_DELAY_H
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { SWTD_DL_STEREO = 0, SWTD_DL_PINGPONG = 1, SWTD_DL_PONGPING = 2 };
#define SWTD_DL_NMODE 3
static const char *const SWTD_DL_MODE_NAMES[SWTD_DL_NMODE] = { "Stereo", "Ping-Pong", "Pong-Ping" };

/* the right side's time as a ratio of the left's (the panel's TIME) */
#define SWTD_DL_NRATIO 9
static const float SWTD_DL_RATIO[SWTD_DL_NRATIO] = { 1.0f, 0.75f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f,
                                                     4.0f / 3.0f, 1.5f, 2.0f };
static const char *const SWTD_DL_RATIO_NAMES[SWTD_DL_NRATIO] = { "R = L", "R 3/4", "R 2/3", "R 1/2", "R 1/3",
                                                                 "R 1/4", "R 4/3", "R 3/2", "R 2x" };

typedef struct {
    float time;   /* seconds, the left side (the panel's TIME, synced or free) */
    float ratio;  /* the right side: time * ratio (SWTD_DL_RATIO[...]) */
    float fb;     /* feedback 0 .. 0.98 */
    int mode;     /* SWTD_DL_STEREO / _PINGPONG / _PONGPING */
    int mono;     /* 1: the wet signal in the middle */
    float tone;   /* a lowpass in the loop, Hz (0: none) */
} swtd_delay_cfg_t;

typedef struct {
    float *buf[2];
    int n, w;
    float sr, t[2], lp[2], lpa, lpa_hz;
} swtd_delay_t;

/* a soft limit in the loop (a tanh shape): clean at normal levels, never runs away at high feedback */
static inline float swtd_dl_sat(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

static inline void swtd_delay_clear(swtd_delay_t *d)
{
    if (d->buf[0]) memset(d->buf[0], 0, sizeof(float) * (size_t)d->n);
    if (d->buf[1]) memset(d->buf[1], 0, sizeof(float) * (size_t)d->n);
    d->w = 0; d->t[0] = d->t[1] = -1.0f; d->lp[0] = d->lp[1] = 0.0f; d->lpa_hz = -1.0f;
}

static inline int swtd_delay_init(swtd_delay_t *d, float sr, float max_sec)
{
    memset(d, 0, sizeof *d);
    d->sr = sr;
    d->n = (int)(sr * (max_sec < 0.05f ? 0.05f : max_sec)) + 8;
    d->buf[0] = (float *)calloc((size_t)d->n, sizeof(float));
    d->buf[1] = (float *)calloc((size_t)d->n, sizeof(float));
    if (!d->buf[0] || !d->buf[1]) { free(d->buf[0]); free(d->buf[1]); d->buf[0] = d->buf[1] = 0; return 0; }
    swtd_delay_clear(d);
    return 1;
}

static inline void swtd_delay_free(swtd_delay_t *d)
{
    free(d->buf[0]); free(d->buf[1]);
    d->buf[0] = d->buf[1] = 0;
}

static inline float swtd_dl_read(const swtd_delay_t *d, int s, float dt)
{
    float rp = (float)d->w - dt;
    while (rp < 0) rp += (float)d->n;
    int a = (int)rp; float fr = rp - (float)a; int a1 = a + 1 >= d->n ? 0 : a + 1;
    return d->buf[s][a] + (d->buf[s][a1] - d->buf[s][a]) * fr;
}

/* one sample: x in, the wet signal out (*wl, *wr) */
static inline void swtd_delay_tick(swtd_delay_t *d, const swtd_delay_cfg_t *c, float xl, float xr, float *wl, float *wr)
{
    if (!d->buf[0]) { *wl = *wr = 0.0f; return; }
    const float hi = (float)(d->n - 4);
    float wantl = c->time * d->sr, wantr = c->time * c->ratio * d->sr;
    wantl = wantl < 2.0f ? 2.0f : wantl > hi ? hi : wantl;
    wantr = wantr < 2.0f ? 2.0f : wantr > hi ? hi : wantr;
    if (d->t[0] < 0) { d->t[0] = wantl; d->t[1] = wantr; }
    d->t[0] += (wantl - d->t[0]) * 0.0005f;
    d->t[1] += (wantr - d->t[1]) * 0.0005f;
    if (c->tone != d->lpa_hz) {
        d->lpa_hz = c->tone;
        d->lpa = c->tone > 0 ? 1.0f - expf(-6.2831853f * c->tone / d->sr) : 1.0f;
    }
    const float fb = c->fb < 0 ? 0 : c->fb > 0.98f ? 0.98f : c->fb;
    float yl = swtd_dl_read(d, 0, d->t[0]), yr = swtd_dl_read(d, 1, d->t[1]);
    d->lp[0] += d->lpa * (yl - d->lp[0]);
    d->lp[1] += d->lpa * (yr - d->lp[1]);
    float ol = yl, or_ = yr;
    if (c->mode == SWTD_DL_STEREO) {
        d->buf[0][d->w] = swtd_dl_sat(xl + d->lp[0] * fb);
        d->buf[1][d->w] = swtd_dl_sat(xr + d->lp[1] * fb);
    } else {
        /* the first side gets the input, each repeat crosses over; the second side's echoes come a feedback
           quieter, the output gains even that out (pairs: first, second, then the next pair a feedback lower) */
        const float g = fb > 0.35f ? fb : 0.35f;
        const float p1 = sqrtf((1.0f + fb * fb) / (1.0f + fb * fb / (g * g))), p2 = p1 / g;
        const float in = (xl + xr) * 0.5f;
        if (c->mode == SWTD_DL_PINGPONG) {
            d->buf[0][d->w] = swtd_dl_sat(in + d->lp[1] * fb);
            d->buf[1][d->w] = swtd_dl_sat(d->lp[0] * fb);
            ol *= p1; or_ *= p2;
        } else {
            d->buf[1][d->w] = swtd_dl_sat(in + d->lp[0] * fb);
            d->buf[0][d->w] = swtd_dl_sat(d->lp[1] * fb);
            ol *= p2; or_ *= p1;
        }
    }
    d->w = d->w + 1 >= d->n ? 0 : d->w + 1;
    if (c->mono) { float m = (ol + or_) * 0.5f; ol = or_ = m; }
    *wl = ol; *wr = or_;
}

#ifdef __cplusplus
}
#endif
#endif
