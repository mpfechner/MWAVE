/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The parameters: one table, built once. Each: its stable id, its name for the host, its words on the display, its
 * kind, its default (INIT PROGRAM), its choices. And the texts the display shows. */
#include "dr.h"
#include "swtd_delay.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const OFFON[] = { "Off", "On" };
static const char *const KBD[] = { "Poly", "Mono", "Unison" };
static const char *const UNIV[] = { "2", "3", "4", "6", "8", "16" };
static const char *const PMODE[] = { "Always", "Legato" };
static const char *const EDEST[] = { "Osc 1", "Osc 2", "Both" };
static const char *const SYNCM[] = { "Off", "Hard", "Soft" };
static const char *const NCOL[] = { "White", "Pink", "Red" };
static const char *const F2IN[] = { "Mix", "Notch", "BP", "Off" };
static const char *const PSRC[] = { "Osc 1 Sine", "Osc 2 Sine", "Ring Mod", "Pre Mix" };
static const char *const LMODE[] = { "Free", "Key", "Random" };
static const char *const LSHAPE[DR_NLFOSHAPE] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Pulse", "Random",
                                                  "Smooth Rnd" };
static const char *const LDST[NLT] = { "Off", "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Pulse Width", "Osc 1 FM", "F1 Freq",
                                       "F2 Freq", "Both Freqs", "F1 Reso", "F2 Reso", "Amp", "Pan" };
static const char *const MSRC[NMS] = { "Off", "Mod Wheel", "Velocity", "Pressure", "Slide", "Key", "Ribbon", "LFO 1",
                                       "LFO 2", "LFO 3", "S&H", "Env 1", "Env 2", "Env 3", "Random" };
static const char *const MDST[NMD] = { "Off", "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Osc 1 PW", "Osc 2 PW", "Osc 1 FM",
                                       "Mix Osc 1", "Mix Osc 2", "Mix Subs", "Mix Ring", "Mix Noise", "Feedback", "F1 Freq",
                                       "F2 Freq", "Both Freqs", "F1 Reso", "F2 Reso", "Post F1", "Post F2", "Amp", "Pan",
                                       "LFO 1 Rate", "LFO 2 Rate", "LFO 1 Amount" };
static const char *const AMODE[NAM] = { "Up", "Down", "Up&Down", "Chord", "Random" };
static const char *const ARANGE[] = { "1 Oct", "2 Oct", "3 Oct" };
static const char *const APAT[DR_NPATTERN] = { "Straight", "Accent 1", "Accent 3", "Offbeat", "Gallop", "Skip", "Dotted",
                                              "Clave", "Trance Gate", "Stutter", "Waltz", "Bounce", "Push", "Sparse", "Rolling",
                                              "Random Velo" };
static const char *const ADIV[NAD] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
static const char *const DTYPE[NDT] = { "Soft Rect", "Hard Rect", "Crusher I", "Crusher II", "Gnasher" };
static const char *const CMODE[NCM] = { "Chorus", "Flanger", "Doubler", "Slapback" };
static const char *const SYNCS[DR_NSYNC] = { "Off", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4",
                                             "1/2T", "1/4.", "1/2", "1 bar", "2 bars", "4 bars" };
const float DR_SYNC_BEATS[DR_NSYNC] = { 0, 1.0f / 8, 1.0f / 6, 1.0f / 4, 1.0f / 3, 3.0f / 8, 1.0f / 2, 2.0f / 3, 3.0f / 4, 1,
                                        4.0f / 3, 1.5f, 2, 4, 8, 16 };
static const char *const VOICES[] = { "8", "16", "32" };
static const char *const MPER[] = { "12", "24", "48" };
static const char *SEMIS[49], *BENDS[13];
static char semi_txt[49][8], bend_txt[13][8];

static dr_param_t table[DR_NPARAM];
static int built = 0;

