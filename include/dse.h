/* Diamond Sound Engine • portable stereo interface. SPDX-License-Identifier: GPL-3.0-only */
#ifndef LIBDSE_H
#define LIBDSE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DSE_VERSION "0.1.0-dev.1"
#define DSE_ABI 1u
#define DSE_BANDS 30u
#define DSE_MAX_BLOCK 16384u
#define DSE_EVENTS 16u
#define DSE_TEXT_LIMIT 16384u
#define DSE_ASSETS 4u
#define DSE_FRONT_BYTES 8248u
#define DSE_ROOM_BYTES 163896u

typedef int32_t dse_result;
enum {
    DSE_OK = 0,
    DSE_ARGUMENT = -1,
    DSE_RATE = -2,
    DSE_CHANNELS = -3,
    DSE_BLOCK = -4,
    DSE_MEMORY = -5,
    DSE_ASSET = -6,
    DSE_SETTINGS = -7,
    DSE_TEXT = -8,
    DSE_LATE = -9,
    DSE_ORDER = -10,
    DSE_FULL = -11,
    DSE_FINISHED = -12,
    DSE_ABI_ERROR = -13
};
enum { DSE_BYPASS = 0, DSE_SPATIAL = 3, DSE_STUDIO = 4, DSE_DIRECT = 5 };
enum { DSE_WIDTH_OFF, DSE_WIDTH_ON, DSE_WIDTH_AUTO };
enum { DSE_DYN_OFF, DSE_DYN_LOW, DSE_DYN_HIGH, DSE_DYN_AUTO };
enum { DSE_CONTRAST_OFF, DSE_FULL_RANGE, DSE_PRESENCE };
enum { DSE_PEAK, DSE_LOW_SHELF, DSE_HIGH_SHELF };
enum { DSE_DISABLED, DSE_BOTH, DSE_LEFT, DSE_RIGHT };
enum { DSE_MANUAL, DSE_AUTO };

typedef struct dse_context dse_context;
typedef struct {
    const void *data;
    uint32_t bytes;
} dse_asset;
typedef struct {
    uint32_t abi, bytes, alignment, tail_capacity;
} dse_requirements;
typedef struct {
    uint32_t channels, type;
    double hz, db, q;
} dse_band;
typedef struct {
    uint32_t abi, count, enabled, automatic;
    double preamp_db, balance_db;
    dse_band bands[DSE_BANDS];
} dse_eq;
typedef struct {
    uint32_t abi, mode, smart_width, width_percent, dynamics, contrast, crossfeed;
    float downstream_gain;
    dse_eq eq;
} dse_settings;
typedef struct {
    uint32_t line;
    const char *reason; /* static, never needs to be freed */
} dse_parse_error;
/* Opaque value prepared on a control thread. May be copied within the same build.
 * Pass only unmodified successful dse_compile results to the stream functions. */
typedef struct {
    uint64_t opaque[768];
} dse_program;
typedef struct {
    uint32_t abi, rate, mode, target, latency, tail_bound, events, eq_ramp, transitioning, finished;
    uint64_t frame, effective_frame;
    double preamp_db;
} dse_info;

const char *dse_version(void);
const char *dse_error(dse_result code);
dse_result dse_defaults(dse_settings *out, uint32_t mode);
/* Parsing is atomic. A positive imported preamp is for review only. */
dse_result dse_parse(const char *text, uint32_t bytes, dse_eq *out, dse_parse_error *error);
/* Optional output pairs are interleaved left/right dB, excluding trim and balance.
 * Auto is calculated with the bands enabled, irrespective of the bypass switch. */
dse_result dse_response(const dse_eq *eq, uint32_t rate, const double *hz, double *pairs_db,
                        uint32_t count, double *suggested_db);
dse_result dse_compile(const dse_settings *settings, uint32_t rate, dse_program *out);
dse_result dse_query(uint32_t rate, uint32_t channels, uint32_t max_block, dse_requirements *out);
/* Supply Spatial front, Spatial reflections, Studio front, Studio reflections.
 * They are borrowed for init only. Keep storage aligned, exclusive and stationary
 * until dispose. Prepare replacements in a second arena, never over a live stream. */
dse_result dse_init(void *storage, size_t bytes, uint32_t rate, uint32_t channels,
                    uint32_t max_block, const dse_asset assets[DSE_ASSETS],
                    const dse_program *initial, dse_context **out);

/* One caller at a time per context. Ordered absolute frames, last at a frame wins.
 * The program is copied. Reset drops queued edits and all histories. */
dse_result dse_schedule(dse_context *ctx, uint64_t frame, const dse_program *program);
dse_result dse_reset(dse_context *ctx, uint64_t frame, const dse_program *program);
dse_result dse_join(dse_context *ctx);
dse_result dse_status(const dse_context *ctx, dse_info *out);
/* Each nonempty buffer holds 2*frames floats. The optional tap must be disjoint. */
dse_result dse_process(dse_context *ctx, float *pcm, uint32_t frames, float *post_eq);
/* Offline exact finish. First nonempty call computes the bounded Q2 tail in full.
 * Read until *written == 0. Reset before processing another stream. */
dse_result dse_drain(dse_context *ctx, float *pcm, uint32_t capacity, uint32_t *written);
void dse_dispose(dse_context *ctx);

#ifdef __cplusplus
}
#endif
#endif
