#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#define _POSIX_C_SOURCE 200809L
#endif

#include <math.h>
#include <time.h>
#include <string.h>

#include "core.h"

/* longest valid input: 2016-07-18T12:58:26.485897+02:00 */
#define MD_MAX_LEN 32

static const int pow10_usec[7] = {1000000, 100000, 10000, 1000, 100, 10, 1};

static int is_digit(char c) {
    return (unsigned)(c - '0') <= 9u;
}

/* two ASCII digits at p, or -1 */
static int read2(const char *p) {
    unsigned a = (unsigned)(p[0] - '0'), b = (unsigned)(p[1] - '0');
    if (a > 9u || b > 9u)
        return -1;
    return (int)(a * 10u + b);
}

static int is_leap(int year) {
    return (year % 4 == 0) && (year % 100 != 0 || year % 400 == 0);
}

static int days_in_month(int year, int month) {
    static const unsigned char days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 2 && is_leap(year) ? 29 : days[month - 1];
}

/* YYYY-MM-DD at the start of s */
static int parse_date(const char *s, size_t n, md_datetime *out) {
    if (n < 10 || s[4] != '-' || s[7] != '-')
        return 0;

    int hi = read2(s), lo = read2(s + 2);
    int month = read2(s + 5), day = read2(s + 8);
    if (hi < 0 || lo < 0 || month < 1 || month > 12 || day < 1)
        return 0;

    int year = hi * 100 + lo;
    if (year < 1 || day > days_in_month(year, month))
        return 0;

    out->year = year;
    out->month = month;
    out->day = day;
    return 1;
}

static md_status parse_compact(const char *s, size_t n, md_datetime *out) {
    if (!parse_date(s, n, out))
        return MD_DATE_INVALID;

    if (n < 19 || (s[10] != 'T' && s[10] != 't') || s[13] != ':' || s[16] != ':')
        return MD_TIME_INVALID;

    int hour = read2(s + 11), minute = read2(s + 14), second = read2(s + 17);
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59)
        return MD_TIME_INVALID;

    size_t i = 19;
    int usec = 0, offset = 0;

    if (i < n && s[i] == '.') {
        size_t start = ++i;
        while (i < n && i - start < 6 && is_digit(s[i]))
            usec = usec * 10 + (s[i++] - '0');
        size_t digits = i - start;
        if (digits == 0 || (i < n && is_digit(s[i])))
            return MD_TIME_INVALID;
        usec *= pow10_usec[digits];
    }

    if (i < n) {
        if (s[i] == 'Z' || s[i] == 'z') {
            i += 1;
        } else if ((s[i] == '+' || s[i] == '-') && n - i >= 6 && s[i + 3] == ':') {
            int oh = read2(s + i + 1), om = read2(s + i + 4);
            if (oh < 0 || oh > 23 || om < 0 || om > 59)
                return MD_TIME_INVALID;
            offset = oh * 60 + om;
            if (s[i] == '-')
                offset = -offset;
            i += 6;
        } else {
            return MD_TIME_INVALID;
        }
    }

    if (i != n)
        return MD_TIME_INVALID;

    out->hour = hour;
    out->minute = minute;
    out->second = second;
    out->usec = usec;
    out->offset = offset;
    return MD_OK;
}

md_status md_parse(const char *s, size_t n, md_datetime *out) {
    if (memchr(s, ' ', n) != NULL) {
        char buf[MD_MAX_LEN];
        size_t len = 0;
        for (size_t i = 0; i < n; i++) {
            if (s[i] == ' ')
                continue;
            if (len == MD_MAX_LEN)
                return parse_date(buf, len, out) ? MD_TIME_INVALID : MD_DATE_INVALID;
            buf[len++] = s[i];
        }
        return parse_compact(buf, len, out);
    }

    if (n > MD_MAX_LEN)
        return parse_date(s, n, out) ? MD_TIME_INVALID : MD_DATE_INVALID;

    return parse_compact(s, n, out);
}

static const char digit_pairs[201] =
    "00010203040506070809"
    "10111213141516171819"
    "20212223242526272829"
    "30313233343536373839"
    "40414243444546474849"
    "50515253545556575859"
    "60616263646566676869"
    "70717273747576777879"
    "80818283848586878889"
    "90919293949596979899";

static void write2(char *p, int v) {
    memcpy(p, digit_pairs + 2 * v, 2);
}

