/* SPDX-License-Identifier: GPL-3.0-only
 * Standalone DSE. Per-stream storage, validated control packets and a
 * frame-addressed wrapper around the original Q2 Pod stereo and PEQ stages. */
#include "peq.h"

enum { STREAM = 0x44534531, PROGRAM = 0x44535031 };
typedef struct {
    uint32_t magic, rate, word;
    float gain;
    double preamp;
    peq_engine filter;
} program;
typedef struct {
    uint64_t frame;
    program p;
} event;

struct dse_context {
    uint32_t magic, rate, limit, head, count, finished, remaining, offset;
    uint64_t frame, effective;
    struct surround *rooms[3];
    float *drain;
    stereo_dsp stereo;
    peq_dsp eq;
    program active;
    event events[DSE_EVENTS];
};

_Static_assert(sizeof(program) <= sizeof(dse_program), "program size");
_Static_assert(sizeof(float) == 4 && sizeof(double) == 8, "requires IEEE binary32 and binary64");

const char *dse_version(void) {
    return DSE_VERSION;
}

const char *dse_error(dse_result code) {
    static const char *const reasons[] = {"OK",
                                          "Invalid argument",
                                          "Unsupported processing rate",
                                          "Stereo PCM required",
                                          "Block exceeds the configured limit",
                                          "Storage too small or misaligned",
                                          "A room file is missing, corrupt or out of order",
                                          "Invalid sound settings",
                                          "Invalid equalizer text",
                                          "Event is in the past",
                                          "Events must be in frame order",
                                          "Event queue is full",
                                          "Stream has ended",
                                          "ABI version mismatch"};
    return code <= 0 && code >= DSE_ABI_ERROR ? reasons[-code] : "Unknown error";
}

static int valid_rate(uint32_t rate) {
    return rate >= 44100 && rate <= 384000 && room_rate((int)rate) != 0;
}
static int valid_mode(uint32_t mode) {
    return mode == DSE_BYPASS || (mode >= ROOM_SPATIAL && mode <= ROOM_DIRECT);
}
static int valid(const dse_context *c) {
    return c && c->magic == STREAM;
}

dse_result dse_defaults(dse_settings *s, uint32_t mode) {
    if (!s) return DSE_ARGUMENT;
    if (!valid_mode(mode)) return DSE_SETTINGS;
    *s = (dse_settings){
        .abi = DSE_ABI,
        .mode = mode,
        .smart_width = mode ? DSE_WIDTH_AUTO : DSE_WIDTH_OFF,
        .width_percent = !mode                 ? 100
                         : mode == DSE_SPATIAL ? 130
                                               : 115,
        .dynamics = mode == DSE_SPATIAL || mode == DSE_DIRECT ? DSE_DYN_AUTO : DSE_DYN_OFF,
        .contrast = mode == DSE_SPATIAL || mode == DSE_DIRECT ? DSE_FULL_RANGE : DSE_CONTRAST_OFF,
        .downstream_gain = 1,
        .eq = {.abi = DSE_ABI, .enabled = 1}};
    return DSE_OK;
}

dse_result dse_parse(const char *text, uint32_t bytes, dse_eq *out, dse_parse_error *error) {
    if (!text || !out) return DSE_ARGUMENT;
    peq_preset p;
    peq_error why = {0};
    if (!peq_parse(text, bytes, &p, &why)) {
        if (error) *error = (dse_parse_error){why.line, why.reason};
        return DSE_TEXT;
    }
    dse_eq eq = {.abi = DSE_ABI,
                 .enabled = 1,
                 .count = p.count,
                 .automatic = p.automatic == 1,
                 .preamp_db = p.preamp,
                 .balance_db = p.balance};
    for (int i = 0; i < p.count; ++i) {
        const peq_band *b = p.bands + i;
        eq.bands[i] = (dse_band){b->enabled, b->type, b->frequency, b->gain, b->q};
    }
    *out = eq;
    if (error) *error = (dse_parse_error){0};
    return DSE_OK;
}

static int preset(const dse_eq *eq, peq_preset *p) {
    if (eq->abi != DSE_ABI || eq->count > DSE_BANDS || eq->enabled > 1 || eq->automatic > 1)
        return 0;
    *p = (peq_preset){.count = eq->count,
                      .preamp = eq->preamp_db,
                      .balance = eq->balance_db,
                      .automatic = eq->automatic ? 1 : 2};
    for (uint32_t i = 0; i < eq->count; ++i) {
        const dse_band *b = eq->bands + i;
        if (b->channels > DSE_RIGHT || b->type > DSE_HIGH_SHELF) return 0;
        p->bands[i] = (peq_band){b->channels, b->type, b->hz, b->db, b->q};
    }
    return peq_valid(p);
}

