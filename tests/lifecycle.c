/* SPDX-License-Identifier: GPL-3.0-only */
#include "comparison.h"
#include "rooms.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <pthread.h>
#include <string.h>

enum { RATE = 48000, BLOCK = 4096 };
static dse_program spatial, studio, direct, flat, cut;
static float noise[2 * BLOCK];

static dse_program compile(unsigned mode, double db) {
    dse_settings s;
    dse_program p;
    assert(!dse_defaults(&s, mode));
    s.eq.preamp_db = db;
    assert(!dse_compile(&s, RATE, &p));
    return p;
}

static dse_info status(dse_context *c) {
    dse_info info;
    assert(!dse_status(c, &info));
    return info;
}

static void bad_arguments(void) {
    dse_requirements need;
    assert(dse_query(RATE, 2, 1, NULL) == DSE_ARGUMENT);
    assert(dse_query(RATE, 1, 1, &need) == DSE_CHANNELS);
    assert(dse_query(RATE, 6, 1, &need) == DSE_CHANNELS);
    assert(dse_query(0, 2, 128, &need) == DSE_RATE);
    assert(dse_query(32000, 2, 128, &need) == DSE_RATE);
    assert(dse_query(768000, 2, 128, &need) == DSE_RATE);
    assert(dse_query(UINT32_MAX, 2, 128, &need) == DSE_RATE);
    assert(dse_query(RATE, 2, 0, &need) == DSE_BLOCK);
    assert(dse_query(RATE, 2, DSE_MAX_BLOCK + 1, &need) == DSE_BLOCK);
    assert(dse_query(RATE, 2, 128, &need) == DSE_OK);
    unsigned char *arena = aligned_alloc(need.alignment, need.bytes + 32);
    assert(arena);
    memset(arena, 0xa5, need.bytes + 32);
    dse_context *ctx = NULL;
    dse_asset bad[4] = {0};
    assert(dse_init(NULL, need.bytes, RATE, 2, 128, bad, &spatial, &ctx) == DSE_MEMORY);
    assert(dse_init(arena, need.bytes - 1, RATE, 2, 128, bad, &spatial, &ctx) == DSE_MEMORY);
    assert(dse_init(arena + 1, need.bytes, RATE, 2, 128, bad, &spatial, &ctx) == DSE_MEMORY);
    assert(dse_init(arena, need.bytes, RATE, 2, 128, bad, &spatial, &ctx) == DSE_ASSET);
    for (unsigned i = 0; i < need.bytes + 32; ++i)
        assert(arena[i] == 0xa5);
    free(arena);
    dse_settings s;
    dse_program p = spatial;
    assert(dse_defaults(&s, 1) == DSE_SETTINGS);
    assert(!dse_defaults(&s, DSE_SPATIAL));
    assert(s.smart_width == DSE_WIDTH_AUTO && s.width_percent == 130 &&
           s.dynamics == DSE_DYN_AUTO && s.contrast == DSE_FULL_RANGE);
    s.eq.preamp_db = 1;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    s.eq.preamp_db = -60;
    s.width_percent = 79;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    s.width_percent = 80;
    s.downstream_gain = NAN;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    s.downstream_gain = .5f;
    s.abi = DSE_ABI + 1;
    assert(dse_compile(&s, RATE, &p) == DSE_ABI_ERROR);
    assert(!memcmp(&p, &spatial, sizeof p));
    assert(!strcmp(dse_version(), DSE_VERSION));
    assert(dse_error(INT32_MIN));
    assert(dse_process(NULL, NULL, 0, NULL) == DSE_ARGUMENT);
    dse_dispose(NULL);
}

static void validation(dse_context *c) {
    dse_settings s;
    dse_program p;
    assert(!dse_defaults(&s, DSE_SPATIAL));
    assert(!dse_compile(&s, 44100, &p));
    assert(dse_schedule(c, 0, &p) == DSE_SETTINGS);
    assert(dse_reset(c, 0, &p) == DSE_SETTINGS);
    assert(!dse_process(c, NULL, 0, NULL));
    assert(!dse_join(c));
    assert(status(c).frame == 0);
    assert(dse_process(c, NULL, 1, NULL) == DSE_ARGUMENT);
    float a[10] = {1, 2, NAN, -INFINITY, FLT_MAX, 1e10f, 0, 0, 9, 10};
    assert(dse_process(c, a, BLOCK + 1, NULL) == DSE_BLOCK);
    assert(dse_process(c, a, 4, a + 3) == DSE_ARGUMENT);
    assert(!dse_reset(c, 0, &flat));
    assert(!dse_process(c, a, 4, NULL));
    assert(a[0] == 1 && a[1] == 2 && a[2] == 0 && a[3] == 0 && a[4] == 0 && a[5] == 0 && a[8] == 9);
    assert(!dse_reset(c, UINT64_MAX - 1, &flat));
    assert(dse_process(c, a, 2, NULL) == DSE_BLOCK);
    assert(!dse_reset(c, 0, &spatial));
    unsigned n;
    assert(!dse_drain(c, a, 4, &n) && !n);
    assert(!dse_drain(c, a, 4, &n) && !n);
    assert(dse_join(c) == DSE_FINISHED && dse_schedule(c, 1, &spatial) == DSE_FINISHED);
    assert(dse_process(c, a, 1, NULL) == DSE_FINISHED);
    assert(!dse_reset(c, 0, &spatial));
}