void md_format(const md_datetime *dt, char out[32]) {
    int offset = dt->offset;
    char sign = '+';
    if (offset < 0) {
        sign = '-';
        offset = -offset;
    }

    write2(out, dt->year / 100);
    write2(out + 2, dt->year % 100);
    out[4] = '-';
    write2(out + 5, dt->month);
    out[7] = '-';
    write2(out + 8, dt->day);
    out[10] = 'T';
    write2(out + 11, dt->hour);
    out[13] = ':';
    write2(out + 14, dt->minute);
    out[16] = ':';
    write2(out + 17, dt->second);
    out[19] = '.';
    write2(out + 20, dt->usec / 10000);
    write2(out + 22, dt->usec / 100 % 100);
    write2(out + 24, dt->usec % 100);
    out[26] = sign;
    write2(out + 27, offset / 60);
    out[29] = ':';
    write2(out + 30, offset % 60);
}

/* 0001-01-01T00:00:00Z and 9999-12-31T23:59:59Z */
#define MD_MIN_SEC INT64_C(-62135596800)
#define MD_MAX_SEC INT64_C(253402300799)

int md_split_timestamp(double ts, int64_t *sec, int32_t *usec) {
    if (!(ts > -9.2e18 && ts < 9.2e18))
        return -1;

    int64_t s = (int64_t)ts;
    double frac = (ts - (double)s) * 1000000.0;
    int32_t us = frac >= 0.0 ? (int32_t)floor(frac + 0.5) : (int32_t)ceil(frac - 0.5);

    if (us < 0) {
        s -= 1;
        us += 1000000;
    }
    if (us == 1000000) {
        s += 1;
        us = 0;
    }

    *sec = s;
    *usec = us;
    return 0;
}

static int64_t floor_div(int64_t a, int64_t b) {
    return a / b - (a % b < 0);
}

/* Howard Hinnant's civil_from_days, days since 1970-01-01 */
static void civil_from_days(int64_t z, int *year, int *month, int *day) {
    z += 719468;
    int64_t era = floor_div(z, 146097);
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    int64_t m = mp < 10 ? mp + 3 : mp - 9;

    *year = (int)(yoe + era * 400 + (m <= 2));
    *month = (int)m;
    *day = (int)(doy - (153 * mp + 2) / 5 + 1);
}

int md_from_unix(int64_t sec, int32_t usec, int offset_min, md_datetime *out) {
    /* keeps the shifted value far from int64 overflow */
    if (sec < MD_MIN_SEC - 86400 || sec > MD_MAX_SEC + 86400)
        return -1;

    int64_t local = sec + (int64_t)offset_min * 60;
    if (local < MD_MIN_SEC || local > MD_MAX_SEC)
        return -1;

    int64_t days = floor_div(local, 86400);
    int64_t rem = local - days * 86400;

    civil_from_days(days, &out->year, &out->month, &out->day);
    out->hour = (int)(rem / 3600);
    out->minute = (int)(rem / 60 % 60);
    out->second = (int)(rem % 60);
    out->usec = usec;
    out->offset = offset_min;
    return 0;
}

void md_now(int64_t *sec, int32_t *nsec) {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    /* 100 ns ticks since 1601-01-01 */
    uint64_t ticks = (((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime) - UINT64_C(116444736000000000);
    *sec = (int64_t)(ticks / 10000000);
    *nsec = (int32_t)(ticks % 10000000) * 100;
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    *sec = (int64_t)ts.tv_sec;
    *nsec = (int32_t)ts.tv_nsec;
#endif
}

/* Howard Hinnant's days_from_civil, days since 1970-01-01 */
static int64_t days_from_civil(int64_t y, int m, int d) {
    y -= m <= 2;
    int64_t era = floor_div(y, 400);
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int md_local_offset(int64_t sec, int *offset_min) {
    time_t t = (time_t)sec;
    struct tm tm;
#ifdef _WIN32
    if (localtime_s(&tm, &t) != 0)
        return -1;
#else
    if ((int64_t)t != sec || localtime_r(&t, &tm) == NULL)
        return -1;
#endif

    int64_t local = days_from_civil((int64_t)tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday) * 86400
        + tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec;
    int64_t offset = local - sec;
    *offset_min = (int)(offset >= 0 ? (offset + 30) / 60 : -((-offset + 30) / 60));
    return 0;
}

/*
 * Offsets in use are whole multiples of 15 minutes and transitions happen
 * on the hour or half hour of local time, so no transition falls inside a
 * 15-minute UTC window.
 */
int md_local_offset_now(int64_t sec, int *offset_min) {
    static int64_t cached_window = INT64_MIN;
    static int cached_offset;

    int64_t window = floor_div(sec, 900);
    if (window != cached_window) {
        if (md_local_offset(sec, &cached_offset) < 0)
            return -1;
        cached_window = window;
    }
    *offset_min = cached_offset;
    return 0;
}