dse_result dse_response(const dse_eq *eq, uint32_t rate, const double *hz, double *pairs,
                        uint32_t count, double *suggested) {
    if (!eq || (count && (!hz || !pairs)) || count > 65536) return DSE_ARGUMENT;
    if (!valid_rate(rate)) return DSE_RATE;
    peq_preset p;
    peq_engine e;
    if (!preset(eq, &p) || !peq_compile(&p, rate, &e)) return DSE_SETTINGS;
    for (uint32_t i = 0; i < count; ++i)
        if (!(hz[i] >= 0 && hz[i] <= rate * .5)) return DSE_ARGUMENT;
    for (uint32_t i = 0; i < count; ++i) {
        double l, r;
        peq_response(&e, rate, hz[i], &l, &r);
        pairs[2 * i] = decibels(l);
        pairs[2 * i + 1] = decibels(r);
    }
    if (suggested) *suggested = peq_auto(&p, rate);
    return DSE_OK;
}

/* Q2 crossfeed_sync's selector. The web comparison switch is downstream. */
static unsigned control_word(const dse_settings *s) {
    unsigned word = s->mode
                        ? FEED_SURROUND | (s->mode << ROOM_SHIFT) | (s->contrast << CONTRAST_SHIFT)
                        : s->crossfeed;
    if (s->smart_width == DSE_WIDTH_AUTO)
        word |= (WIDTH_AUTO << WIDTH_SHIFT) | WIDTH_SMART;
    else {
        int id = width_id((s->width_percent - 50) / 5);
        if (id != WIDTH_NORMAL) word |= (id + 1) << WIDTH_SHIFT;
        if (s->width_percent > 100 && s->smart_width) word |= WIDTH_SMART;
    }
    return word | (s->dynamics << DYNAMICS_SHIFT);
}

dse_result dse_compile(const dse_settings *s, uint32_t rate, dse_program *out) {
    if (!s || !out) return DSE_ARGUMENT;
    if (s->abi != DSE_ABI || s->eq.abi != DSE_ABI) return DSE_ABI_ERROR;
    if (!valid_rate(rate)) return DSE_RATE;
    if (!valid_mode(s->mode) || s->smart_width > DSE_WIDTH_AUTO || s->width_percent < 50 ||
        s->width_percent > 150 || s->width_percent % 5 || s->dynamics > DSE_DYN_AUTO ||
        s->contrast > DSE_PRESENCE || (!s->mode && s->contrast) || s->crossfeed > 3 ||
        (s->mode && s->crossfeed) || !(s->downstream_gain >= 0 && s->downstream_gain <= 1) ||
        s->eq.preamp_db > 0)
        return DSE_SETTINGS;
    peq_preset p;
    if (!preset(&s->eq, &p)) return DSE_SETTINGS;
    program a = {.magic = PROGRAM,
                 .rate = rate,
                 .word = control_word(s),
                 .gain = s->downstream_gain,
                 .preamp = p.preamp};
    if (s->eq.automatic) a.preamp = peq_auto(&p, rate);
    /* Band bypass still has a preamp, with the very same Auto calculation. */
    if (!s->eq.enabled) p.balance = 0;
    if (!peq_prepare(&p, rate, &a.filter)) return DSE_SETTINGS;
    if (!s->eq.enabled) {
        a.filter.used = 0;
        for (int i = 0; i < PEQ_BANDS; ++i) {
            a.filter.c[i] = (peq_coeff){.b0 = 1};
            a.filter.only[i] = 0;
        }
    }
    a.filter.bypass = !a.filter.used && a.filter.gain[0] == 1 && a.filter.gain[1] == 1;
    memset(out, 0, sizeof *out);
    memcpy(out, &a, sizeof a);
    return DSE_OK;
}

static dse_result unpack(program *p, const dse_program *packet, uint32_t rate) {
    if (!packet) return DSE_ARGUMENT;
    memcpy(p, packet, sizeof *p);
    if (p->magic != PROGRAM || p->rate != rate || !valid_mode(room_id(p->word)) ||
        (unsigned)p->filter.used > PEQ_BANDS || !(p->gain >= 0 && p->gain <= 1))
        return DSE_SETTINGS;
    return DSE_OK;
}

