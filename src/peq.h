/* Internal Q2 types and filter declarations, trimmed for standalone DSE.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef DSE_PEQ_INTERNAL_H
#define DSE_PEQ_INTERNAL_H
#include "dse.h"
#ifdef __wasm__
/* Only this subset of libc is linked. No WASI host calls are needed. */
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
int strcmp(const char *, const char *);
double strtod(const char *, char **);
double sin(double), cos(double), pow(double, double), log(double);
#else
#include <string.h>
#include <stdlib.h>
#include <math.h>
#endif

#define N_(en) en
#define PEQ_BANDS 30 /* 10 per side plus 10 shared, as L/R APO files use */
#define PEQ_CHANNELS 8
#define PEQ_FILE_LIMIT 16384
#define PEQ_LINE_LIMIT 512
typedef struct {
    int enabled, type;
    double frequency, gain, q;
} peq_band;
typedef struct {
    int count, bypass;
    double preamp;
    peq_band bands[PEQ_BANDS];
    double balance;
    unsigned char automatic, room, width_mode, dynamics;
    unsigned char output_gain, width, crossfeed, surround;
} peq_preset;
typedef struct {
    unsigned line;
    const char *reason;
} peq_error;
typedef struct {
    double b0, b1, b2, a1, a2;
} peq_coeff;
typedef struct {
    peq_coeff c[PEQ_BANDS];
    double z[PEQ_CHANNELS][PEQ_BANDS][2], gain[PEQ_CHANNELS];
    int bypass, used, only[PEQ_BANDS]; /* used: bands past it are identity with zero memory; only: 0
                                          every channel, else channel only-1 */
} peq_engine;
typedef struct {
    peq_engine current, next, pending;
    int rate, channels, ramp, ramp_length, waiting, fade_input;
} peq_dsp;

void peq_default(peq_preset *p);
int peq_valid(const peq_preset *p);
int peq_parse(const char *text, unsigned size, peq_preset *out, peq_error *error);
int peq_number(const char *s, double *out);
int peq_compile(const peq_preset *p, int rate, peq_engine *out); /* the saved preamp, Auto or not */
void peq_response(const peq_engine *e, int rate, double f, double *l, double *r);
/* Auto's preamp at rate, dB: what the player plays */
double peq_auto(const peq_preset *p, int rate);
void peq_process(peq_dsp *d, float *audio, unsigned frames);
/* The headphone effect in bits 0..2, width ID plus one in 3..7 (zero at 100%, 31 for Auto),
 * Smart widening in bit 8 and Dynamics in 9..10. Only an active room sets
 * the room ID in 11..13 and the Spectral Contrast range in 14..15.
 * Auto alone uses bits 16..20 for its bias. Zero keeps the original word. */
enum { SPECTRAL_OFF, SPECTRAL_FULL, SPECTRAL_PRESENCE, SPECTRAL_MODES };
enum {
    FEED_SURROUND = 4,
    WIDTH_SHIFT = 3,
    WIDTH_MASK = 31,
    WIDTH_AUTO = WIDTH_MASK,
    WIDTH_SMART = 1 << 8,
    DYNAMICS_SHIFT = 9,
    DYNAMICS_AUTO = 3,
    DYNAMICS_LEVELS,
    ROOM_SHIFT = 11,
    ROOM_MASK = 7,
    CONTRAST_SHIFT = 14,
    CONTRAST_MASK = 3,
    BIAS_SHIFT = 16,
    BIAS_MAX = 10,
    BIAS_STEPS = 2 * BIAS_MAX + 1,
    /* Keep DSEXROOM, backup slots and the player word in step. IDs 0–2
     * belong to retired rooms and must never be reused. */
    ROOM_SPATIAL = 3,
    ROOM_STUDIO,
    ROOM_DIRECT,
    ROOM_LIMIT
};
/* 1..10 add points at half scale, 11..20 subtract them. */
static inline int bias_points(int id) { return id > BIAS_MAX ? BIAS_MAX - id : id; }
static inline unsigned room_id(unsigned word) {
    unsigned id = (word >> ROOM_SHIFT) & ROOM_MASK;
    unsigned contrast = (word >> CONTRAST_SHIFT) & CONTRAST_MASK, bias = word >> BIAS_SHIFT;
    if (bias && (bias >= BIAS_STEPS || !(word & WIDTH_SMART) ||
                 ((word >> WIDTH_SHIFT) & WIDTH_MASK) != WIDTH_AUTO))
        return ROOM_LIMIT;
    if (contrast && (id < ROOM_SPATIAL || contrast >= SPECTRAL_MODES)) return ROOM_LIMIT;
    return id;
}
enum { WIDTH_NORMAL = 5, WIDTH_STEPS = 21, SURROUND_ON = 1, SURROUND_PAUSED = 2 };
enum { SMART_OFF, SMART_ON, SMART_AUTO, SMART_MODES };
static inline int width_step(int id) { return id < 11 ? 2 * id : 2 * (id - 11) + 1; }
static inline int width_id(int step) { return step / 2 + (step % 2 ? 11 : 0); }
static inline int width_percent(int id) { return 50 + 5 * width_step(id); }
/* Wait through at least half a 20 Hz cycle before releasing a sample peak.
 * Remember the next crest too, so a quieter sustained note can take over
 * without the gain bouncing at a zero crossing. Rooms use a longer hold. */