static void set(int p, const char *id, const char *name, const char *display, int kind, float def, const char *const *ch, int count)
{
    table[p].id = id; table[p].name = name; table[p].display = display;
    table[p].kind = (uint8_t)kind; table[p].def = def; table[p].choice = ch; table[p].count = (uint8_t)count;
}
#define UNI(p, id, nm, ds, d) set(p, id, nm, ds, PK_UNI, (float)(d) / 127.0f, 0, 0)
#define BI(p, id, nm, ds, d) set(p, id, nm, ds, PK_BI, dr_from_bip(d), 0, 0)
#define CH(p, id, nm, ds, c, d) set(p, id, nm, ds, PK_CHOICE, (float)(d), c, (int)(sizeof c / sizeof c[0]))
#define CHN(p, id, nm, ds, c, n, d) set(p, id, nm, ds, PK_CHOICE, (float)(d), c, n)
#define SW(p, id, nm, ds, d) set(p, id, nm, ds, PK_SWITCH, (float)(d), OFFON, 2)

/* an envelope's eleven (e: 1..3; its defaults: the times and levels) */
static void env(int base, int e, int a, int d1, int d2l, int d2, int s, int r1, int r2l, int r2)
{
    static char ids[3][DR_ENVP][12], names[3][DR_ENVP][32], disp[3][DR_ENVP][24];
    static const char *const ID[DR_ENVP] = { "delay", "a", "d1", "d2l", "d2", "s", "r1", "r2l", "r2", "loop", "dyn" };
    static const char *const NM[DR_ENVP] = { "DELAY", "ATTACK", "DECAY 1", "D2 LEVEL", "DECAY 2", "SUSTAIN", "RELEASE 1",
                                             "R2 LEVEL", "RELEASE 2", "LOOP", "DYNAMICS" };
    static const char *const DS[DR_ENVP] = { "Delay", "Attack", "Decay 1", "D2 Level", "Decay 2", "Sustain", "Release 1",
                                             "R2 Level", "Release 2", "Loop", "Dynamics" };
    static const char *const WHAT[3] = { "PITCH", "FILTER", "AMP" };
    const int k = e - 1;
    const int def[DR_ENVP] = { 0, a, d1, d2l, d2, s, r1, r2l, r2, 0, e == 3 ? 40 : 0 };
    for (int i = 0; i < DR_ENVP; i++) {
        snprintf(ids[k][i], 12, "e%d_%s", e, ID[i]);
        snprintf(names[k][i], 32, "ENV %d (%s) %s", e, WHAT[k], NM[i]);
        snprintf(disp[k][i], 24, "Env%d %s", e, DS[i]);
        if (i == 9) set(base + i, ids[k][i], names[k][i], disp[k][i], PK_SWITCH, 0.0f, OFFON, 2);
        else set(base + i, ids[k][i], names[k][i], disp[k][i], PK_UNI, (float)def[i] / 127.0f, 0, 0);
    }
}