dse_result dse_query(uint32_t rate, uint32_t channels, uint32_t maximum, dse_requirements *out) {
    if (!out) return DSE_ARGUMENT;
    if (!valid_rate(rate)) return DSE_RATE;
    if (channels != 2) return DSE_CHANNELS;
    if (!maximum || maximum > DSE_MAX_BLOCK) return DSE_BLOCK;
    unsigned tail = rate / 4;
    unsigned bytes = (sizeof(dse_context) + 15) & ~15u;
    for (int id = ROOM_SPATIAL; id < ROOM_LIMIT; ++id)
        bytes += room_bytes(room_key(rate, id));
    *out = (dse_requirements){DSE_ABI, (bytes + 8 * tail + 15) & ~15u, 16, tail};
    return DSE_OK;
}

static void start(dse_context *c, uint64_t frame, const program *p) {
    c->frame = c->effective = frame;
    c->head = c->count = c->finished = c->remaining = c->offset = 0;
    c->active = *p;
    memset(&c->eq, 0, sizeof c->eq);
    c->eq.rate = c->rate;
    c->eq.channels = 2;
    c->eq.ramp_length = c->rate / 50;
    c->eq.current = p->filter;
    stereo_reset(&c->stereo, c->rate);
    c->stereo.cut = 1 - p->gain;
    memcpy(c->stereo.prepared, c->rooms, sizeof c->rooms);
    unsigned id = room_id(p->word);
    if (id) c->stereo.room = c->rooms[id - ROOM_SPATIAL];
}

dse_result dse_init(void *storage, size_t bytes, uint32_t rate, uint32_t channels, uint32_t maximum,
                    const dse_asset assets[DSE_ASSETS], const dse_program *initial,
                    dse_context **out) {
    if (!out || !assets) return DSE_ARGUMENT;
    dse_requirements need;
    dse_result result = dse_query(rate, channels, maximum, &need);
    if (result) return result;
    if (!storage || bytes < need.bytes || (uintptr_t)storage % need.alignment) return DSE_MEMORY;
    program p;
    result = unpack(&p, initial, rate);
    if (result) return result;
    for (unsigned i = 0; i < DSE_ASSETS; ++i)
        if (!dse_check_asset(&assets[i], i)) return DSE_ASSET;
    dse_context *c = memset(storage, 0, need.bytes);
    c->rate = rate;
    c->limit = maximum;
    char *next = (char *)storage + ((sizeof *c + 15) & ~15u);
    for (int i = 0; i < 3; ++i) {
        int key = room_key(rate, ROOM_SPATIAL + i);
        c->rooms[i] = room_prepare(key, next, i < 2 ? assets + 2 * i : NULL);
        if (!c->rooms[i]) return DSE_ASSET;
        next += room_bytes(key);
    }
    c->drain = (float *)next;
    c->magic = STREAM;
    start(c, 0, &p);
    *out = c;
    return DSE_OK;
}

dse_result dse_reset(dse_context *c, uint64_t frame, const dse_program *packet) {
    if (!valid(c)) return DSE_ARGUMENT;
    program p;
    dse_result r = unpack(&p, packet, c->rate);
    if (!r) start(c, frame, &p);
    return r;
}

dse_result dse_join(dse_context *c) {
    if (!valid(c)) return DSE_ARGUMENT;
    return c->finished ? DSE_FINISHED : DSE_OK;
}

dse_result dse_schedule(dse_context *c, uint64_t frame, const dse_program *packet) {
    if (!valid(c)) return DSE_ARGUMENT;
    if (c->finished) return DSE_FINISHED;
    if (frame < c->frame) return DSE_LATE;
    unsigned i = c->count;
    if (i) {
        uint64_t last = c->events[(c->head + i - 1) % DSE_EVENTS].frame;
        if (last > frame) return DSE_ORDER;
        if (last == frame) --i;
    }
    if (i == DSE_EVENTS) return DSE_FULL;
    program p;
    dse_result r = unpack(&p, packet, c->rate);
    if (r) return r;
    c->events[(c->head + i) % DSE_EVENTS] = (event){frame, p};
    c->count = i + 1;
    return DSE_OK;
}