typedef struct {
    float goal, recent;
    int hold;
} peak_window;
static inline float window_peak(peak_window *p, float top, int duration, int frames) {
    if (top > p->recent) p->recent = top;
    if (top >= p->goal || p->hold <= 0) {
        p->goal = p->recent;
        p->recent = 0;
        p->hold = duration;
    } else
        p->hold -= frames;
    return p->goal;
}

/* One gain for all channels. Catch a sample overload immediately and release
 * over 100 ms. Ease any remaining cut out by the last frame of a mix. A peak near
 * a float's end would take 9 s to let go, and an infinite one never would. */
static inline float peak_gain(float *held, float top, float release, unsigned left, float crest) {
    if (!(top < 1e6f)) {
        /* Bound the release history only. If the required gain itself
         * would be subnormal, silence this frame to avoid a trap. */
        *held = 1e6f - 1;
        float target = 1.0f - 0x1p-23f;
        return top <= target * 0x1p126f ? target / top : 0;
    }
    float over = top > 1 ? top - 1 : 0;
    if (!over && !*held) return 1;
    float next = over >= *held ? over : over + (*held - over) * release;
    if (next > over && left) {
        float end = *held - *held / left;
        if (end < next) next = end > over ? end : over;
    }
    /* Follow a falling mix at its usual speed, but never release below
     * the cut the recent bass peaks still need. */
    if (crest - 1 > next) next = crest - 1;
    *held = next > 1e-7f ? next : 0;
    return *held ? (1.0f - 0x1p-23f) / (1 + *held) : 1;
}

/* Crossfeed's filter (crossfeed.c): bs2b's two one-poles a channel, the coefficients sliding to the
 * level asked. */
typedef struct {
    int rate, to, ramp, on; /* the rate (0: never run); the level asked; frames left in a slide;
                               running */
    double c[5], to_c[5], from_c[5]; /* a0lo, b1lo, a0hi, a1hi, b1hi, including gain */
    double lo[2], hi[2], prev[2]; /* the low-pass and high boost per channel, and the last input */
    float peak, release, mix, from; /* linked peak, release and current and initial wet mix */
    peak_window peaks;
} xfeed_dsp;
void xfeed_reset(xfeed_dsp *d, int rate);
/* A headphone effect returns the number of frames it processed. The last effect
 * on each frame applies one linked gain. Crossfeed under a room mix gets a null
 * output so the gain is applied only after the two paths meet. */
typedef struct {
    float *dry;      /* input peaks still allowed through as Smart Width slides to or from Off */
    int smart, left; /* target on, frames until Off */
    float cut;       /* 1 - the gain of a software volume after the filter, 0 without one */
} stereo_output;
unsigned xfeed_run(xfeed_dsp *d, float *audio, unsigned frames, int want, stereo_output *out);
static inline void stereo_limit(xfeed_dsp *d, stereo_output *out, float *a, float dry, float bypass,
                                int left, float ceiling, float preview) {
    if (out->dry)
        dry = *out->dry++;
    else if (out->smart)
        dry = 0;
    if (out->left) {
        if (left && out->left > left) left = out->left;
        --out->left;
    }
    float x = __builtin_fabsf(a[0]), y = __builtin_fabsf(a[1]), top = x > y ? x : y;
    if (preview > top) top = preview;
    if (top <= ceiling && !d->peak) return;
    float scale = (1 - out->cut) / ceiling; /* account for the volume after the filter */
    top *= scale, dry *= scale;
    /* Fade an overload already on the dry input. Catch any added by the effects at once. */
    if (dry > 1 && bypass > 0 && __builtin_isfinite(dry)) top /= 1 + (dry - 1) * bypass;
    if (out->smart) left = 0;
    float crest = 0;
    if (ceiling == 1 && !left && top < 1e6f) {
        if (!d->peak) d->peaks = (peak_window){ 0 };
        crest = window_peak(&d->peaks, top, d->rate / 40, 1);
    } else
        d->peaks = (peak_window){ 0 };
    float gain = peak_gain(&d->peak, top, d->release, left, crest);
    a[0] *= gain, a[1] *= gain;
}
/* The stereo stage after the EQ and Swap L/R. Only a running Realistic Surround owns a
 * convolution buffer. Move it with the filter state across a gapless join. */
