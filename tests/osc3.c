/* SPDX-License-Identifier: MPL-2.0 */
#define _POSIX_C_SOURCE 200809L
/* Inspect phase and voice lifecycle as well as the public DSP output. */
#include "../dsp/dr.c"
#include <stdio.h>
#include <time.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } } while (0)

enum { SR = 48000, FRAMES = 48000, BLOCK = 64 };
static float left[FRAMES], right[FRAMES];

static dr_t *synth(void)
{
    dr_t *s = dr_new(SR);
    CHECK(s && s->wavetable);
    dr_param(s, P_FX_ON, 0);
    dr_param(s, P_MX_O1, 0);
    dr_param(s, P_MX_O2, 0);
    dr_param(s, P_MX_O3, 0.65f);
    dr_param(s, P_F_BYPASS, 1);
    dr_param(s, P_E3_A, 0);
    dr_param(s, P_E3_D1, 0);
    return s;
}

static double render(dr_t *s, int frames)
{
    double energy = 0;
    for (int p = 0; p < frames; p += BLOCK) {
        const int n = frames - p < BLOCK ? frames - p : BLOCK;
        dr_render(s, left + p, right + p, n);
    }
    for (int p = 0; p < frames; p++) {
        CHECK(isfinite(left[p]) && isfinite(right[p]));
        energy += (double)left[p] * left[p] + (double)right[p] * right[p];
    }
    return sqrt(energy / (2 * frames));
}

static int tuning(int coarse, float fine)
{
    dr_t *s = synth();
    dr_param(s, P_O3_MODE, 1);
    dr_param(s, P_O3_SEMI, (float)coarse);
    dr_param(s, P_O3_FINE, fine);
    dr_note_on(s, 69, 1);
    CHECK(render(s, 8192) > 0.001);
    CHECK(render(s, FRAMES) > 0.001);
    int edges = 0;
    for (int i = 1; i < FRAMES; i++) edges += left[i - 1] < 0 && left[i] >= 0;
    dr_free(s);
    return edges;
}

static void test_sources(void)
{
    double solo[3];
    for (int i = 0; i < 4; i++) {
        dr_t *s = synth();
        dr_param(s, P_MX_O1, i == 0 || i == 3 ? 0.2f : 0);
        dr_param(s, P_MX_O2, i == 1 || i == 3 ? 0.2f : 0);
        dr_param(s, P_MX_O3, i == 2 || i == 3 ? 0.2f : 0);
        dr_note_on(s, 60, 1);
        const double rms = render(s, 4096);
        CHECK(rms > 0.001);
        if (i < 3) solo[i] = rms;
        else for (int j = 0; j < 3; j++) CHECK(fabs(rms - solo[j]) > 0.0001);
        dr_free(s);
    }
    dr_t *s = synth();
    dr_note_on(s, 60, 1);
    CHECK(render(s, 4096) > 0.001);
    dr_param(s, P_MX_O3, 0);
    render(s, 1024);
    CHECK(render(s, 1024) == 0.0 && s->vo[0].osc3.periods[0] == NULL);
    const float phase = s->vo[0].osc3.phase;
    render(s, 63);
    CHECK(phase != s->vo[0].osc3.phase);
    dr_param(s, P_MX_O3, 0.5f);
    CHECK(render(s, 4096) > 0.001);
    dr_free(s);
    CHECK(abs(tuning(24, 0.5f) - 440) <= 1);
    CHECK(abs(tuning(36, 0.5f) - 880) <= 1);
    CHECK(abs(tuning(24, 0.75f) - 453) <= 1);
}

static void test_tables_and_routes(void)
{
    dr_t *s = synth();
    dr_note_on(s, 60, 1);
    for (int table = 0; table < 96; table++) {
        dr_param(s, P_O3_TABLE, (float)table);
        dr_param(s, P_O3_POSITION, 0.337f);
        CHECK(render(s, 1024) > 0.001 && s->vo[0].osc3_table == table);
    }
    for (int i = 0; i <= 63; i++) {
        dr_param(s, P_O3_POSITION, (float)i / 63);
        CHECK(render(s, 64) > 0.001);
    }
    CHECK(s->vo[0].osc3_position > 40.0f && s->vo[0].osc3_position < 60.0f);
    for (int mode = 1; mode <= 3; mode++) {
        dr_param(s, P_O3_MODE, (float)mode);
        CHECK(render(s, 1024) > 0.001);
        CHECK(s->vo[0].osc3_mode == mode && dr_get(s, P_O3_POSITION) == 1.0f);
    }
    dr_param(s, P_F_BYPASS, 0);
    dr_param(s, P_PF_F1LP, 0.5f);
    dr_param(s, P_PF_F2LP, 0.7f);
    for (int route = F2I_MIX; route <= F2I_OFF; route++) {
        dr_param(s, P_F2_INPUT, (float)route);
        CHECK(render(s, 4096) > 0.001);
    }
    dr_param(s, P_PF_F1LP, 0);
    dr_param(s, P_PF_F2LP, 0);
    dr_param(s, P_PF_SRC, PS_MIX);
    dr_param(s, P_PF_PRE, 0.5f);
    CHECK(render(s, 4096) > 0.001);
    dr_free(s);
}

