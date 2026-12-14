/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* OASE: a big analog-style polysynth - its voice, up to 32 of them.
 *
 *   OSC 1, OSC 2   SQR, SAW, TRI, SINE switched in together (any number at once), PULSE WIDTH, PWM (LFO 2), SEMITONE
 *                  (+-24), CENTS (+-50), FINE (+-10 cents); OSC 1: OSC 2 FM (linear, audio rate); OSC 2: ENV 1 AMOUNT
 *                  (the pitch envelope, to OSC 1, OSC 2 or both). SYNC between them: OFF, HARD (OSC 1 restarted by
 *                  OSC 2) or SOFT (OSC 1 turned back by it). A SUB under each (a square an octave down).
 *   SOURCES        OSC 1, SUB 1, RING MOD (OSC 1 x OSC 2), NOISE (white, pink, red), OSC 2, SUB 2 at their levels;
 *                  FEEDBACK: the voice's own output back into its filters (grit, growl)
 *   FILTER 1       a 2-pole state-variable filter (12 dB), its low pass, high pass and band pass all out at once;
 *                  FREQ, RESONANCE, ENV 2 AMOUNT, KEY TRACK
 *   FILTER 2       a 4-pole ladder low pass (24 dB): FREQ, RESONANCE, ENV 2 AMOUNT, KEY TRACK. Its INPUT: the pre
 *                  filter mix, FILTER 1's band pass or FILTER 1's notch. FILTER BYPASS: both left out.
 *   OUTPUT         F1 LOW PASS, F1 HIGH PASS (both up: a notch), F1 BAND PASS (BP INVERT), F2 LOW PASS and PRE
 *                  FILTER (OSC 1's sine, OSC 2's sine, the ring or the whole mix, unfiltered) at their levels
 *   ENV 1 (PITCH), ENV 2 (FILTER), ENV 3 (AMP)
 *                  each: DELAY, ATTACK, DECAY 1 to the D2 LEVEL, DECAY 2 to the SUSTAIN, RELEASE 1 to the R2 LEVEL,
 *                  RELEASE 2 to silence; LOOP (from the sustain back to the attack while the key is held), DYNAMICS
 *                  (velocity to its depth)
 *   LFO 1, 2, 3    8 shapes, RATE 0.05 .. 30 Hz (or the tempo), FREE / KEY / RANDOM phase, an AMOUNT to a TARGET;
 *                  LFO 1 its DELAY. LFO 2 also drives the PWM.
 *   S&H            a sample & hold of noise: RATE (or the tempo), SMOOTH, AMOUNT to a TARGET
 *   MOD MATRIX     eight slots: SOURCE, DESTINATION, AMOUNT (+-)
 *   VOICE          LEVEL, PAN, SPREAD (the voices across the stereo field)
 *   KBD MODE       POLY, MONO, UNISON (2..16 voices on a key, UNISON DETUNE); PORTAMENTO (TIME, ALWAYS / LEGATO)
 *   CLOCK / ARP    UP, DOWN, UP & DOWN, CHORD, RANDOM over 1..3 octaves, 16 patterns, the division, GATE, its own tempo or
 *                  the host's, HOLD
 *   EFFECTS        ANALOG DISTORTION (soft / hard rectifier, bit crusher I / II, gnasher), PHASER, CHORUS / FLANGER /
 *                  DOUBLER / SLAPBACK, DELAY (stereo or ping-pong), REVERB; a limiter at the end
 *   playing        BEND RANGE, the RIBBON (a modulation source), MPE (each note its own bend, pressure and slide)
 *
 * One dr_t is one instance; parameters are floats: a knob 0..1 (shown 0..127, or -64..+63 when bipolar), a choice its
 * index, a switch 0 / 1. All calls from one thread (the audio thread). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    /* keyboard */
    P_KBD_MODE, P_UNI_VOICES, P_UNI_DETUNE, P_PORTA_ON, P_PORTA_TIME, P_PORTA_MODE, P_BEND,
    /* OSC 1 */
    P_O1_SQR, P_O1_SAW, P_O1_TRI, P_O1_SINE, P_O1_PW, P_O1_PWM, P_O1_SEMI, P_O1_CENTS, P_O1_FINE, P_O1_FM,
    /* OSC 2 */
    P_O2_SQR, P_O2_SAW, P_O2_TRI, P_O2_SINE, P_O2_PW, P_O2_PWM, P_O2_SEMI, P_O2_CENTS, P_O2_FINE, P_O2_ENV1, P_ENV1_DEST,
    P_SYNC,
    /* sources */
    P_MX_O1, P_MX_SUB1, P_MX_RING, P_MX_NOISE, P_MX_O2, P_MX_SUB2, P_NOISE_COLOR, P_FEEDBACK,
    /* filters */
    P_F1_FREQ, P_F1_RES, P_F1_ENV, P_F1_KEY,
    P_F2_FREQ, P_F2_RES, P_F2_ENV, P_F2_KEY, P_F2_INPUT, P_F_BYPASS,
    /* output mix */
    P_PF_F1LP, P_PF_F1HP, P_PF_F1BP, P_BP_INVERT, P_PF_F2LP, P_PF_PRE, P_PF_SRC,
    /* envelopes: eleven each */
    P_E1_DELAY, P_E1_A, P_E1_D1, P_E1_D2L, P_E1_D2, P_E1_S, P_E1_R1, P_E1_R2L, P_E1_R2, P_E1_LOOP, P_E1_DYN,
    P_E2_DELAY, P_E2_A, P_E2_D1, P_E2_D2L, P_E2_D2, P_E2_S, P_E2_R1, P_E2_R2L, P_E2_R2, P_E2_LOOP, P_E2_DYN,
    P_E3_DELAY, P_E3_A, P_E3_D1, P_E3_D2L, P_E3_D2, P_E3_S, P_E3_R1, P_E3_R2L, P_E3_R2, P_E3_LOOP, P_E3_DYN,
    /* LFOs: six each (LFO 1 a seventh: its delay) */
    P_L1_SHAPE, P_L1_RATE, P_L1_SYNC, P_L1_MODE, P_L1_AMT, P_L1_DST, P_L1_DELAY,
    P_L2_SHAPE, P_L2_RATE, P_L2_SYNC, P_L2_MODE, P_L2_AMT, P_L2_DST,
    P_L3_SHAPE, P_L3_RATE, P_L3_SYNC, P_L3_MODE, P_L3_AMT, P_L3_DST,
    P_SH_RATE, P_SH_SYNC, P_SH_SMOOTH, P_SH_AMT, P_SH_DST,
    /* voice mix */
    P_LEVEL, P_PAN, P_SPREAD,
    /* the modulation matrix: eight slots of three */
    P_M1_SRC, P_M1_DST, P_M1_AMT, P_M2_SRC, P_M2_DST, P_M2_AMT, P_M3_SRC, P_M3_DST, P_M3_AMT, P_M4_SRC, P_M4_DST, P_M4_AMT,
    P_M5_SRC, P_M5_DST, P_M5_AMT, P_M6_SRC, P_M6_DST, P_M6_AMT, P_M7_SRC, P_M7_DST, P_M7_AMT, P_M8_SRC, P_M8_DST, P_M8_AMT,
    /* arpeggiator */
    P_ARP_ON, P_ARP_HOLD, P_ARP_MODE, P_ARP_RANGE, P_ARP_PATTERN, P_ARP_DIV, P_ARP_GATE, P_ARP_TEMPO, P_ARP_SYNC,
    /* effects */
    P_FX_ON,
    P_DST_TYPE, P_DST_DRIVE, P_DST_TONE, P_DST_MIX, P_DST_LEVEL,
    P_PH_RATE, P_PH_DEPTH, P_PH_FB, P_PH_MIX,
    P_CH_MODE, P_CH_RATE, P_CH_DEPTH, P_CH_FB, P_CH_MIX,
    P_DL_TIME, P_DL_SYNC, P_DL_FB, P_DL_PING, P_DL_MIX, P_DL_RTIME, P_DL_MONO,
    P_RV_SIZE, P_RV_PRE, P_RV_DARK, P_RV_DAMP, P_RV_MIX,
    /* the instrument (not the patch's) */
    P_VOICES, P_TUNE, P_VOLUME, P_MPE, P_MPE_RANGE, P_RIBBON,
    /* Appended patch parameters keep every existing parameter index stable. */
    P_MX_O3, P_O3_SEMI, P_O3_FINE, P_O3_TABLE, P_O3_POSITION, P_O3_MODE,
    DR_NPARAM
};
#define P_INSTRUMENT P_VOICES
static inline int dr_is_instrument_param(int p) { return p >= P_INSTRUMENT && p < P_MX_O3; }
#define DR_NSLOT 8
#define DR_ENVP 11                       /* parameters per envelope */

