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

/*
 * Split a POSIX timestamp into seconds and microseconds, rounding the
 * microseconds half away from zero. -1 if ts is NaN, infinite or does not
 * fit in 64-bit seconds.
 */
int md_split_timestamp(double ts, int64_t *sec, int32_t *usec);

/* Civil time at sec+usec shifted by offset_min. -1 outside years 1..9999. */
int md_from_unix(int64_t sec, int32_t usec, int offset_min, md_datetime *out);

/* Current time from the system's precise real-time clock */
void md_now(int64_t *sec, int32_t *nsec);

/*
 * Local UTC offset at sec in minutes, rounded half away from zero.
 * -1 if the C library cannot convert sec.
 */
int md_local_offset(int64_t sec, int *offset_min);

/* Same, cached per 15-minute UTC window. Not thread safe: call with the GIL held. */
int md_local_offset_now(int64_t sec, int *offset_min);

#endif
