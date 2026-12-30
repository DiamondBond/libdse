/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from Q2 Pod's final linked sample peak protection (peq_player.c).
 * The room's own 8x limiter has already run. No second DSE or PEQ pass. */
#include "comparison.h"
#include "peq.h"

void comparison_start(comparison *s, unsigned rate, unsigned latency, int enabled, int match) {
    *s = (comparison){.rate = rate,
                      .latency = latency,
                      .enabled = !!enabled,
                      .match = !!match,
                      .mix = !!enabled,
                      .dry = 1,
                      .wet = 1,
                      .target_dry = 1,
                      .target_wet = 1};
}

void comparison_set(comparison *s, int enabled, int match, int remeasure) {
    s->enabled = !!enabled;
    if (s->match != !!match || remeasure) {
        s->match = !!match;
        s->samples = s->held = 0;
        s->dry_energy = s->wet_energy = 0;
        s->target_dry = s->target_wet = 1;
        /* Ignore old path history, the room refill, the PEQ slide and the 80 ms return. */
        if (remeasure) s->seen = 0;
    }
}

static float slide(float value, float target, float step) {
    if (value + step < target) return value + step;
    if (value - step > target) return value - step;
    return target;
}

static void measure(comparison *s, float l, float r, float x, float y) {
    double dry = (double)l * l + (double)r * r, wet = (double)x * x + (double)y * y;
    if (dry < 2e-8 && wet < 2e-8) return;
    s->dry_energy += dry;
    s->wet_energy += wet;
    if (++s->samples < s->rate) return;
    if (s->dry_energy > 0 && s->wet_energy > 0) {
        if (s->dry_energy > s->wet_energy)
            s->target_dry = __builtin_sqrt(s->wet_energy / s->dry_energy);
        else
            s->target_wet = __builtin_sqrt(s->dry_energy / s->wet_energy);
        s->held = 1;
    } else {
        s->samples = 0;
        s->dry_energy = s->wet_energy = 0;
    }
}

void comparison_run(comparison *s, float *wet, const float *tap, unsigned frames) {
    if (!s->rate || !s->latency || s->latency > COMPARE_DELAY) return;
    float step = 100.f / s->rate;
    float release = 1 - 10.f / s->rate;
    peak_window window = {s->goal, s->recent, s->hold};
    for (unsigned i = 0; i < frames; ++i, wet += 2, tap += 2) {
        float *pair = s->history + 2 * s->cursor;
        float l = pair[0], r = pair[1];
        pair[0] = tap[0];
        pair[1] = tap[1];
        if (++s->cursor == s->latency) s->cursor = 0;
        if (s->seen < s->rate / 5)
            ++s->seen;
        else if (s->match && !s->held)
            measure(s, l, r, wet[0], wet[1]);
        s->mix = slide(s->mix, s->enabled, step);
        s->wet = slide(s->wet, s->target_wet, step * .5f);
        s->dry = slide(s->dry, s->target_dry, step * .5f);
        if (s->mix == 0) {
            wet[0] = l * s->dry;
            wet[1] = r * s->dry;
        } else if (s->mix < 1 || s->wet != 1) {
            float a = s->mix * s->wet, b = (1 - s->mix) * s->dry;
            wet[0] = a * wet[0] + b * l;
            wet[1] = a * wet[1] + b * r;
        }
        float x = __builtin_fabsf(wet[0]), y = __builtin_fabsf(wet[1]), top = x > y ? x : y;
        if (top <= 1 && !s->over) continue;
        float crest = window_peak(&window, top, s->rate / 40, 1);
        float gain = peak_gain(&s->over, top, release, 0, crest);
        wet[0] *= gain;
        wet[1] *= gain;
    }
    s->goal = window.goal;
    s->recent = window.recent;
    s->hold = window.hold;
}
