/* SPDX-License-Identifier: GPL-3.0-only
 * Memory offsets and value conversion for one instance per stream.
 * The exact same module prepares an arena off the audio thread. The worklet
 * receives it at the same offsets, including all internal Wasm pointers. */
#include "comparison.h"
#include "dse.h"
#include "peq.h"

#define EXPORT(name) __attribute__((export_name(#name)))
enum { POINTS = 384, CONFIG = 12 + 5 * DSE_BANDS, BLOCK = DSE_MAX_BLOCK };
typedef struct {
    unsigned char files[2 * (DSE_FRONT_BYTES + DSE_ROOM_BYTES)];
    char text[DSE_TEXT_LIMIT];
    dse_parse_error error;
    double config[CONFIG], hz[POINTS], curves[2 * POINTS];
    float audio[2 * BLOCK], tap[2 * BLOCK];
} scratch;
typedef struct {
    dse_context *context;
    dse_program program;
    comparison mixer;
    uint32_t size, rate;
} session;
extern unsigned char __heap_base;
static scratch *work(void) {
    return (scratch *)(void *)&__heap_base;
}
static void *align16(void *p) {
    return (void *)(((uintptr_t)p + 15) & ~(uintptr_t)15);
}
EXPORT(state) session *state(void) {
    return align16(work() + 1);
}
EXPORT(stateSize) unsigned state_size(void) {
    return state()->size;
}
EXPORT(packet) dse_program *packet(void) {
    return &state()->program;
}
EXPORT(packetSize) unsigned packet_size(void) {
    return sizeof(dse_program);
}
EXPORT(config) double *config(void) {
    return work()->config;
}
EXPORT(hz) double *hz(void) {
    return work()->hz;
}
EXPORT(curves) double *curves(void) {
    return work()->curves;
}
EXPORT(audio) float *audio(void) {
    return work()->audio;
}
EXPORT(tap) float *tap(void) {
    return work()->tap;
}
EXPORT(text) char *text(void) {
    return work()->text;
}
EXPORT(errorLine) unsigned error_line(void) {
    return work()->error.line;
}
EXPORT(errorReason) const char *error_reason(void) {
    return work()->error.reason;
}
EXPORT(error) const char *error(int code) {
    return dse_error(code);
}
EXPORT(version) const char *version(void) {
    return dse_version();
}
EXPORT(asset) void *asset(unsigned i) {
    if (i >= 4) return NULL;
    return work()->files + (i / 2) * (DSE_FRONT_BYTES + DSE_ROOM_BYTES) + (i % 2) * DSE_FRONT_BYTES;
}

static int read_settings(dse_settings *s) {
    const double *v = config();
    for (int i = 0; i < 10; ++i) {
        if (i == 6) continue;
        if (!(v[i] >= 0 && v[i] <= 1000) || (unsigned)v[i] != v[i]) return DSE_SETTINGS;
    }
    if (dse_defaults(s, v[0])) return DSE_SETTINGS;
    s->smart_width = v[1];
    s->width_percent = v[2];
    s->dynamics = v[3];
    s->contrast = v[4];
    s->crossfeed = v[5];
    s->downstream_gain = v[6];
    dse_eq *eq = &s->eq;
    eq->enabled = v[7];
    eq->automatic = v[8];
    eq->count = v[9];
    eq->preamp_db = v[10];
    eq->balance_db = v[11];
    if (eq->count > DSE_BANDS) return DSE_SETTINGS;
    v += 12;
    for (unsigned i = 0; i < eq->count; ++i, v += 5) {
        if (!(v[0] >= 0 && v[0] <= 3 && v[1] >= 0 && v[1] <= 2) || (unsigned)v[0] != v[0] ||
            (unsigned)v[1] != v[1])
            return DSE_SETTINGS;
        eq->bands[i] = (dse_band){v[0], v[1], v[2], v[3], v[4]};
    }
    return 0;
}

