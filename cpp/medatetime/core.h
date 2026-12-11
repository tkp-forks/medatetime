#ifndef MEDATETIME_CORE_H
#define MEDATETIME_CORE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int year, month, day, hour, minute, second, usec;
    int offset; /* minutes east of UTC */
} md_datetime;

typedef enum { MD_OK = 0, MD_DATE_INVALID = 1, MD_TIME_INVALID = 2 } md_status;

/*
 * Parse an RFC3339 date-time of n bytes. Spaces anywhere are ignored.
 * YYYY-MM-DD(T|t)HH:MM:SS[.f{1,6}][Z|z|(+|-)HH:MM], no offset means UTC.
 */
md_status md_parse(const char *s, size_t n, md_datetime *out);

/* Write YYYY-MM-DDTHH:MM:SS.ffffff+HH:MM, exactly 32 bytes, no NUL */
void md_format(const md_datetime *dt, char out[32]);

#endif