dse_result dse_status(const dse_context *c, dse_info *out) {
    if (!valid(c) || !out) return DSE_ARGUMENT;
    const stereo_dsp *d = &c->stereo;
    unsigned tail, delay = room_delay(d, &tail);
    *out = (dse_info){.abi = DSE_ABI,
                      .rate = c->rate,
                      .mode = room_current(d),
                      .target = room_id(c->active.word),
                      .latency = room_latency(d->room, c->rate),
                      .tail_bound = c->finished  ? c->remaining
                                    : d->started ? delay + tail
                                                 : 0,
                      .events = c->count,
                      .eq_ramp = c->eq.ramp + c->eq.waiting * c->eq.ramp_length,
                      .transitioning = d->incoming || d->request || d->hold || d->dip,
                      .finished = c->finished,
                      .frame = c->frame,
                      .effective_frame = c->effective,
                      .preamp_db = c->active.preamp};
    return DSE_OK;
}

static void apply(dse_context *c, const program *p) {
    if (!c->stereo.started) {
        /* Several edits can precede the very first sample. Preserve later events. */
        c->eq.current = p->filter;
        unsigned id = room_id(p->word);
        c->stereo.room = id ? c->rooms[id - ROOM_SPATIAL] : NULL;
    } else if (memcmp(&p->filter, &c->active.filter, sizeof p->filter)) {
        peq_publish(&c->eq, &p->filter);
    }
    c->active = *p;
    c->effective = c->frame;
    c->stereo.cut = 1 - p->gain;
}

static void render(dse_context *c, float *a, unsigned n, float *tap) {
    peq_process(&c->eq, a, n);
    if (tap) memcpy(tap, a, 8 * n);
    stereo_run(&c->stereo, a, n, c->active.word);
}

dse_result dse_process(dse_context *c, float *a, uint32_t n, float *tap) {
    if (!valid(c) || (n && !a)) return DSE_ARGUMENT;
    if (c->finished) return DSE_FINISHED;
    if (n > c->limit || UINT64_MAX - c->frame < n) return DSE_BLOCK;
    if (tap && n) {
        uintptr_t x = (uintptr_t)tap, y = (uintptr_t)a;
        if ((x > y ? x - y : y - x) < 8 * n) return DSE_ARGUMENT;
    }
    /* Protect the power trackers from non-audio inputs, even with EQ bypassed. */
    for (unsigned i = 0; i < 2 * n; ++i)
        if (!(__builtin_fabsf(a[i]) < 1e6f)) a[i] = 0;
    while (n) {
        unsigned run = n;
        if (c->count) {
            const event *e = c->events + c->head;
            uint64_t left = e->frame - c->frame;
            if (!left) {
                apply(c, &e->p);
                c->head = (c->head + 1) % DSE_EVENTS;
                --c->count;
                continue;
            }
            if (left < run) run = (unsigned)left;
        }
        render(c, a, run, tap);
        a += 2 * run;
        if (tap) tap += 2 * run;
        c->frame += run;
        n -= run;
    }
    return DSE_OK;
}

/* Q2 finish_reflections, using reserved storage so the last audible reflection
 * determines the length even when the caller drains one frame at a time. */
static void finish(dse_context *c) {
    c->finished = 1;
    c->count = 0;
    if (!c->stereo.started || !c->stereo.room) return;
    unsigned tail, direct = room_delay(&c->stereo, &tail);
    unsigned frames = direct + tail;
    float *a = c->drain;
    memset(a, 0, 8 * frames);
    render(c, a, frames, NULL);
    unsigned end = direct + room_audible(a + 2 * direct, tail);
    if (end > direct) {
        unsigned fade = c->rate / 250;
        end = end + fade < frames ? end + fade : frames;
        if (fade > end - direct) fade = end - direct;
        for (unsigned i = 0; i < fade; ++i) {
            float gain = (float)i / fade;
            a[2 * (end - i) - 2] *= gain;
            a[2 * (end - i) - 1] *= gain;
        }
    }
    c->remaining = end;
}

dse_result dse_drain(dse_context *c, float *pcm, uint32_t capacity, uint32_t *written) {
    if (!valid(c) || !written || (capacity && !pcm)) return DSE_ARGUMENT;
    if (capacity > c->limit) return DSE_BLOCK;
    *written = 0;
    if (!capacity) return DSE_OK;
    if (!c->finished) finish(c);
    unsigned n = capacity < c->remaining ? capacity : c->remaining;
    if (n) memcpy(pcm, c->drain + 2 * c->offset, 8 * n);
    c->remaining -= n;
    c->offset += n;
    *written = n;
    return DSE_OK;
}

void dse_dispose(dse_context *c) {
    if (valid(c)) c->magic = 0;
}