static void build(void)
{
    if (built) return;
    for (int i = 0; i < 49; i++) { snprintf(semi_txt[i], 8, "%+d", i - 24); SEMIS[i] = semi_txt[i]; }
    snprintf(semi_txt[24], 8, "0");
    for (int i = 0; i < 13; i++) { snprintf(bend_txt[i], 8, "%d", i); BENDS[i] = bend_txt[i]; }

    CH(P_KBD_MODE, "kbd_mode", "KBD MODE", "Kbd Mode", KBD, KM_POLY);
    CH(P_UNI_VOICES, "uni_voices", "UNISON VOICES", "Unison Voices", UNIV, 2);
    UNI(P_UNI_DETUNE, "uni_detune", "UNISON DETUNE", "Unison Detune", 24);
    SW(P_PORTA_ON, "porta_on", "PORTAMENTO", "Portamento", 0);
    UNI(P_PORTA_TIME, "porta_time", "PORTAMENTO TIME", "Porta Time", 40);
    CH(P_PORTA_MODE, "porta_mode", "PORTAMENTO MODE", "Porta Mode", PMODE, PM_ALWAYS);
    CHN(P_BEND, "bend", "BEND RANGE", "Bend Range", BENDS, 13, 2);

    SW(P_O1_SQR, "o1_sqr", "OSC 1 SQR", "Osc 1 Square", 0);
    SW(P_O1_SAW, "o1_saw", "OSC 1 SAW", "Osc 1 Saw", 1);
    SW(P_O1_TRI, "o1_tri", "OSC 1 TRI", "Osc 1 Triangle", 0);
    SW(P_O1_SINE, "o1_sine", "OSC 1 SINE", "Osc 1 Sine", 0);
    UNI(P_O1_PW, "o1_pw", "OSC 1 PULSE WIDTH", "Osc 1 PW", 64);
    UNI(P_O1_PWM, "o1_pwm", "OSC 1 PWM", "Osc 1 PWM", 0);
    CHN(P_O1_SEMI, "o1_semi", "OSC 1 SEMITONE", "Osc 1 Semitone", SEMIS, 49, 24);
    BI(P_O1_CENTS, "o1_cents", "OSC 1 CENTS", "Osc 1 Cents", 0);
    BI(P_O1_FINE, "o1_fine", "OSC 1 FINE", "Osc 1 Fine", 0);
    UNI(P_O1_FM, "o1_fm", "OSC 1 OSC 2 FM", "Osc2>Osc1 FM", 0);

    SW(P_O2_SQR, "o2_sqr", "OSC 2 SQR", "Osc 2 Square", 0);
    SW(P_O2_SAW, "o2_saw", "OSC 2 SAW", "Osc 2 Saw", 1);
    SW(P_O2_TRI, "o2_tri", "OSC 2 TRI", "Osc 2 Triangle", 0);
    SW(P_O2_SINE, "o2_sine", "OSC 2 SINE", "Osc 2 Sine", 0);
    UNI(P_O2_PW, "o2_pw", "OSC 2 PULSE WIDTH", "Osc 2 PW", 64);
    UNI(P_O2_PWM, "o2_pwm", "OSC 2 PWM", "Osc 2 PWM", 0);
    CHN(P_O2_SEMI, "o2_semi", "OSC 2 SEMITONE", "Osc 2 Semitone", SEMIS, 49, 24);
    BI(P_O2_CENTS, "o2_cents", "OSC 2 CENTS", "Osc 2 Cents", 7);
    BI(P_O2_FINE, "o2_fine", "OSC 2 FINE", "Osc 2 Fine", 0);
    BI(P_O2_ENV1, "o2_env1", "ENV 1 AMOUNT", "Env1>Pitch", 0);
    CH(P_ENV1_DEST, "env1_dest", "ENV 1 DESTINATION", "Env1 Pitch Dest", EDEST, ED_OSC2);
    CH(P_SYNC, "sync", "SYNC", "Osc Sync", SYNCM, SY_OFF);

    UNI(P_MX_O1, "mx_o1", "MIX OSC 1", "Mix Osc 1", 100);
    UNI(P_MX_SUB1, "mx_sub1", "MIX SUB OSC 1", "Mix Sub 1", 0);
    UNI(P_MX_RING, "mx_ring", "MIX RING MOD", "Mix Ring Mod", 0);
    UNI(P_MX_NOISE, "mx_noise", "MIX NOISE", "Mix Noise", 0);
    UNI(P_MX_O2, "mx_o2", "MIX OSC 2", "Mix Osc 2", 100);
    UNI(P_MX_SUB2, "mx_sub2", "MIX SUB OSC 2", "Mix Sub 2", 0);
    CH(P_NOISE_COLOR, "noise_color", "NOISE COLOR", "Noise Color", NCOL, NC_WHITE);
    UNI(P_FEEDBACK, "feedback", "FILTER FEEDBACK", "Filter Feedback", 0);

    UNI(P_F1_FREQ, "f1_freq", "FILTER 1 FREQ", "F1 Freq", 127);
    UNI(P_F1_RES, "f1_res", "FILTER 1 RESONANCE", "F1 Resonance", 0);
    BI(P_F1_ENV, "f1_env", "FILTER 1 ENV 2 AMOUNT", "F1 Env2 Amt", 0);
    UNI(P_F1_KEY, "f1_key", "FILTER 1 KEY TRACK", "F1 Key Track", 64);
    UNI(P_F2_FREQ, "f2_freq", "FILTER 2 FREQ", "F2 Freq", 90);
    UNI(P_F2_RES, "f2_res", "FILTER 2 RESONANCE", "F2 Resonance", 0);
    BI(P_F2_ENV, "f2_env", "FILTER 2 ENV 2 AMOUNT", "F2 Env2 Amt", 30);
    UNI(P_F2_KEY, "f2_key", "FILTER 2 KEY TRACK", "F2 Key Track", 64);
    CH(P_F2_INPUT, "f2_input", "F2 FEED", "F2 Feed", F2IN, F2I_MIX);
    SW(P_F_BYPASS, "f_bypass", "FILTER BYPASS", "Filter Bypass", 0);

    UNI(P_PF_F1LP, "pf_f1lp", "POST F1 LOW PASS", "Post F1 LP", 0);
    UNI(P_PF_F1HP, "pf_f1hp", "POST F1 HIGH PASS", "Post F1 HP", 0);
    UNI(P_PF_F1BP, "pf_f1bp", "POST F1 BAND PASS", "Post F1 BP", 0);
    SW(P_BP_INVERT, "bp_invert", "BP INVERT", "BP Invert", 0);
    UNI(P_PF_F2LP, "pf_f2lp", "POST F2 LOW PASS", "Post F2 LP", 110);
    UNI(P_PF_PRE, "pf_pre", "DIRECT", "Direct", 0);
    CH(P_PF_SRC, "pf_src", "DIRECT SOURCE", "Direct Src", PSRC, PS_O1SINE);

    /*        delay  A   D1  D2L  D2   S   R1  R2L  R2 */
    env(P_E1_DELAY, 1, 0, 50, 0, 0, 0, 40, 0, 40);
    env(P_E2_DELAY, 2, 0, 62, 70, 70, 40, 50, 0, 50);
    env(P_E3_DELAY, 3, 0, 50, 127, 0, 127, 40, 0, 46);

    static const char *const LID[3][7] = { { "l1_shape", "l1_rate", "l1_sync", "l1_mode", "l1_amt", "l1_dst", "l1_delay" },
                                           { "l2_shape", "l2_rate", "l2_sync", "l2_mode", "l2_amt", "l2_dst", 0 },
                                           { "l3_shape", "l3_rate", "l3_sync", "l3_mode", "l3_amt", "l3_dst", 0 } };
    static const char *const LNM[3][7] = { { "LFO 1 SHAPE", "LFO 1 RATE", "LFO 1 SYNC", "LFO 1 TRIG", "LFO 1 AMOUNT", "LFO 1 TARGET", "LFO 1 DELAY" },
                                           { "LFO 2 SHAPE", "LFO 2 RATE", "LFO 2 SYNC", "LFO 2 TRIG", "LFO 2 AMOUNT", "LFO 2 TARGET", 0 },
                                           { "LFO 3 SHAPE", "LFO 3 RATE", "LFO 3 SYNC", "LFO 3 TRIG", "LFO 3 AMOUNT", "LFO 3 TARGET", 0 } };
    static const char *const LDS[3][7] = { { "LFO1 Shape", "LFO1 Rate", "LFO1 Sync", "LFO1 Trig", "LFO1 Amount", "LFO1 Target", "LFO1 Delay" },
                                           { "LFO2 Shape", "LFO2 Rate", "LFO2 Sync", "LFO2 Trig", "LFO2 Amount", "LFO2 Target", 0 },
                                           { "LFO3 Shape", "LFO3 Rate", "LFO3 Sync", "LFO3 Trig", "LFO3 Amount", "LFO3 Target", 0 } };
    const int LB[3] = { P_L1_SHAPE, P_L2_SHAPE, P_L3_SHAPE };
    const int LDEF[3] = { LT_PITCH, LT_PW, LT_FILTERS };
    const int LRATE[3] = { 70, 40, 30 };
    for (int l = 0; l < 3; l++) {
        set(LB[l] + 0, LID[l][0], LNM[l][0], LDS[l][0], PK_CHOICE, l == 2 ? 1.0f : 0.0f, LSHAPE, DR_NLFOSHAPE);
        set(LB[l] + 1, LID[l][1], LNM[l][1], LDS[l][1], PK_UNI, (float)LRATE[l] / 127.0f, 0, 0);
        set(LB[l] + 2, LID[l][2], LNM[l][2], LDS[l][2], PK_CHOICE, 0.0f, SYNCS, DR_NSYNC);
        set(LB[l] + 3, LID[l][3], LNM[l][3], LDS[l][3], PK_CHOICE, (float)LM_FREE, LMODE, 3);
        set(LB[l] + 4, LID[l][4], LNM[l][4], LDS[l][4], PK_BI, dr_from_bip(0), 0, 0);
        set(LB[l] + 5, LID[l][5], LNM[l][5], LDS[l][5], PK_CHOICE, (float)LDEF[l], LDST, NLT);
    }
    UNI(P_L1_DELAY, "l1_delay", "LFO 1 DELAY", "LFO1 Delay", 0);
    UNI(P_SH_RATE, "sh_rate", "S&H RATE", "S&H Rate", 80);
    CHN(P_SH_SYNC, "sh_sync", "S&H SYNC", "S&H Sync", SYNCS, DR_NSYNC, 0);
    UNI(P_SH_SMOOTH, "sh_smooth", "S&H SMOOTH", "S&H Smooth", 0);
    BI(P_SH_AMT, "sh_amt", "S&H AMOUNT", "S&H Amount", 0);
    CH(P_SH_DST, "sh_dst", "S&H TARGET", "S&H Target", LDST, LT_F1);

    UNI(P_LEVEL, "level", "VOICE LEVEL", "Voice Level", 96);
    BI(P_PAN, "pan", "VOICE PAN", "Voice Pan", 0);
    UNI(P_SPREAD, "spread", "VOICE SPREAD", "Voice Spread", 30);

    static char mid[DR_NSLOT][3][12], mnm[DR_NSLOT][3][24], mds[DR_NSLOT][3][20];
    for (int k = 0; k < DR_NSLOT; k++) {
        snprintf(mid[k][0], 12, "m%d_src", k + 1); snprintf(mnm[k][0], 24, "MOD %d SOURCE", k + 1); snprintf(mds[k][0], 20, "Mod%d Source", k + 1);
        snprintf(mid[k][1], 12, "m%d_dst", k + 1); snprintf(mnm[k][1], 24, "MOD %d DESTINATION", k + 1); snprintf(mds[k][1], 20, "Mod%d Dest", k + 1);
        snprintf(mid[k][2], 12, "m%d_amt", k + 1); snprintf(mnm[k][2], 24, "MOD %d AMOUNT", k + 1); snprintf(mds[k][2], 20, "Mod%d Amount", k + 1);
        set(P_M1_SRC + 3 * k, mid[k][0], mnm[k][0], mds[k][0], PK_CHOICE, 0.0f, MSRC, NMS);
        set(P_M1_DST + 3 * k, mid[k][1], mnm[k][1], mds[k][1], PK_CHOICE, 0.0f, MDST, NMD);
        set(P_M1_AMT + 3 * k, mid[k][2], mnm[k][2], mds[k][2], PK_BI, dr_from_bip(0), 0, 0);
    }

    SW(P_ARP_ON, "arp_on", "ARP ON", "Arp", 0);
    SW(P_ARP_HOLD, "arp_hold", "ARP HOLD", "Arp Hold", 0);
    CH(P_ARP_MODE, "arp_mode", "ARP MODE", "Arp Mode", AMODE, AM_UP);
    CH(P_ARP_RANGE, "arp_range", "ARP RANGE", "Arp Range", ARANGE, 0);
    CH(P_ARP_PATTERN, "arp_pattern", "ARP PATTERN", "Arp Pattern", APAT, 0);
    CH(P_ARP_DIV, "arp_div", "ARP DIVISION", "Arp Division", ADIV, AD_16);
    UNI(P_ARP_GATE, "arp_gate", "ARP GATE", "Arp Gate", 80);
    UNI(P_ARP_TEMPO, "arp_tempo", "CLOCK TEMPO", "Clock Tempo", 51);
    SW(P_ARP_SYNC, "arp_sync", "ARP HOST SYNC", "Arp Host Sync", 1);

    SW(P_FX_ON, "fx_on", "EFFECTS ON", "Effects", 1);
    CH(P_DST_TYPE, "dst_type", "DISTORTION TYPE", "Dist Type", DTYPE, DT_SOFT);
    UNI(P_DST_DRIVE, "dst_drive", "DISTORTION DRIVE", "Dist Drive", 40);
    UNI(P_DST_TONE, "dst_tone", "DISTORTION TONE", "Dist Tone", 80);
    UNI(P_DST_MIX, "dst_mix", "DISTORTION MIX", "Dist Mix", 0);
    UNI(P_DST_LEVEL, "dst_level", "DISTORTION LEVEL", "Dist Level", 90);
    UNI(P_PH_RATE, "ph_rate", "PHASER RATE", "Phaser Rate", 30);
    UNI(P_PH_DEPTH, "ph_depth", "PHASER DEPTH", "Phaser Depth", 80);
    BI(P_PH_FB, "ph_fb", "PHASER FEEDBACK", "Phaser Fdbk", 20);
    UNI(P_PH_MIX, "ph_mix", "PHASER MIX", "Phaser Mix", 0);
    CH(P_CH_MODE, "ch_mode", "CHORUS MODE", "Chorus Mode", CMODE, CM_CHORUS);
    UNI(P_CH_RATE, "ch_rate", "CHORUS RATE", "Chorus Rate", 30);
    UNI(P_CH_DEPTH, "ch_depth", "CHORUS DEPTH", "Chorus Depth", 60);
    BI(P_CH_FB, "ch_fb", "CHORUS FEEDBACK", "Chorus Fdbk", 0);
    UNI(P_CH_MIX, "ch_mix", "CHORUS MIX", "Chorus Mix", 0);
    UNI(P_DL_TIME, "dl_time", "DELAY TIME", "Delay Time", 50);
    CHN(P_DL_SYNC, "dl_sync", "DELAY SYNC", "Delay Sync", SYNCS, DR_NSYNC, 8);
    UNI(P_DL_FB, "dl_fb", "DELAY FEEDBACK", "Delay Fdbk", 50);
    CHN(P_DL_PING, "dl_ping", "DELAY MODE", "Delay Mode", SWTD_DL_MODE_NAMES, SWTD_DL_NMODE, 1);
    UNI(P_DL_MIX, "dl_mix", "DELAY MIX", "Delay Mix", 0);
    CHN(P_DL_RTIME, "dl_rtime", "DELAY RIGHT TIME", "Delay R Time", SWTD_DL_RATIO_NAMES, SWTD_DL_NRATIO, 0);
    SW(P_DL_MONO, "dl_mono", "DELAY MONO", "Delay Mono", 0);
    UNI(P_RV_SIZE, "rv_size", "REVERB SIZE", "Reverb Size", 70);
    UNI(P_RV_PRE, "rv_pre", "REVERB PREDELAY", "Reverb Pre", 20);
    UNI(P_RV_DARK, "rv_dark", "REVERB DARKNESS", "Reverb Dark", 50);
    UNI(P_RV_DAMP, "rv_damp", "REVERB DAMPING", "Reverb Damp", 50);
    UNI(P_RV_MIX, "rv_mix", "REVERB MIX", "Reverb Mix", 0);

    CH(P_VOICES, "voices", "VOICES", "Voices", VOICES, 1);
    BI(P_TUNE, "tune", "MASTER TUNE", "Master Tune", 0);
    UNI(P_VOLUME, "volume", "MASTER VOLUME", "Master Volume", 100);
    SW(P_MPE, "mpe", "MPE", "MPE", 0);
    CH(P_MPE_RANGE, "mpe_range", "MPE BEND RANGE", "MPE Bend Range", MPER, 2);
    UNI(P_RIBBON, "ribbon", "RIBBON", "Ribbon", 0);
    static const char *const tables[] = {
        "RESO 1", "RESO 2", "RESO 3", "RESO 4", "RESO 5", "RESO 6", "RESO 7", "RESO 8",
        "PULSE 1", "PULSE 2", "PULSE 3", "PULSE 4", "PULSE 5", "PULSE 6", "PULSE 7", "PULSE 8",
        "SYNC 1", "SYNC 2", "SYNC 3", "SYNC 4", "SYNC 5", "SYNC 6", "SYNC 7", "SYNC 8",
        "VOX 1", "VOX 2", "VOX 3", "VOX 4", "VOX 5", "VOX 6", "VOX 7", "VOX 8",
        "ORGAN 1", "ORGAN 2", "ORGAN 3", "ORGAN 4", "ORGAN 5", "ORGAN 6", "ORGAN 7", "ORGAN 8",
        "METAL 1", "METAL 2", "METAL 3", "METAL 4", "METAL 5", "METAL 6", "METAL 7", "METAL 8",
        "FM 1", "FM 2", "FM 3", "FM 4", "FM 5", "FM 6", "FM 7", "FM 8",
        "PD 1", "PD 2", "PD 3", "PD 4", "PD 5", "PD 6", "PD 7", "PD 8",
        "FOLD 1", "FOLD 2", "FOLD 3", "FOLD 4", "FOLD 5", "FOLD 6", "FOLD 7", "FOLD 8",
        "DIGITAL 1", "DIGITAL 2", "DIGITAL 3", "DIGITAL 4", "DIGITAL 5", "DIGITAL 6", "DIGITAL 7", "DIGITAL 8",
        "STACK 1", "STACK 2", "STACK 3", "STACK 4", "STACK 5", "STACK 6", "STACK 7", "STACK 8",
        "COMB 1", "COMB 2", "COMB 3", "COMB 4", "COMB 5", "COMB 6", "COMB 7", "COMB 8",
    };
    static const char *const modes[] = { "Wavetable", "Triangle", "Square", "Saw" };
    UNI(P_MX_O3, "mx_o3", "MIX OSC 3", "Mix Osc 3", 0);
    CH(P_O3_SEMI, "o3_semi", "OSC 3 COARSE TUNE", "Coarse", SEMIS, 24);
    set(P_O3_FINE, "o3_fine", "OSC 3 FINE TUNE", "Fine", PK_UNI, 0.5f, 0, 0);
    CH(P_O3_TABLE, "o3_table", "OSC 3 WAVETABLE", "Table", tables, 0);
    UNI(P_O3_POSITION, "o3_position", "OSC 3 WAVE POSITION", "Position", 0);
    CH(P_O3_MODE, "o3_mode", "OSC 3 WAVE MODE", "Wave Mode", modes, 0);
    built = 1;
}