/* -------------------------------------------------------------------------- the parameters --- */
enum { PK_UNI, PK_BI, PK_CHOICE, PK_SWITCH };
typedef struct {
    const char *id;                      /* stable (the host's, the patch files'): "o1_saw" */
    const char *name;                    /* "OSC 1 SAW" */
    const char *display;                 /* the display's words: "Osc 1 Saw" */
    uint8_t kind, count;                 /* count: a choice's choices */
    float def;                           /* INIT's value */
    const char *const *choice;
} dr_param_t;
const dr_param_t *dr_param_info(int p);
float dr_param_max(int p);               /* 1 for a knob or a switch, count - 1 for a choice */
int dr_param_find(const char *id);       /* -1: none */
void dr_value_text(int p, float v, char *out, int len);
static inline int dr_u127(float v) { int i = (int)(v * 127.0f + 0.5f); return i < 0 ? 0 : i > 127 ? 127 : i; }
static inline float dr_from127(int i) { return (float)i / 127.0f; }
static inline float dr_bip(float v) { return (float)(dr_u127(v) - 64) / 64.0f; }      /* -1 .. +0.984 */
static inline float dr_from_bip(int i) { return (float)(i + 64) / 127.0f; }

/* the choices */
enum { KM_POLY, KM_MONO, KM_UNISON };
enum { PM_ALWAYS, PM_LEGATO };
enum { ED_OSC1, ED_OSC2, ED_BOTH };
enum { SY_OFF, SY_HARD, SY_SOFT };
enum { NC_WHITE, NC_PINK, NC_RED };
enum { F2I_MIX, F2I_NOTCH, F2I_BP, F2I_OFF };
enum { PS_O1SINE, PS_O2SINE, PS_RING, PS_MIX };
enum { LM_FREE, LM_KEY, LM_RANDOM };
#define DR_NLFOSHAPE 8
enum { LT_OFF, LT_PITCH, LT_O1_PITCH, LT_O2_PITCH, LT_PW, LT_O1_FM, LT_F1, LT_F2, LT_FILTERS, LT_F1_RES, LT_F2_RES, LT_AMP, LT_PAN,
       NLT };
