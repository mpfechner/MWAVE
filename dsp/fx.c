/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
#include "fx.h"
#include "dr.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TWO_PI 6.28318530718f
#define PI_F 3.14159265359f

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float tanh_s(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float bip(float v) { return dr_bip(v); }
static inline float wrap1(float t) { return t - floorf(t); }

/* the reverb's lines (ms at their longest), its diffusers (ms) */
static const float RV_MS[DR_RV_LINES] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
static const float AP_MS[8] = { 4.77f, 3.59f, 12.73f, 9.30f, 4.31f, 3.93f, 11.87f, 10.12f };
static const float LA_MS[DR_RV_LINES] = { 3.1f, 4.7f, 5.3f, 2.9f, 6.1f, 3.7f, 7.3f, 4.1f };

static float *buf(int n) { return (float *)calloc((size_t)n + 4, sizeof(float)); }

int dr_fx_init(dr_fx_t *f, float sr)
{
    memset(f, 0, sizeof *f);
    f->sr = sr;
    f->cbn = 1;
    while (f->cbn < (int)(sr * 0.16f)) f->cbn <<= 1;
    f->dbn = (int)(sr * 2.8f);
    f->pren = (int)(sr * 1.05f);
    int ok = 1;
    for (int c = 0; c < 2; c++) {
        f->cb[c] = buf(f->cbn);
        f->db[c] = buf(f->dbn);
        ok &= f->cb[c] && f->db[c];
    }
    for (int c = 0; c < 2; c++) { f->pre[c] = buf(f->pren); ok &= f->pre[c] != 0; }
    for (int k = 0; k < 8; k++) { f->apn[k] = (int)(AP_MS[k] * 0.001f * sr) + 1; f->ap[k] = buf(f->apn[k]); ok &= f->ap[k] != 0; }
    for (int k = 0; k < DR_RV_LINES; k++) {
        f->lnn[k] = (int)(RV_MS[k] * 0.0016f * sr) + (int)(0.0005f * sr) + 16; f->ln[k] = buf(f->lnn[k]); ok &= f->ln[k] != 0;
        f->lan[k] = (int)(LA_MS[k] * 0.001f * sr) + 1; f->la[k] = buf(f->lan[k]); ok &= f->la[k] != 0;
        f->lph[k] = (float)k * 0.137f; f->lsn[k] = sinf(TWO_PI * f->lph[k]); f->lcs[k] = cosf(TWO_PI * f->lph[k]);
    }
    if (!ok) { dr_fx_free(f); return 0; }
    f->dtime = -1.0f;
    f->lim = 1.0f;
    return 1;
}

void dr_fx_free(dr_fx_t *f)
{
    for (int c = 0; c < 2; c++) { free(f->cb[c]); free(f->db[c]); f->cb[c] = f->db[c] = 0; }
    for (int c = 0; c < 2; c++) { free(f->pre[c]); f->pre[c] = 0; }
    for (int k = 0; k < 8; k++) { free(f->ap[k]); f->ap[k] = 0; }
    for (int k = 0; k < DR_RV_LINES; k++) { free(f->ln[k]); f->ln[k] = 0; free(f->la[k]); f->la[k] = 0; }
}

void dr_fx_clear(dr_fx_t *f)
{
    for (int c = 0; c < 2; c++) {
        if (f->cb[c]) memset(f->cb[c], 0, sizeof(float) * (size_t)f->cbn);
        if (f->db[c]) memset(f->db[c], 0, sizeof(float) * (size_t)f->dbn);
        f->rhp[c] = 0;
        f->dlp[c] = f->dhold[c] = f->ddc_x[c] = f->ddc_y[c] = 0;
        memset(f->pap[c], 0, sizeof f->pap[c]);
        f->pfb[c] = f->cfb[c] = f->dlpf[c] = f->rlp[c] = 0;
    }
    for (int c = 0; c < 2; c++) if (f->pre[c]) memset(f->pre[c], 0, sizeof(float) * (size_t)f->pren);
    for (int k = 0; k < 8; k++) if (f->ap[k]) memset(f->ap[k], 0, sizeof(float) * (size_t)f->apn[k]);
    for (int k = 0; k < DR_RV_LINES; k++) {
        if (f->ln[k]) memset(f->ln[k], 0, sizeof(float) * (size_t)f->lnn[k]);
        if (f->la[k]) memset(f->la[k], 0, sizeof(float) * (size_t)f->lan[k]);
        f->lnl[k] = 0;
    }
    f->lim = 1.0f;
}

static void dist_run(dr_fx_t *f, const float *pv, float *l, float *r, int n)
{
    float mix = pv[P_DST_MIX];
    if (mix <= 0.0001f && f->xmix_s <= 0.0001f) { f->xmix_s = 0; return; }
    const int type = (int)lrintf(pv[P_DST_TYPE]);
    const float drive = pv[P_DST_DRIVE], g = 1.0f + drive * drive * 30.0f;
    const float fc = 800.0f * powf(25.0f, pv[P_DST_TONE]);
    const float lpa = 1.0f - expf(-TWO_PI * clampf(fc, 100.0f, f->sr * 0.45f) / f->sr);
    const float lvl = pv[P_DST_LEVEL] * 1.4f;
    const float bits = powf(2.0f, 12.0f - drive * 10.5f);
    const float hold = 1.0f + drive * drive * 40.0f;
    const float dm = (mix - f->xmix_s) / (float)n;
    for (int i = 0; i < n; i++) {
        f->xmix_s += dm;
        float m = f->xmix_s, dry_g = m < 0.5f ? 1.0f : 2.0f * (1.0f - m), wet_g = m < 0.5f ? 2.0f * m : 1.0f;
        if (type == DT_CRUSH2) { f->dcnt += 1.0f; if (f->dcnt >= hold) { f->dcnt -= hold; f->dhold[0] = l[i]; f->dhold[1] = r[i]; } }
        for (int c = 0; c < 2; c++) {
            float x = c ? r[i] : l[i], y;
            switch (type) {
            case DT_SOFT: { float t = tanh_s(x * g); y = t + 0.35f * fabsf(t); break; }
            case DT_HARD: { float t = clampf(x * g, -1.0f, 1.0f); y = 0.55f * t + 0.45f * (fabsf(t) * 2.0f - 1.0f) * (fabsf(x) > 1e-4f ? 1.0f : 0.0f); break; }
            case DT_CRUSH1: y = floorf(x * bits + 0.5f) / bits * (1.0f + drive); break;
            case DT_CRUSH2: y = f->dhold[c] * (1.0f + drive * 0.5f); break;
            default: { float s = x * g * 0.6f; for (int q = 0; q < 4 && (s > 1.0f || s < -1.0f); q++) s = s > 1.0f ? 2.0f - s : -2.0f - s; y = tanh_s(s * 1.6f); break; }
            }
            /* (the DC the rectifiers make, taken out; the rolloff on the wet only) */
            float dcy = y - f->ddc_x[c] + 0.995f * f->ddc_y[c];
            f->ddc_x[c] = y; f->ddc_y[c] = dcy;
            f->dlp[c] += lpa * (dcy - f->dlp[c]);
            float out = x * dry_g + f->dlp[c] * lvl * wet_g * 0.7f;
            if (c) r[i] = out; else l[i] = out;
        }
    }
}

/* --------------------------------------------------------------------------------- phaser --- */
static void phaser_run(dr_fx_t *f, const float *pv, float *l, float *r, int n)
{
    float mix = pv[P_PH_MIX];
    if (mix <= 0.0001f && f->pmix_s <= 0.0001f) { f->pmix_s = 0; return; }
    const float rate = 0.02f * powf(250.0f, pv[P_PH_RATE]), depth = pv[P_PH_DEPTH], fb = bip(pv[P_PH_FB]) * 0.9f;
    const float dm = (mix - f->pmix_s) / (float)n;
    float a[2];
    for (int i = 0; i < n; i++) {
        if ((i & 7) == 0) {
            f->pph = wrap1(f->pph + rate * 8.0f / f->sr);
            for (int c = 0; c < 2; c++) {
                float lfo = 0.5f + 0.5f * sinf(TWO_PI * (f->pph + (c ? 0.25f : 0.0f)));
                float fr = 220.0f * powf(18.0f, depth * lfo);
                float t = tanf(PI_F * clampf(fr, 20.0f, f->sr * 0.4f) / f->sr);
                a[c] = (t - 1.0f) / (t + 1.0f);
            }
        }
        f->pmix_s += dm;
        float m = f->pmix_s, dry_g = m < 0.5f ? 1.0f : 2.0f * (1.0f - m), wet_g = m < 0.5f ? 2.0f * m : 1.0f;
        for (int c = 0; c < 2; c++) {
            float x = c ? r[i] : l[i];
            float y = x + fb * f->pfb[c];
            for (int s = 0; s < 6; s++) {
                float z = f->pap[c][s];
                float o = a[c] * y + z;
                f->pap[c][s] = y - a[c] * o;
                y = o;
            }
            f->pfb[c] = y;
            float out = x * dry_g + y * wet_g;
            if (c) r[i] = out; else l[i] = out;
        }
    }
}

/* ---------------------------------------------------------------------------- the chorus --- */
static inline float tap(const float *b, int n, int w, float d)
{
    float rp = (float)w - d;
    while (rp < 0) rp += (float)n;
    int a = (int)rp; float fr = rp - (float)a;
    int a1 = (a + 1) & (n - 1);
    a &= n - 1;
    return b[a] + (b[a1] - b[a]) * fr;
}

static void chorus_run(dr_fx_t *f, const float *pv, float *l, float *r, int n)
{
    float mix = pv[P_CH_MIX];
    if (mix <= 0.0001f && f->cmix_s <= 0.0001f) {
        /* out: its line still takes the sound, so it comes back in from the sound, not from silence (no click) */
        f->cmix_s = 0;
        f->cfb[0] = f->cfb[1] = 0;
        for (int i = 0; i < n; i++) {
            f->cb[0][f->cbw] = l[i];
            f->cb[1][f->cbw] = r[i];
            f->cbw = (f->cbw + 1) & (f->cbn - 1);
        }
        return;
    }
    const int mode = (int)lrintf(pv[P_CH_MODE]);
    const float sr = f->sr, rate = 0.03f * powf(250.0f, pv[P_CH_RATE]), depth = pv[P_CH_DEPTH];
    float fb = bip(pv[P_CH_FB]);
    float base_ms, dep_ms;
    switch (mode) {
    case CM_FLANGER: base_ms = 0.7f; dep_ms = 5.0f * depth; fb *= 0.95f; break;
    case CM_DOUBLER: base_ms = 22.0f; dep_ms = 1.5f * depth; fb *= 0.3f; break;
    case CM_SLAPBACK: base_ms = 50.0f + 100.0f * depth; dep_ms = 0.0f; fb *= 0.7f; break;
    default: base_ms = 9.0f; dep_ms = 7.0f * depth; fb *= 0.6f; break;
    }
    const float dm = (mix - f->cmix_s) / (float)n;
    const int N = f->cbn;
    for (int i = 0; i < n; i++) {
        f->cph = wrap1(f->cph + rate / sr);
        f->cmix_s += dm;
        float m = f->cmix_s, dry_g = m < 0.5f ? 1.0f : 2.0f * (1.0f - m), wet_g = m < 0.5f ? 2.0f * m : 1.0f;
        float out[2];
        for (int c = 0; c < 2; c++) {
            float lfo = sinf(TWO_PI * (f->cph + (c ? 0.25f : 0.0f)));
            float ms = base_ms + dep_ms * 0.5f * (1.0f + lfo) + (mode == CM_DOUBLER && c ? 7.0f : 0.0f) + (mode == CM_SLAPBACK && c ? 11.0f : 0.0f);
            float d = clampf(ms * 0.001f * sr, 1.0f, (float)(N - 4));
            float y = tap(f->cb[c], N, f->cbw, d);
            f->cfb[c] = y;
            out[c] = y;
        }
        float xl = l[i], xr = r[i];
        f->cb[0][f->cbw] = xl + fb * f->cfb[mode == CM_FLANGER ? 0 : 1];
        f->cb[1][f->cbw] = xr + fb * f->cfb[mode == CM_FLANGER ? 1 : 0];
        f->cbw = (f->cbw + 1) & (N - 1);
        l[i] = xl * dry_g + out[0] * wet_g;
        r[i] = xr * dry_g + out[1] * wet_g;
    }
}

/* ----------------------------------------------------------------------------------- delay --- */
static void delay_run(dr_fx_t *f, const float *pv, float bpm, float *l, float *r, int n)
{
    float mix = pv[P_DL_MIX] * 0.5f;
    if (mix <= 0.0001f && f->dmix_s <= 0.0001f) { f->dmix_s = 0; f->dtime = -1.0f; return; }
    const float sr = f->sr;
    int sy = (int)lrintf(pv[P_DL_SYNC]);
    float sec = sy > 0 && bpm > 0 ? 60.0f / bpm * DR_SYNC_BEATS[sy] : 0.002f + 2.7f * pv[P_DL_TIME] * pv[P_DL_TIME];
    float want = clampf(sec * sr, 2.0f, (float)(f->dbn - 4));
    if (f->dtime < 0) f->dtime = want;
    const float fb = pv[P_DL_FB] * 0.98f;
    const int ping = (int)lrintf(pv[P_DL_PING]);
    const float lpa = 1.0f - expf(-TWO_PI * 6500.0f / sr);
    const float dm = (mix - f->dmix_s) / (float)n;
    const int N = f->dbn;
    for (int i = 0; i < n; i++) {
        f->dtime += (want - f->dtime) * 0.0005f;
        f->dmix_s += dm;
        float rp = (float)f->dbw - f->dtime;
        while (rp < 0) rp += (float)N;
        int a = (int)rp; float fr = rp - (float)a; int a1 = a + 1 >= N ? 0 : a + 1;
        float yl = f->db[0][a] + (f->db[0][a1] - f->db[0][a]) * fr;
        float yr = f->db[1][a] + (f->db[1][a1] - f->db[1][a]) * fr;
        f->dlpf[0] += lpa * (yl - f->dlpf[0]);
        f->dlpf[1] += lpa * (yr - f->dlpf[1]);
        float xl = l[i], xr = r[i];
        if (ping) {
            /* (the input into the left, each repeat crossing over) */
            f->db[0][f->dbw] = tanh_s((xl + xr) * 0.5f + f->dlpf[1] * fb);
            f->db[1][f->dbw] = tanh_s(f->dlpf[0] * fb);
        } else {
            f->db[0][f->dbw] = tanh_s(xl + f->dlpf[0] * fb);
            f->db[1][f->dbw] = tanh_s(xr + f->dlpf[1] * fb);
        }
        f->dbw = f->dbw + 1 >= N ? 0 : f->dbw + 1;
        float m = f->dmix_s;
        l[i] = xl * (1.0f - m) + yl * m * 1.6f;
        r[i] = xr * (1.0f - m) + yr * m * 1.6f;
    }
}

/* ---------------------------------------------------------------------------------- reverb --- */
/* stereo in: each side its pre-delay and four diffusers; eight lines fed back through a Householder matrix, each line
   wandering slowly in length (no two alike) and diffusing again inside the loop (an allpass in it) - the tail dense,
   soft, never metallic; damping in the loop, darkness and a low cut on the way out */
static inline float lin_read(const float *b, int N, int w, float d)
{
    float p = (float)w - d;
    while (p < 0) p += (float)N;
    int a = (int)p; float fr = p - (float)a; int a1 = a + 1 >= N ? 0 : a + 1;
    return b[a] + (b[a1] - b[a]) * fr;
}
static void reverb_run(dr_fx_t *f, const float *pv, float *l, float *r, int n)
{
    float mix = pv[P_RV_MIX];
    if (mix <= 0.0001f && f->rmix_s <= 0.0001f) { f->rmix_s = 0; return; }
    const float sr = f->sr, T = 0.3f + 19.7f * pv[P_RV_SIZE] * pv[P_RV_SIZE] * pv[P_RV_SIZE];
    /* (a longer time, a larger room: the lines grow with it) */
    const float scale = 0.7f + 0.85f * clampf(T / 6.0f, 0.0f, 1.0f);
    float len[DR_RV_LINES], g[DR_RV_LINES];
    const float wob = 0.00028f * sr;                         /* the wander: about a quarter of a millisecond */
    for (int k = 0; k < DR_RV_LINES; k++) {
        len[k] = RV_MS[k] * 0.001f * sr * scale;
        float total = (len[k] + LA_MS[k] * 0.001f * sr) / sr;
        g[k] = powf(10.0f, -3.0f * total / T);
    }
    const int pre = (int)clampf(pv[P_RV_PRE] * pv[P_RV_PRE] * sr, 1.0f, (float)(f->pren - 2));
    const float damp = 1.0f - pv[P_RV_DAMP] * 0.8f;
    const float dark = 1.0f - expf(-TWO_PI * (18000.0f * powf(0.09f, pv[P_RV_DARK])) / sr);
    const float lowcut = expf(-TWO_PI * 90.0f / sr);
    const float dm = (mix - f->rmix_s) / (float)n;
    static const float RATE[DR_RV_LINES] = { 0.31f, 0.47f, 0.59f, 0.37f, 0.71f, 0.43f, 0.83f, 0.53f };
    float rot[DR_RV_LINES];
    for (int k = 0; k < DR_RV_LINES; k++) rot[k] = TWO_PI * RATE[k] / sr;
    for (int i = 0; i < n; i++) {
        f->rmix_s += dm;
        /* pre-delay, each side */
        f->pre[0][f->prew] = l[i]; f->pre[1][f->prew] = r[i];
        int rp = f->prew - pre; if (rp < 0) rp += f->pren;
        float in[2] = { f->pre[0][rp], f->pre[1][rp] };
        f->prew = f->prew + 1 >= f->pren ? 0 : f->prew + 1;
        /* diffusion: four allpasses each side */
        for (int c = 0; c < 2; c++)
            for (int k = 0; k < 4; k++) {
                int q = c * 4 + k;
                float *b = f->ap[q]; int N = f->apn[q], w = f->apw[q];
                float d = b[w], x = in[c];
                float y = -0.7f * x + d;
                b[w] = x + 0.7f * y;
                f->apw[q] = w + 1 >= N ? 0 : w + 1;
                in[c] = y;
            }
        /* the lines: each read where it wanders to, damped, through its own diffuser */
        float o[DR_RV_LINES], sum = 0;
        for (int k = 0; k < DR_RV_LINES; k++) {
            /* (the wander: a pointer turned a hair each sample, kept at length one) */
            float sn = f->lsn[k] + rot[k] * f->lcs[k], cs = f->lcs[k] - rot[k] * f->lsn[k];
            float nrm = 1.5f - 0.5f * (sn * sn + cs * cs);
            f->lsn[k] = sn * nrm; f->lcs[k] = cs * nrm;
            float d = len[k] + wob * (1.0f + f->lsn[k]);
            int N = f->lnn[k];
            if (d > (float)(N - 3)) d = (float)(N - 3);
            float y = lin_read(f->ln[k], N, f->lnw[k], d);
            f->lnl[k] += damp * (y - f->lnl[k]);
            /* (the diffuser in the loop) */
            float *ab = f->la[k]; int AN = f->lan[k], aw = f->law[k];
            float ad = ab[aw], x = f->lnl[k];
            float ay = -0.5f * x + ad;
            ab[aw] = x + 0.5f * ay;
            f->law[k] = aw + 1 >= AN ? 0 : aw + 1;
            o[k] = ay * g[k];
            sum += o[k];
        }
        sum *= 2.0f / DR_RV_LINES;
        float wl = 0, wr = 0;
        for (int k = 0; k < DR_RV_LINES; k++) {
            /* (left into the even lines, right into the odd ones) */
            float x = o[k] - sum + in[k & 1] * ((k & 2) ? -0.32f : 0.32f);
            f->ln[k][f->lnw[k]] = x;
            f->lnw[k] = f->lnw[k] + 1 >= f->lnn[k] ? 0 : f->lnw[k] + 1;
            /* the outputs: two different sums of all the lines (wide, but never hollow in mono) */
            static const float SL[DR_RV_LINES] = { 1, 1, -1, 1, 1, -1, 1, -1 }, SR[DR_RV_LINES] = { 1, -1, 1, 1, -1, 1, 1, -1 };
            wl += o[k] * SL[k]; wr += o[k] * SR[k];
        }
        wl *= 0.5f; wr *= 0.5f;
        f->rlp[0] += dark * (wl - f->rlp[0]);
        f->rlp[1] += dark * (wr - f->rlp[1]);
        /* (no rumble: a gentle low cut on the wet) */
        f->rhp[0] += (1.0f - lowcut) * (f->rlp[0] - f->rhp[0]);
        f->rhp[1] += (1.0f - lowcut) * (f->rlp[1] - f->rhp[1]);
        float outl = f->rlp[0] - f->rhp[0], outr = f->rlp[1] - f->rhp[1];
        float m = f->rmix_s, dry_g = m < 0.5f ? 1.0f : 2.0f * (1.0f - m), wet_g = m < 0.5f ? 2.0f * m : 1.0f;
        l[i] = l[i] * dry_g + outl * wet_g * 0.75f;
        r[i] = r[i] * dry_g + outr * wet_g * 0.75f;
    }
}

/* ---------------------------------------------------------------------------------- the lot --- */
void dr_fx_run(dr_fx_t *f, const float *pv, float bpm, float *l, float *r, int n)
{
    /* EFFECTS ON / OFF: all of them out (the limiter stays) */
    if (pv[P_FX_ON] > 0.5f) {
        dist_run(f, pv, l, r, n);
        phaser_run(f, pv, l, r, n);
        chorus_run(f, pv, l, r, n);
        delay_run(f, pv, bpm, l, r, n);
        reverb_run(f, pv, l, r, n);
    }
    /* the limiter: quick to come down past -1 dB, slow to let go */
    const float att = 1.0f - expf(-1.0f / (0.0008f * f->sr)), rel = 1.0f - expf(-1.0f / (0.12f * f->sr));
    for (int i = 0; i < n; i++) {
        float pk = fabsf(l[i]) > fabsf(r[i]) ? fabsf(l[i]) : fabsf(r[i]);
        float want = pk > 0.89f ? 0.89f / pk : 1.0f;
        f->lim += (want < f->lim ? att : rel) * (want - f->lim);
        l[i] *= f->lim; r[i] *= f->lim;
    }
}
