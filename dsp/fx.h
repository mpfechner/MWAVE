/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The effects, in a fixed order: ANALOG DISTORTION (soft / hard rectifier, bit crusher I / II, gnasher; its tone, mix,
 * level) -> PHASER (six stages) -> CHORUS / FLANGER / DOUBLER / SLAPBACK -> DELAY (stereo or ping-pong) -> REVERB (stereo
 * in, diffused, eight lines that each wander a little - dense and soft) -> a limiter. Each reads its parameters straight
 * from the patch's; one whose mix is at zero costs nothing; EFFECTS OFF leaves them all out. */
#pragma once
#include "swtd_delay.h"

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } dr_bq_t;

#define DR_RV_LINES 8
typedef struct {
    float sr;
    /* distortion */
    float dlp[2], dhold[2], dcnt, ddc_x[2], ddc_y[2], xmix_s;
    /* phaser */
    float pap[2][6], pfb[2], pph, pmix_s;
    /* chorus */
    float *cb[2]; int cbn, cbw; float cph, cfb[2], cmix_s;
    /* delay */
    swtd_delay_t dl; float dmix_s;   /* the shared delay (swtd-common) */
    /* reverb */
    float *pre[2]; int pren, prew;
    float *ap[8]; int apn[8], apw[8];                     /* the input's diffusers: four each side */
    float *ln[DR_RV_LINES]; int lnn[DR_RV_LINES], lnw[DR_RV_LINES]; float lnl[DR_RV_LINES];
    float *la[DR_RV_LINES]; int lan[DR_RV_LINES], law[DR_RV_LINES];   /* a diffuser inside each line */
    float lph[DR_RV_LINES], lsn[DR_RV_LINES], lcs[DR_RV_LINES];   /* each line's own slow wander (a turning pointer) */
    float rlp[2], rhp[2], rph, rmix_s;
    /* the limiter */
    float lim;
} dr_fx_t;

int dr_fx_init(dr_fx_t *f, float sr);              /* 0: no memory */
void dr_fx_free(dr_fx_t *f);
void dr_fx_clear(dr_fx_t *f);
/* pv: the patch's parameters; bpm the tempo (synced delay); l, r in place */
void dr_fx_run(dr_fx_t *f, const float *pv, float bpm, float *l, float *r, int n);