typedef struct {
    int choice, left;
    float mix, to, step;
} stereo_ramp;
typedef struct {
    float share, average;
} width_meter;
typedef struct {
    float peak, mean, recent, drop;
} dynamics_meter;
typedef struct {
    float bass, band;
} stereo_filter;
typedef struct {
    stereo_ramp smart, dynamics;
    stereo_filter shelf, mid, side;
    width_meter meter;
    dynamics_meter crest;
    float auto_lift; /* share of live Auto in the Dynamics slide */
    float mid_power, side_power;
    float ll, rr, lr; /* running stereo power outside the rooms */
    float spread, want_spread, gap;
    float auto_width, auto_spread, auto_want;
    float edge, want_edge, edge_mix;
    /* 5 ms each, at most 1920 frames at 384 kHz. */
    unsigned short measured, silent;
    peak_window peaks[2];
    float reserve[2]; /* independent peak protection for plain and Smart Width */
    float peak, body; /* Dynamics' linked envelopes */
    float hit, wide;  /* highest peaks of this attack before and after Smart Width */
    int wait;         /* frames left before their fast release */
} stereo_history;
typedef struct {
    xfeed_dsp feed;
    struct surround *room;
    struct surround *incoming;
    struct surround *prepared[3];
    int selection, request;
    unsigned contrast;
    int hold, dip;           /* room change: frames to release, depth in frames */
    unsigned pending_frames; /* settle the current room before switching again */
    int started, unavailable, load_failed;
    stereo_ramp fallback;     /* room attenuation when the renderer is unavailable */
    stereo_ramp width, cross; /* cut from this channel and signed mix from the other */
    int shared_width;         /* plain width applies to both the room and dry input */
    stereo_history history;
    float shelf, norm, detector, detector_norm;
    float follow, cut; /* cut: stereo_output's */
} stereo_dsp;
static inline int room_rate(int rate) {
    while (rate > 48000 && !(rate & 1)) rate /= 2;
    return rate == 44100 || rate == 48000 ? rate : 0;
}
/* A positive request identifies both the native PCM rate and the room. */
static inline int room_key(int rate, int id) {
    return rate * ROOM_LIMIT + (id < ROOM_SPATIAL ? ROOM_STUDIO : id);
}

double decibels(double power);
int peq_prepare(const peq_preset *p, int rate, peq_engine *e);
void peq_publish(peq_dsp *d, const peq_engine *prepared);
unsigned room_bytes(int key);
struct surround *room_prepare(int key, void *memory, const dse_asset *files);
unsigned room_current(const stereo_dsp *d);
unsigned room_latency(const struct surround *s, int rate);
static inline void room_cancel(stereo_dsp *d) { d->request = 0; }
static inline void room_retire(struct surround *s) { (void)s; } /* context-owned */
int room_controls(stereo_dsp *d, int on, float width, int automatic, int dynamics);
unsigned room_delay(const stereo_dsp *d, unsigned *tail);
/* Count through the last sample at or above half a 16-bit step in either ear. */
static inline unsigned room_audible(const float *a, unsigned frames) {
    while (frames && __builtin_fabsf(a[2 * frames - 2]) < 0x1p-16f &&
           __builtin_fabsf(a[2 * frames - 1]) < 0x1p-16f)
        --frames;
    return frames;
}
static inline int ramp_on(const stereo_ramp *r) { return r->choice || r->left; }
void stereo_reset(stereo_dsp *d, int rate);
void mono_run(stereo_dsp *d, float *a, unsigned frames, int setting);
void stereo_run(stereo_dsp *d, float *a, unsigned frames, int setting);
void width_run(stereo_dsp *d, float *a, unsigned frames);
void stereo_shape(stereo_dsp *d, float *a, unsigned frames, const stereo_output *out);
unsigned surround_run(stereo_dsp *d, float *a, unsigned frames, int level, stereo_output *out);
enum { MIX_BATCH = 32, MIX_AHEAD = 4 * MIX_BATCH };
static const float x_ceiling = .89125094f; /* -1 dBTP for a room and its crossfaded output */

int dse_check_asset(const dse_asset *file, unsigned index);
#endif
