/* SPDX-License-Identifier: GPL-3.0-only
 * Example stereo host for the two web rates. This runs after libdse.
 * Both paths are always warm. The host volume follows this stage. */
#ifndef DSE_COMPARISON_H
#define DSE_COMPARISON_H
#include <stdint.h>

enum { COMPARE_DELAY = 1428 };
typedef struct {
    float history[2 * COMPARE_DELAY];
    uint32_t rate, latency, cursor, seen, samples;
    int enabled, match, held;
    float mix, dry, wet, target_dry, target_wet;
    double dry_energy, wet_energy;
    float over, goal, recent;
    int hold;
} comparison;

void comparison_start(comparison *s, unsigned rate, unsigned latency, int enabled, int match);
void comparison_set(comparison *s, int enabled, int match, int remeasure);
void comparison_run(comparison *s, float *wet, const float *tap, unsigned frames);
#endif
