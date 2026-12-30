/* Host-only convenience for the examples and tests. SPDX-License-Identifier: GPL-3.0-only */
#ifndef EXAMPLE_ROOMS_H
#define EXAMPLE_ROOMS_H
#include "dse.h"
#include <stdio.h>
#include <stdlib.h>

/* The library never opens files. Each file is read to its exact expected size. */
static inline dse_context *open_stream(const char *dir, uint32_t rate, uint32_t block,
                                       const dse_program *initial) {
    static const char *const names[] = {"spatial-48000.wav", "spatial-room-48000.wav",
                                        "studio-48000.wav", "studio-room-48000.wav"};
    dse_requirements need;
    if (dse_query(rate, 2, block, &need)) return NULL;
    dse_asset files[DSE_ASSETS] = {0};
    dse_context *ctx = NULL;
    void *storage = aligned_alloc(need.alignment, need.bytes);
    if (!storage) return NULL;
    for (unsigned i = 0; i < DSE_ASSETS; ++i) {
        char path[4096];
        int n = snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (n < 0 || (size_t)n >= sizeof path) goto done;
        FILE *f = fopen(path, "rb");
        if (!f) goto done;
        size_t size = i % 2 ? DSE_ROOM_BYTES : DSE_FRONT_BYTES;
        void *data = malloc(size);
        files[i] = (dse_asset){data, size};
        int ok = data && fread(data, 1, size, f) == size && fgetc(f) == EOF && !ferror(f);
        fclose(f);
        if (!ok) goto done;
    }
    dse_result error = dse_init(storage, need.bytes, rate, 2, block, files, initial, &ctx);
    if (error) fprintf(stderr, "%s\n", dse_error(error));
done:
    for (unsigned i = 0; i < DSE_ASSETS; ++i)
        free((void *)files[i].data);
    if (!ctx) free(storage);
    return ctx;
}

static inline void close_stream(dse_context *ctx) {
    dse_dispose(ctx);
    free(ctx); /* dse_init places the context at the start of storage */
}
#endif