enum { MS_OFF, MS_WHEEL, MS_VELOCITY, MS_PRESSURE, MS_SLIDE, MS_KEY, MS_RIBBON, MS_LFO1, MS_LFO2, MS_LFO3, MS_SH, MS_ENV1, MS_ENV2,
       MS_ENV3, MS_RANDOM, NMS };
enum { MD_OFF, MD_PITCH, MD_O1_PITCH, MD_O2_PITCH, MD_O1_PW, MD_O2_PW, MD_O1_FM, MD_MX_O1, MD_MX_O2, MD_MX_SUBS, MD_MX_RING,
       MD_MX_NOISE, MD_FEEDBACK, MD_F1_FREQ, MD_F2_FREQ, MD_FILTERS, MD_F1_RES, MD_F2_RES, MD_PF_F1, MD_PF_F2, MD_AMP, MD_PAN,
       MD_L1_RATE, MD_L2_RATE, MD_L1_AMT, NMD };
enum { AM_UP, AM_DOWN, AM_UPDOWN, AM_CHORD, AM_RANDOM, NAM };
#define DR_NPATTERN 16
enum { AD_4, AD_8, AD_8T, AD_16, AD_16T, AD_32, NAD };
enum { DT_SOFT, DT_HARD, DT_CRUSH1, DT_CRUSH2, DT_GNASHER, NDT };
enum { CM_CHORUS, CM_FLANGER, CM_DOUBLER, CM_SLAPBACK, NCM };
#define DR_NSYNC 16                      /* the tempo divisions (Off first) */
extern const float DR_SYNC_BEATS[DR_NSYNC];

/* -------------------------------------------------------------------------------- the engine --- */
#define DR_MAXVOICE 32
typedef struct dr dr_t;
dr_t *dr_new(float sample_rate);
void dr_free(dr_t *u);
void dr_set_rate(dr_t *u, float sample_rate);      /* (silences) */
void dr_param(dr_t *u, int p, float v);
float dr_get(const dr_t *u, int p);
void dr_transport(dr_t *u, double bpm, double ppq, int playing);   /* each block, from the host (bpm 0: none) */

/* ch: the MIDI channel (1..16) - with MPE on, each note's own bend / pressure / slide come on it */
void dr_note_on(dr_t *u, int note, float vel);     /* vel 0..1 (channel 1) */
void dr_note_off(dr_t *u, int note);
void dr_note_on_ch(dr_t *u, int ch, int note, float vel);
void dr_note_off_ch(dr_t *u, int ch, int note);
void dr_pressure(dr_t *u, float v);                /* channel aftertouch 0..1 */
void dr_bend(dr_t *u, float v);                    /* -1..1 (the patch's bend range) */
void dr_modwheel(dr_t *u, float v);
void dr_brightness(dr_t *u, float v);              /* CC 74, 0..1: moves the cutoffs around their knobs (0.5: none) */
void dr_sustain(dr_t *u, int on);
void dr_ch_bend(dr_t *u, int ch, float semis);
void dr_ch_pressure(dr_t *u, int ch, float v);
void dr_ch_slide(dr_t *u, int ch, float v);        /* CC 74 on the note's channel, 0..1 */
void dr_all_off(dr_t *u);
void dr_render(dr_t *u, float *l, float *r, int n);
void dr_vcm(dr_t *u, float amount);   /* VCM 0..1: each voice its own fixed character (0: all alike) */

/* for the panel */
int dr_active(const dr_t *u);
float dr_level(const dr_t *u);
int dr_overload(const dr_t *u);
int dr_arp_step(const dr_t *u);
float dr_lfo_now(const dr_t *u, int l);            /* LFO 1 / 2 / 3, S&H (3), -1..1 */
float dr_env_now(const dr_t *u, int e);            /* ENV 1 / 2 / 3 of the newest voice, 0..1 */
float dr_tempo(const dr_t *u);
float dr_tempo_of(float v);                        /* the TEMPO knob: 40 .. 240 BPM */
float dr_lfo_rate_hz(float v);                     /* the RATE knob: 0.05 .. 30 Hz */
float dr_lfo_shape_at(int shape, float t);
float dr_env_time(float v);                        /* an envelope's time knob: 0.5 ms .. 30 s */

#ifdef __cplusplus
}
#endif
