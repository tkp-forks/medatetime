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
