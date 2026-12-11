/*
 * libFuzzer entry point for md_parse: every accepted input must give
 * in-range fields and survive a format and parse round trip unchanged.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../core.h"

static int in_range(const md_datetime *dt) {
    static const int days[12] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return dt->year >= 1 && dt->year <= 9999 && dt->month >= 1 && dt->month <= 12 && dt->day >= 1 &&
           dt->day <= days[dt->month - 1] && dt->hour >= 0 && dt->hour < 24 && dt->minute >= 0 && dt->minute < 60 &&
           dt->second >= 0 && dt->second < 60 && dt->usec >= 0 && dt->usec < 1000000 && dt->offset > -1440 &&
           dt->offset < 1440;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    md_datetime parsed, reparsed;
    char formatted[32];

    if (md_parse((const char *)data, size, &parsed) != MD_OK)
        return 0;
    if (!in_range(&parsed))
        abort();

    md_format(&parsed, formatted);
    if (md_parse(formatted, sizeof(formatted), &reparsed) != MD_OK)
        abort();
    if (memcmp(&parsed, &reparsed, sizeof(parsed)) != 0)
        abort();
    return 0;
}
