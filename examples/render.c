/* Interleaved stereo float32 in, post-DSE float32 out. SPDX-License-Identifier: GPL-3.0-only */
#include "rooms.h"

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "assets/rooms";
    const unsigned rate = 48000, block = 1024;
    const char eq[] = "Preamp: -12 dB\nFilter: ON PK Fc 125 Hz Gain 3 dB Q 1\n";
    dse_settings settings;
    dse_program program;
    if (dse_defaults(&settings, DSE_SPATIAL) || dse_parse(eq, sizeof eq - 1, &settings.eq, NULL) ||
        dse_compile(&settings, rate, &program))
        return 1;
    dse_context *stream = open_stream(dir, rate, block, &program);
    if (!stream) {
        fprintf(stderr, "Check the four room WAV files in %s\n", dir);
        return 1;
    }
    float pcm[2 * 1024];
    int failed = 1;
    size_t bytes;
    while ((bytes = fread(pcm, 1, sizeof pcm, stdin))) {
        if (bytes % 8 || dse_process(stream, pcm, bytes / 8, NULL) ||
            fwrite(pcm, 1, bytes, stdout) != bytes)
            goto done;
    }
    if (ferror(stdin)) goto done;
    uint32_t n;
    do {
        if (dse_drain(stream, pcm, block, &n) || fwrite(pcm, 8, n, stdout) != n) goto done;
    } while (n);
    failed = fflush(stdout) != 0;
done:
    close_stream(stream);
    return failed;
}