const dr_param_t *dr_param_info(int p)
{
    build();
    return p >= 0 && p < DR_NPARAM ? &table[p] : 0;
}
float dr_param_max(int p)
{
    const dr_param_t *d = dr_param_info(p);
    if (!d) return 1.0f;
    return d->kind == PK_CHOICE ? (float)(d->count - 1) : 1.0f;
}
int dr_param_find(const char *id)
{
    build();
    for (int i = 0; i < DR_NPARAM; i++) if (strcmp(table[i].id, id) == 0) return i;
    return -1;
}

float dr_tempo_of(float v) { return 40.0f + 200.0f * v; }
float dr_lfo_rate_hz(float v) { return 0.05f * powf(600.0f, v); }
/* OFF (0) .. 30 s, half the travel about a second (longer is too long to set by hand) */
float dr_env_time(float v) { return v <= 0.0f ? 0.0f : 0.002f + 30.0f * v * v * v * v; }

static void time_text(float s, char *out, int len)
{
    if (s <= 0.0f) snprintf(out, (size_t)len, "Off");
    else if (s < 0.01f) snprintf(out, (size_t)len, "%.1f ms", s * 1000.0f);
    else if (s < 1.0f) snprintf(out, (size_t)len, "%d ms", (int)lrintf(s * 1000.0f));
    else snprintf(out, (size_t)len, "%.2f s", s);
}