EXPORT(parse) int parse(unsigned bytes) {
    dse_eq eq;
    int rc = dse_parse(text(), bytes, &eq, &work()->error);
    if (rc) return rc;
    double *v = config();
    v[7] = eq.enabled;
    v[8] = eq.automatic;
    v[9] = eq.count;
    v[10] = eq.preamp_db;
    v[11] = eq.balance_db;
    v += 12;
    for (unsigned i = 0; i < eq.count; ++i, v += 5) {
        const dse_band *b = eq.bands + i;
        v[0] = b->channels;
        v[1] = b->type;
        v[2] = b->hz;
        v[3] = b->db;
        v[4] = b->q;
    }
    return 0;
}

EXPORT(response) int response(unsigned rate, unsigned count) {
    dse_settings s;
    int rc = read_settings(&s);
    if (rc) return rc;
    if (count > POINTS) return DSE_ARGUMENT;
    return dse_response(&s.eq, rate, hz(), curves(), count, config() + 10);
}

EXPORT(compile) int compile(unsigned rate) {
    dse_settings s;
    int rc = read_settings(&s);
    return rc ? rc : dse_compile(&s, rate, packet());
}

EXPORT(init) int init(unsigned rate, int enabled, int match) {
    int rc = compile(rate);
    if (rc) return rc;
    dse_requirements need;
    rc = dse_query(rate, 2, BLOCK, &need);
    if (rc) return rc;
    session *s = state();
    void *storage = align16(s + 1);
    if ((uintptr_t)storage + need.bytes > __builtin_wasm_memory_size(0) * 65536u) return DSE_MEMORY;
    dse_asset files[4];
    for (unsigned i = 0; i < 4; ++i)
        files[i] = (dse_asset){asset(i), i % 2 ? DSE_ROOM_BYTES : DSE_FRONT_BYTES};
    rc = dse_init(storage, need.bytes, rate, 2, BLOCK, files, packet(), &s->context);
    if (rc) return rc;
    s->size = (uintptr_t)storage - (uintptr_t)s + need.bytes;
    s->rate = rate;
    dse_info info;
    dse_status(s->context, &info);
    comparison_start(&s->mixer, rate, info.latency, enabled, match);
    return 0;
}

EXPORT(apply) int apply(int reset) {
    session *s = state();
    dse_info info;
    int rc = dse_status(s->context, &info);
    if (rc) return rc;
    if (!reset) {
        rc = dse_schedule(s->context, info.frame, packet());
        if (!rc) comparison_set(&s->mixer, s->mixer.enabled, s->mixer.match, 1);
        return rc;
    }
    rc = dse_reset(s->context, 0, packet());
    if (rc) return rc;
    dse_status(s->context, &info);
    comparison_start(&s->mixer, s->rate, info.latency, s->mixer.enabled, s->mixer.match);
    return 0;
}
EXPORT(compare) void compare(int enabled, int match) {
    comparison_set(&state()->mixer, enabled, match, 0);
}
EXPORT(render) int render(unsigned n) {
    return dse_process(state()->context, audio(), n, tap());
}
EXPORT(mix) int mix(unsigned n) {
    if (n > BLOCK || state()->mixer.latency > COMPARE_DELAY || !state()->mixer.latency)
        return DSE_ARGUMENT;
    comparison_run(&state()->mixer, audio(), tap(), n);
    return 0;
}
EXPORT(drain) int drain(unsigned n) {
    unsigned written;
    int rc = dse_drain(state()->context, audio(), n, &written);
    return rc ? rc : (int)written;
}
EXPORT(status) double status(unsigned field) {
    session *s = state();
    dse_info info;
    if (dse_status(s->context, &info)) return -1;
    switch (field) {
    case 0:
        return info.frame;
    case 1:
        return info.mode;
    case 2:
        return info.latency;
    case 3:
        return info.tail_bound;
    case 4:
        return info.eq_ramp;
    case 5:
        return info.transitioning;
    case 6:
        return info.preamp_db;
    case 7:
        return s->mixer.held;
    case 8:
        return s->mixer.target_wet;
    case 9:
        return s->mixer.target_dry;
    case 10:
        return info.effective_frame;
    default:
        return -1;
    }
}
EXPORT(dispose) void dispose(void) {
    dse_dispose(state()->context);
}