static void presets(void) {
    dse_parse_error why;
    dse_eq eq;
    const char *good =
        "\xef\xbb\xbfPreamp: -10 dB\nChannel: L\nFilter 2: ON PK Fc 1e3 Hz Gain 6 dB Q 1,4\n";
    assert(!dse_parse(good, strlen(good), &eq, &why));
    assert(eq.count == 1 && eq.bands[0].channels == DSE_LEFT && eq.bands[0].q == 1.4 &&
           eq.preamp_db == -10);
    double f[] = {0, 1000, 24000}, pairs[6], suggest;
    assert(!dse_response(&eq, RATE, f, pairs, 3, &suggest));
    assert(fabs(pairs[2] - 6) < 1e-9 && fabs(pairs[3]) < 1e-12 && fabs(suggest + 6) < 1e-8);
    dse_eq copy = eq;
    const char *bad = "Preamp: 0 dB\nGraphicEQ: 20 1\n";
    assert(dse_parse(bad, strlen(bad), &eq, &why) == DSE_TEXT && why.line == 2);
    assert(!memcmp(&copy, &eq, sizeof eq));
    assert(dse_parse("a\0", 2, &eq, &why) == DSE_TEXT && why.line == 1);
    assert(dse_parse("", UINT32_MAX, &eq, &why) == DSE_TEXT);
    assert(!dse_parse("Preamp: 1 dB", 12, &eq, &why) && eq.preamp_db == 1);
    dse_settings s;
    dse_defaults(&s, DSE_BYPASS);
    s.eq = eq;
    dse_program p;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    s.eq = copy;
    s.eq.count = DSE_BANDS;
    for (unsigned i = 1; i < DSE_BANDS; i++)
        s.eq.bands[i] = s.eq.bands[0];
    assert(!dse_response(&s.eq, RATE, NULL, NULL, 0, &suggest) && fabs(suggest + 60) < 1e-8);
    assert(!dse_compile(&s, RATE, &p));
    ++s.eq.count;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    s.eq = copy;
    s.eq.bands[0].hz = NAN;
    assert(dse_compile(&s, RATE, &p) == DSE_SETTINGS);
    f[2] = INFINITY;
    assert(dse_response(&copy, RATE, f, pairs, 3, NULL) == DSE_ARGUMENT);
}

static void events(dse_context *c) {
    float a[2 * BLOCK], tap[2 * BLOCK];
    assert(!dse_reset(c, 90, &flat));
    assert(dse_schedule(c, 89, &studio) == DSE_LATE);
    assert(!dse_schedule(c, 100, &studio));
    assert(!dse_schedule(c, 100, &cut));
    assert(status(c).events == 1);
    assert(dse_schedule(c, 99, &spatial) == DSE_ORDER);
    for (unsigned i = 0; i < 2 * BLOCK; ++i)
        a[i] = 1;
    assert(!dse_process(c, a, 10, tap));
    assert(a[19] == 1 && status(c).events == 1);
    assert(!dse_process(c, a, 11, tap));
    assert(a[0] < 1 && a[0] > .999 && a[21] < a[0]);
    assert(status(c).effective_frame == 100 && status(c).eq_ramp == 949);
    assert(!dse_schedule(c, 111, &flat));
    assert(!dse_schedule(c, 123, &cut));
    assert(!dse_process(c, a, BLOCK, tap));
    assert(!memcmp(a, tap, sizeof a));
    assert(a[2 * BLOCK - 1] == (float)pow(10, -12. / 20));
    assert(!status(c).events && !status(c).eq_ramp);
    assert(!dse_reset(c, 0, &flat));
    for (unsigned i = 0; i < DSE_EVENTS; ++i)
        assert(!dse_schedule(c, 2 * i, &cut));
    assert(!dse_schedule(c, 2 * (DSE_EVENTS - 1), &studio));
    assert(dse_schedule(c, 1000, &studio) == DSE_FULL);
    assert(!dse_reset(c, 25, &cut));
    assert(!status(c).events);
    a[0] = 1;
    a[1] = -1;
    assert(!dse_process(c, a, 1, tap));
    assert(tap[0] == (float)pow(10, -12. / 20) && tap[1] == -tap[0]);
    assert(!dse_schedule(c, 26, &spatial));
    for (int j = 0; j < 6; ++j) {
        memcpy(a, noise, sizeof a);
        assert(!dse_process(c, a, BLOCK, tap));
    }
    assert(status(c).mode == 3 && !status(c).transitioning);
    assert(!dse_schedule(c, status(c).frame, &studio));
    for (int j = 0; j < 15; ++j) {
        if (j == 1 || j == 3 || j == 4)
            assert(!dse_schedule(c, status(c).frame, j == 3 ? &direct : &spatial));
        memcpy(a, noise, sizeof a);
        assert(!dse_process(c, a, BLOCK, tap));
        assert(!memcmp(tap, noise, sizeof tap));
        for (unsigned i = 0; i < 2 * BLOCK; ++i)
            assert(isfinite(a[i]) && fabs(a[i]) <= 1);
    }
    assert(status(c).mode == 3 && !status(c).transitioning);
}

