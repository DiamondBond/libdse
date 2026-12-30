/* External host-1 adapter. Include only the installed public API and example loader. */
#include "rooms.h"
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "failed: %s\n", #test);                                                \
            return 2;                                                                              \
        }                                                                                          \
    } while (0)
int main(int argc, char **argv) {
    CHECK(argc == 10);
    const char *dir = argv[1];
    int rate = atoi(argv[2]), id = atoi(argv[3]), flags = atoi(argv[4]);
    float gain = strtof(argv[5], NULL);
    unsigned block = atoi(argv[6]), frames = atoi(argv[7]), finish = atoi(argv[8]);
    CHECK(frames && frames <= 384000 && block <= DSE_MAX_BLOCK);
    dse_settings settings;
    CHECK(!dse_defaults(&settings, id < 3 ? DSE_BYPASS : id));
    if (id < 3) settings.crossfeed = id;
    if (!flags || id < 3) {
        settings.smart_width = settings.dynamics = settings.contrast = 0;
        settings.width_percent = 100;
    }
    settings.downstream_gain = gain;
    if (*argv[9]) CHECK(!dse_parse(argv[9], strlen(argv[9]), &settings.eq, NULL));
    dse_program program;
    CHECK(!dse_compile(&settings, rate, &program));
    dse_context *stream = open_stream(dir, rate, DSE_MAX_BLOCK, &program);
    CHECK(stream);
    float *x = malloc(frames * 8), *tap = malloc(frames * 8);
    CHECK(x && tap && fread(x, 8, frames, stdin) == frames);
    const unsigned reads[] = {1, 511, 17, 1024, 4037, 4096, 177, 2048, 3};
    for (unsigned at = 0, i = 0; at < frames; ++i) {
        unsigned n = block ? block : reads[i % 9];
        if (n > frames - at) n = frames - at;
        CHECK(!dse_process(stream, x + 2 * at, n, tap + 2 * at));
        at += n;
    }
    CHECK(fwrite(tap, 8, frames, stdout) == frames);
    CHECK(fwrite(x, 8, frames, stdout) == frames);
    if (finish) {
        float tail[2 * 127];
        uint32_t n;
        do {
            CHECK(!dse_drain(stream, tail, 127, &n));
            CHECK(fwrite(tail, 8, n, stdout) == n);
        } while (n);
        CHECK(!dse_drain(stream, tail, 127, &n) && n == 0);
    }
    free(tap);
    free(x);
    close_stream(stream);
    return 0;
}
