/*
 * Runs the fuzz entry point without libFuzzer, for toolchains that do not
 * ship it (Apple clang): every file in a corpus directory, then random
 * mutations of those files with a fixed seed.
 *
 * usage: fuzz_parse CORPUS_DIR ITERATIONS
 */
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INPUTS 4096
#define MAX_LEN 96

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint64_t state = 0x9E3779B97F4A7C15u;

static uint64_t next_random(void) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

/* copy into an exact-size heap buffer so ASan catches reads past the end */
static void run(const uint8_t *data, size_t size) {
    uint8_t *copy = malloc(size ? size : 1);
    memcpy(copy, data, size);
    LLVMFuzzerTestOneInput(copy, size);
    free(copy);
}

int main(int argc, char **argv) {
    static uint8_t inputs[MAX_INPUTS][MAX_LEN];
    static size_t sizes[MAX_INPUTS];
    size_t count = 0;

    if (argc != 3) {
        fprintf(stderr, "usage: %s CORPUS_DIR ITERATIONS\n", argv[0]);
        return 2;
    }

    DIR *dir = opendir(argv[1]);
    if (dir == NULL) {
        perror(argv[1]);
        return 2;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL && count < MAX_INPUTS) {
        if (entry->d_name[0] == '.')
            continue;
        char path[4096];
        snprintf(path, sizeof(path), "%s/%s", argv[1], entry->d_name);
        FILE *f = fopen(path, "rb");
        if (f == NULL)
            continue;
        sizes[count] = fread(inputs[count], 1, MAX_LEN, f);
        fclose(f);
        run(inputs[count], sizes[count]);
        count++;
    }
    closedir(dir);
    if (count == 0) {
        fprintf(stderr, "no inputs in %s\n", argv[1]);
        return 2;
    }

    static const char alphabet[] = "0123456789-:.TtZz+ x\0\xff";
    long iterations = atol(argv[2]);
    for (long i = 0; i < iterations; i++) {
        uint8_t buf[MAX_LEN];
        size_t pick = next_random() % count, size = sizes[pick];
        memcpy(buf, inputs[pick], size);

        int mutations = 1 + (int)(next_random() % 4);
        for (int m = 0; m < mutations; m++) {
            size_t pos = size ? next_random() % size : 0;
            uint8_t c = (uint8_t)alphabet[next_random() % (sizeof(alphabet) - 1)];
            switch (next_random() % 3) {
            case 0:
                if (size)
                    buf[pos] = c;
                break;
            case 1:
                if (size < MAX_LEN) {
                    memmove(buf + pos + 1, buf + pos, size - pos);
                    buf[pos] = c;
                    size++;
                }
                break;
            default:
                if (size) {
                    memmove(buf + pos, buf + pos + 1, size - pos - 1);
                    size--;
                }
                break;
            }
        }
        run(buf, size);
    }

    printf("%zu corpus inputs, %ld mutated inputs, no failures\n", count, iterations);
    return 0;
}