static int is_env_time(int p, int *k)
{
    if (p < P_E1_DELAY || p > P_E3_DYN) return 0;
    *k = (p - P_E1_DELAY) % DR_ENVP;
    return *k == 0 || *k == 1 || *k == 2 || *k == 4 || *k == 6 || *k == 8;
}

void dr_value_text(int p, float v, char *out, int len)
{
    const dr_param_t *d = dr_param_info(p);
    if (!d) { snprintf(out, (size_t)len, "-"); return; }
    if (p == P_O3_FINE || p == P_O3_POSITION) {
        snprintf(out, (size_t)len, p == P_O3_FINE ? "%+.1f ct" : "%.2f",
                 p == P_O3_FINE ? (v - 0.5f) * 200.0f : v * 60.0f);
        return;
    }
    if (d->kind == PK_CHOICE || d->kind == PK_SWITCH) {
        int i = (int)lrintf(v);
        if (i < 0) i = 0;
        if (i >= d->count) i = d->count - 1;
        snprintf(out, (size_t)len, "%s", d->choice[i]);
        return;
    }
    int k;
    if (is_env_time(p, &k)) {
        float t = dr_env_time(v);
        /* attack and release 2: never quite zero (2 ms, as on the original) */
        if ((k == 1 || k == 8) && t < 0.002f) t = 0.002f;
        time_text(t, out, len);
        return;
    }
    switch (p) {
    case P_ARP_TEMPO: snprintf(out, (size_t)len, "%d BPM", (int)lrintf(dr_tempo_of(v))); return;
    case P_O1_CENTS: case P_O2_CENTS: snprintf(out, (size_t)len, "%+d cent", (int)lrintf(dr_bip(v) * 50.0f)); return;
    case P_O1_FINE: case P_O2_FINE: snprintf(out, (size_t)len, "%+.1f cent", dr_bip(v) * 10.0f); return;
    case P_TUNE: snprintf(out, (size_t)len, "%.1f Hz", 440.0 * pow(2.0, dr_bip(v) * 50.0 / 1200.0)); return;
    case P_L1_RATE: case P_L2_RATE: case P_L3_RATE: case P_SH_RATE: snprintf(out, (size_t)len, "%.2f Hz", dr_lfo_rate_hz(v)); return;
    case P_PORTA_TIME: time_text(0.001f + 4.0f * v * v, out, len); return;
    case P_L1_DELAY: time_text(5.0f * v * v, out, len); return;
    case P_DL_TIME: time_text(0.002f + 2.7f * v * v, out, len); return;
    case P_RV_SIZE: snprintf(out, (size_t)len, "%.1f s", 0.3f + 19.7f * v * v * v); return;
    case P_RV_PRE: time_text(1.0f * v * v, out, len); return;
    case P_DL_MIX: snprintf(out, (size_t)len, "%d %%", (int)lrintf(v * 50.0f)); return;
    case P_DST_MIX: case P_PH_MIX: case P_CH_MIX: case P_RV_MIX:
        snprintf(out, (size_t)len, "%d %%", (int)lrintf(v * 100.0f)); return;
    case P_PAN: {
        int b = dr_u127(v) - 64;
        if (b == 0) snprintf(out, (size_t)len, "Center");
        else snprintf(out, (size_t)len, b < 0 ? "L%d" : "R%d", b < 0 ? -b : b);
        return;
    }
    default: break;
    }
    /* the levels and the like: 0..100, as the original shows them */
    if (d->kind == PK_BI) { int b = (int)lrintf(dr_bip(v) * 100.0f); snprintf(out, (size_t)len, b == 0 ? "0" : "%+d", b); return; }
    snprintf(out, (size_t)len, "%d", (int)lrintf(v * 100.0f));
}