static void join_reset(dse_context *c) {
    float a[2 * BLOCK], b[2 * BLOCK];
    assert(!dse_reset(c, 0, &spatial));
    memcpy(a, noise, sizeof a);
    assert(!dse_process(c, a, BLOCK, NULL));
    for (int k = 0; k < 6; k++) {
        assert(!dse_reset(c, 0, &spatial));
        memcpy(b, noise, sizeof b);
        unsigned split = k * 503 + 1;
        assert(!dse_process(c, b, split, NULL));
        assert(!dse_join(c));
        assert(!dse_process(c, b + 2 * split, BLOCK - split, NULL));
        assert(!memcmp(a, b, sizeof a));
        assert(status(c).latency == 1428);
        unsigned bound = status(c).tail_bound, count = 0, n;
        do {
            assert(!dse_drain(c, b, k + 39, &n));
            count += n;
        } while (n);
        assert(count >= 1428 && count <= bound && !status(c).tail_bound);
    }
}

static void mix(void) {
    comparison cmp;
    comparison_start(&cmp, RATE, 1428, 0, 0);
    float wet[2 * BLOCK] = {0}, tap[2 * BLOCK] = {0};
    tap[0] = .21f;
    tap[1] = -.32f;
    comparison_run(&cmp, wet, tap, BLOCK);
    for (unsigned i = 0; i < 2 * BLOCK; ++i)
        assert(wet[i] == (i == 2856 ? .21f : i == 2857 ? -.32f : 0));
    comparison_set(&cmp, 1, 1, 1);
    for (int n = 0; n < 20; ++n) {
        for (int i = 0; i < 2 * BLOCK; ++i) {
            wet[i] = .125f;
            tap[i] = .5f;
        }
        comparison_run(&cmp, wet, tap, BLOCK);
    }
    assert(cmp.held && cmp.wet == 1 && cmp.target_dry == .25f && cmp.dry == .25f);
    comparison_set(&cmp, 0, 1, 0);
    comparison_run(&cmp, wet, tap, BLOCK);
    for (int i = 0; i < 2 * BLOCK; ++i)
        assert(fabsf(wet[i] - .125f) < 2e-7f);
    comparison_set(&cmp, 1, 0, 0);
    for (int i = 0; i < 2 * BLOCK; ++i)
        wet[i] = tap[i] = 1000;
    comparison_run(&cmp, wet, tap, BLOCK);
    for (int i = 0; i < 2 * BLOCK; ++i)
        assert(wet[i] >= 0 && wet[i] <= 1);
}

struct task {
    dse_program *p;
    float audio[2 * BLOCK];
};
static void *parallel(void *opaque) {
    struct task *job = opaque;
    dse_context *c = open_stream("assets/rooms", RATE, BLOCK, job->p);
    assert(c);
    for (int n = 0; n < 10; ++n) {
        memcpy(job->audio, noise, sizeof noise);
        assert(!dse_process(c, job->audio, BLOCK, NULL));
    }
    close_stream(c);
    return NULL;
}

int main(void) {
    spatial = compile(DSE_SPATIAL, 0);
    studio = compile(DSE_STUDIO, 0);
    direct = compile(DSE_DIRECT, 0);
    flat = compile(DSE_BYPASS, 0);
    cut = compile(DSE_BYPASS, -12);
    for (unsigned i = 0; i < 2 * BLOCK; ++i)
        noise[i] = (i * 2137 % 32767 - 16383.) / 50000.;
    bad_arguments();
    presets();
    dse_context *c = open_stream("assets/rooms", RATE, BLOCK, &spatial);
    assert(c);
    validation(c);
    events(c);
    join_reset(c);
    mix();
    close_stream(c);
    struct task tasks[] = {{&spatial, {0}}, {&studio, {0}}, {&spatial, {0}}};
    pthread_t threads[3];
    for (int i = 0; i < 3; ++i)
        assert(!pthread_create(&threads[i], NULL, parallel, tasks + i));
    for (int i = 0; i < 3; ++i)
        assert(!pthread_join(threads[i], NULL));
    assert(memcmp(tasks[0].audio, tasks[1].audio, sizeof noise));
    assert(!memcmp(tasks[0].audio, tasks[2].audio, sizeof noise));
    puts("Lifecycle, validation, PEQ, handover, comparison and concurrent streams passed.");
}