static void test_voice_lifecycle(void)
{
    for (int setting = 0; setting < 3; setting++) {
        dr_t *s = synth();
        const int count = 8 << setting;
        dr_param(s, P_VOICES, (float)setting);
        for (int i = 0; i < count; i++) dr_note_on(s, 40 + i, 0.7f);
        CHECK(render(s, 63) > 0 && dr_active(s) == count);
        CHECK(s->vo[0].osc3.phase > 0.0f);
        dr_note_on(s, 90, 0.7f);
        CHECK(dr_active(s) == count && s->vo[0].note == 90 && s->vo[0].osc3.phase == 0);
        CHECK(s->vo[0].osc3.periods[0] == NULL);
        CHECK(render(s, 1024) > 0.001);
        dr_free(s);
    }
    dr_t *s = synth();
    dr_param(s, P_KBD_MODE, KM_MONO);
    dr_param(s, P_PORTA_ON, 1);
    dr_note_on(s, 48, 1);
    render(s, 1024);
    const float phase = s->vo[0].osc3.phase;
    dr_note_on(s, 72, 1);
    CHECK(s->vo[0].osc3.phase == phase);
    render(s, 64);
    CHECK(s->vo[0].pitch > 48 && s->vo[0].pitch < 72);
    dr_free(s);
}

static void write_raw(const char *folder, const char *name)
{
    char path[4096];
    const int size = snprintf(path, sizeof path, "%s/%s.raw", folder, name);
    CHECK(size >= 0 && (size_t)size < sizeof path);
    FILE *file = fopen(path, "wb");
    CHECK(file);
    for (int i = 0; i < FRAMES; i++) {
        const float pair[] = { left[i], right[i] };
        CHECK(fwrite(pair, sizeof(float), 2, file) == 2);
    }
    CHECK(fclose(file) == 0);
}

static void listen(const char *folder)
{
    const char *names[] = { "osc3-scan", "osc3-triangle", "osc3-square", "osc3-saw", "three-oscillators" };
    for (int track = 0; track < 5; track++) {
        dr_t *s = synth();
        if (track < 4) dr_param(s, P_O3_MODE, (float)track);
        else {
            dr_param(s, P_MX_O1, 0.45f);
            dr_param(s, P_MX_O2, 0.35f);
        }
        dr_param(s, P_O3_TABLE, 59);
        dr_note_on(s, 52, 0.8f);
        for (int pos = 0; pos < FRAMES; pos += BLOCK) {
            if (track == 0 || track == 4) dr_param(s, P_O3_POSITION, (float)pos / FRAMES);
            if (pos == 36096) dr_note_off(s, 52);
            dr_render(s, left + pos, right + pos, BLOCK);
        }
        write_raw(folder, names[track]);
        dr_free(s);
    }
}

static double seconds(void)
{
    struct timespec time;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &time) == 0);
    return (double)time.tv_sec + (double)time.tv_nsec * 1e-9;
}

static void benchmark(void)
{
    for (int setting = 0; setting < 3; setting++) {
        const int count = 8 << setting;
        for (int active = 0; active <= 1; active++) {
            dr_t *s = synth();
            dr_param(s, P_VOICES, (float)setting);
            dr_param(s, P_MX_O1, 0.3f);
            dr_param(s, P_MX_O2, 0.3f);
            dr_param(s, P_MX_O3, active ? 0.5f : 0);
            dr_param(s, P_F_BYPASS, 0);
            for (int i = 0; i < count; i++) dr_note_on(s, 40 + i, 0.7f);
            render(s, 2048);
            const double start = seconds();
            for (int i = 0; i < 7500; i++) {
                dr_param(s, P_O3_POSITION, (float)(i % 1024) / 1024);
                dr_render(s, left, right, BLOCK);
            }
            printf("%d Voices, OSC3 %s: %.2f%% Echtzeitbudget\n",
                   count, active ? "aktiv" : "stumm", (seconds() - start) * 10);
            dr_free(s);
        }
    }
}

int main(int argc, char **argv)
{
    test_sources();
    test_tables_and_routes();
    test_voice_lifecycle();
    benchmark();
    if (argc == 2) listen(argv[1]);
    puts("OSC3-Integrationstests bestanden");
    return 0;
}
