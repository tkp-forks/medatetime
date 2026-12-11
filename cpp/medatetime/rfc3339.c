#define _GNU_SOURCE 1

#include <Python.h>
#include <datetime.h>
#include <structmember.h>

#include "core.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <sys/timeb.h>
#endif

#define DAY_IN_SECS 86400
#define HOUR_IN_SECS 3600
#define MINUTE_IN_SECS 60
#define HOUR_IN_MINS 60

typedef struct {
    unsigned int year;
    unsigned int month;
    unsigned int day;
    unsigned int wday;
    char ok;
} date_struct;

typedef struct {
    unsigned int hour;
    unsigned int minute;
    unsigned int second;
    unsigned int fraction;
    int offset; // UTC offset in minutes
    char ok;
} time_struct;

typedef struct {
    date_struct date;
    time_struct time;
    char ok;
} date_time_struct;

static int local_utc_offset; // local's system offset to UTC, init later

/*
 * Remove space characters from source
 */
static void _strip_spaces(char *source) {
    char *i = source;

    while(*source != 0) {
        *i = *source++;
        if (*i != ' ') i++;
    }

    *i = 0;
}

/* Get the local time zone's offset to UTC
 *
 * Uses tm_gmtoff in tm struct, which requires a POSIX system.
 * TODO: Cross platform compatibility
 */
static int _get_local_utc_offset(void) {
    if (!local_utc_offset) {
#ifdef HAVE_STRUCT_TM_TM_ZONE
        struct tm info = {0};
        time_t n = time(NULL);
        localtime_r(&n, &info);

        // tm_gmtoff requires POSIX
        local_utc_offset = (int)info.tm_gmtoff / HOUR_IN_MINS;
#else
        local_utc_offset = 0;
#endif
    }

    return local_utc_offset;
}

#if defined(__MACH__)
#define CLOCK_REALTIME_COARSE CLOCK_REALTIME
#endif

/* Get current time using clock_gettime(), or ftime() on Windows */
static double _gettime(void) {
#ifdef _WIN32
    struct timeb t;
    ftime(&t);
    return ((double)t.time) + ((double)t.millitm * 0.001);
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME_COARSE, &ts);
    return ((double)ts.tv_sec) + ((double)ts.tv_nsec * 0.000000001);
#endif
}

/*
 * Parse a RFC3339 full-date
 * full-date = date-fullyear "-" date-month "-" date-mday
 * Ex. 2007-08-31
 *
 * Characters after date-mday are being ignored, so you can pass a
 * date-time string and parse out only the full-date part.
 */
static void _parse_date(char *date_string, date_struct *d) {
    // operate on string copy
    char* const tokens = strdup(date_string);

    // remove spaces
    _strip_spaces(tokens);

    // invalidate date_struct
    (*d).ok = 0;

    if (strlen(tokens) < 10)
        return;

    int status = sscanf(
        tokens, "%04d-%02d-%02d", &((*d).year), &((*d).month), &((*d).day)
    );
    free((char*)tokens);

    // Validate parsed tokens
    if (status != 3) return;
    if ((*d).year < 1 || (*d).year > 9999) return;
    if ((*d).month < 1 || (*d).month > 12) return;
    if ((*d).day < 1 || (*d).day > 31) return;

    unsigned int leap = ((*d).year % 4 == 0) &&\
        ((*d).year % 100 || ((*d).year % 400 == 0));

    // Validate max day based on month
    switch((*d).month) {
        case 1:
            if ((*d).day > 31)
                return;
            break;
        case 2:
            if (leap > 0) {
                if ((*d).day > 29)
                    return;
            } else {
                if ((*d).day > 28)
                    return;
            }
            break;
        case 3:
            if ((*d).day > 31)
                return;
            break;
        case 4:
            if ((*d).day > 30)
                return;
            break;
        case 5:
            if ((*d).day > 31)
                return;
            break;
        case 6:
            if ((*d).day > 30)
                return;
            break;
        case 7:
            if ((*d).day > 31)
                return;
            break;
        case 8:
            if ((*d).day > 31)
                return;
            break;
        case 9:
            if ((*d).day > 30)
                return;
            break;
        case 10:
            if ((*d).day > 31)
                return;
            break;
        case 11:
            if ((*d).day > 30)
                return;
            break;
        case 12:
            if ((*d).day > 31)
                return;
            break;
    }

    (*d).ok = 1;
}

/*
 * Parse a RFC3339 partial-time or full-time
 * partial-time = time-hour ":" time-minute ":" time-second [time-secfrac]
 * full-time    = partial-time time-offset
 * Ex. 16:47:31.123+00:00, 18:21:00.123, 18:21:00
 *
 * If time_string is partial-time timezone will be UTC.
 * If time_string is date-time, full-date part will be ignored.
 */
static void _parse_time(char *time_string, time_struct *t) {
    // operate on string copy
    char *tokens = strdup(time_string);
    char *token_ptr = tokens;

    // remove spaces
    _strip_spaces(tokens);

    // invalidate time_struct
    (*t).ok = 0;

    // must be at least hh:mm:ss, no timezone implicates UTC
    if (strlen(tokens) < 8)
        goto cleanup;

    // check if time_string is date-time string, for convenience reasons
    if ((strlen(tokens) > 11) && ((*(tokens + 10 ) == 'T') || (*(tokens + 10 ) == 't'))) {
        tokens += 11;
    }

    int status = sscanf(
        tokens, "%02d:%02d:%02d", &((*t).hour), &((*t).minute), &((*t).second)
    );

    // Validate parsed tokens
    if (status != 3) goto cleanup;
    if ((*t).hour < 0 || (*t).hour > 23) goto cleanup;
    if ((*t).minute < 0 || (*t).minute > 59) goto cleanup;
    if ((*t).second < 0 || (*t).second > 59) goto cleanup;

    // dealt with hh:mm:ss
    if (strlen(tokens) == 8) {
        (*t).offset = 0;
        (*t).ok = 1;
        goto cleanup;
    } else {
        tokens += 8;
    }

    // check for fractions
    if (*tokens == '.') {
        tokens++;
        char fractions[7] = {0};

        // Substring fractions, max 6 digits for usec
        for (unsigned int i = 0; i < 6; i++) {
            if ((*(tokens + i) >= 48) && (*(tokens + i) <= 57)) {
                fractions[i] = *(tokens + i);
            } else {
                break;
            }
        }

        // convert fractions to uint
        status = sscanf(fractions, "%d", &((*t).fraction));

        if (strlen(fractions) < 6 && strlen(fractions) > 0) {
            (*t).fraction = (*t).fraction * pow(10, 6 - strlen(fractions)); // convert msec to usec
        } else if (strlen(fractions) == 6) {
            // all fine, already in usec
        } else {
            goto cleanup; // Invalid fractions must be msec or usec
        }

        // validate
        if (status != 1) goto cleanup;
        if ((*t).fraction < 0 || (*t).fraction > 999999) goto cleanup;

        tokens += strlen(fractions);

        // no timezone provided
        if (strlen(tokens) == 0) {
            (*t).offset = 0;
            (*t).ok = 1;
            goto cleanup;
        }
    }

    // parse timezone
    if ((*tokens == 'Z') || (*tokens == 'z')) {
        (*t).offset = 0;

        tokens++;
        if (strlen(tokens) == 0) {
            (*t).ok = 1;
        } else {
            (*t).ok = 0;
        }

        goto cleanup;
    } else if ((*tokens == '+') || (*tokens == '-')) {
        unsigned int tz_hour, tz_minute;

        status = sscanf(tokens + 1, "%02d:%02d", &tz_hour, &tz_minute);

        // validate
        if (status != 2) goto cleanup;
        if ((tz_hour < 0) || (tz_hour > 23)) goto cleanup;
        if ((tz_minute < 0) || (tz_minute > 59)) goto cleanup;

        // final offset
        int tz_offset = (tz_hour * HOUR_IN_MINS) + tz_minute;

        // make final offset negative
        if (*tokens == '-') {
            tz_offset = tz_offset * -1;
        }

        (*t).offset = tz_offset;

        tokens = tokens + 6;
        if (strlen(tokens) == 0) {
            (*t).ok = 1;
        } else {
            (*t).ok = 0;
        }
    }

cleanup:
    free(token_ptr);
    tokens = NULL;
    token_ptr = NULL;
    return;
}

/*
 * Parse a RFC3339 date-time
 * date-time = full-date "T" full-time
 * Ex. 2007-08-31T16:47:31+00:00 or 2007-12-24T18:21:00.123Z
 *
 * Using " " instead of "T" is NOT supported.
 */
static void _parse_date_time(char *datetime_string, date_time_struct *dt) {
    _parse_date(datetime_string, &((*dt).date));
    if ((*dt).date.ok == 0)
        return;

    _parse_time(datetime_string, &((*dt).time));
    if ((*dt).time.ok == 0)
        return;

    (*dt).ok = 1;
}

/*
 * Convert positive and negative timestamp double to date_time_struct
 * based on gmtime
 */
static void _timestamp_to_date_time(double timestamp, date_time_struct *now,
                                    int offset) {
    timestamp += (offset * MINUTE_IN_SECS);

    time_t t = (time_t)timestamp;
    double fraction = (double)((timestamp - (int)timestamp) * 1000000);
    int usec = fraction >= 0.0 ?\
        (int)floor(fraction + 0.5) : (int)ceil(fraction - 0.5);

    if (usec < 0) {
        t -= 1;
        usec += 1000000;
    }

    if (usec == 1000000) {
        t += 1;
        usec = 0;
    }

    struct tm *ts = NULL;
    ts = gmtime(&t);
    if (ts == NULL)
        return; // leave (*now).ok unset, caller raises OSError

    (*now).date.year = (*ts).tm_year + 1900;
    (*now).date.month = (*ts).tm_mon + 1;
    (*now).date.day = (*ts).tm_mday;
    (*now).date.wday = (*ts).tm_wday + 1;
    (*now).date.ok = 1;

    (*now).time.hour = (*ts).tm_hour;
    (*now).time.minute = (*ts).tm_min;
    (*now).time.second = (*ts).tm_sec;
    (*now).time.fraction = (int)usec; // sec fractions in microseconds
    (*now).time.offset = offset;
    (*now).time.ok = 1;

    (*now).ok = 1;
}

/*
 * Convert positive and negative timestamp double to date_time_struct
 * based on localtime
 */
static void _local_timestamp_to_date_time(double timestamp, date_time_struct *now) {
    time_t t = (time_t)timestamp;
    double fraction = (double)((timestamp - (int)timestamp) * 1000000);
    int usec = fraction >= 0.0 ?\
        (int)floor(fraction + 0.5) : (int)ceil(fraction - 0.5);

    if (usec < 0) {
        t -= 1;
        usec += 1000000;
    }

    if (usec == 1000000) {
        t += 1;
        usec = 0;
    }

    struct tm *ts = NULL;
    ts = localtime(&t);
    if (ts == NULL)
        return; // leave (*now).ok unset, caller raises OSError

    (*now).date.year = (*ts).tm_year + 1900;
    (*now).date.month = (*ts).tm_mon + 1;
    (*now).date.day = (*ts).tm_mday;
    (*now).date.wday = (*ts).tm_wday + 1;
    (*now).date.ok = 1;

    (*now).time.hour = (*ts).tm_hour;
    (*now).time.minute = (*ts).tm_min;
    (*now).time.second = (*ts).tm_sec;
    (*now).time.fraction = (int)usec; // sec fractions in microseconds
    (*now).time.offset = 0;
    (*now).time.ok = 1;

    (*now).ok = 1;
}

/*
 * Create date-time with current values (time now) with given timezone offset
 * offset = UTC offset in minutes
 */
#define _now(now, offset) _timestamp_to_date_time(_gettime(), now, offset)

/*
 * Create date-time with current values in UTC
 */
static void _utcnow(date_time_struct *now) {
    _now(now, 0);
}

/*
 * Create date-time with current values in systems local timezone
 */
static void _localnow(date_time_struct *now) {
    _now(now, _get_local_utc_offset());
}

/*
 * Create RFC3339 date-time string
 */
static void _format_date_time(date_time_struct *dt, char* datetime_string) {
    int offset = (*dt).time.offset;
    char sign = '+';

    if (offset < 0) {
        offset = offset * -1;
        sign = '-';
    }

    sprintf(
        datetime_string,
        "%04d-%02d-%02dT%02d:%02d:%02d.%06d%c%02d:%02d",
        (*dt).date.year,
        (*dt).date.month,
        (*dt).date.day,
        (*dt).time.hour,
        (*dt).time.minute,
        (*dt).time.second,
        (*dt).time.fraction,
        sign,
        offset / HOUR_IN_MINS,
        offset % HOUR_IN_MINS
    );
}


/*
 * CPython binding
 */

#define CACHED_OFFSETS 1439 /* valid UTC offsets are -23:59..+23:59 */

/*
 * class TZFixedOffset(tzinfo), offset in minutes
 */
typedef struct {
    PyObject_HEAD
    int offset;
    char cached;      /* shared by module results, must not change */
    PyObject *delta;  /* utcoffset() result, created on first use */
} FixedOffset;

static PyTypeObject FixedOffset_type;
static PyObject *tz_cache[2 * CACHED_OFFSETS + 1];
static PyObject *zero_delta;

static PyObject *new_fixed_offset(int offset) {
    FixedOffset *self = (FixedOffset *)FixedOffset_type.tp_alloc(&FixedOffset_type, 0);
    if (self == NULL)
        return NULL;
    self->offset = offset;
    return (PyObject *)self;
}

/*
 * New reference to the shared instance for offset, or a new instance for
 * offsets outside -23:59..+23:59.
 */
static PyObject *tz_for_offset(int offset) {
    if (offset < -CACHED_OFFSETS || offset > CACHED_OFFSETS)
        return new_fixed_offset(offset);

    PyObject **slot = &tz_cache[offset + CACHED_OFFSETS];
    if (*slot == NULL) {
        *slot = new_fixed_offset(offset);
        if (*slot == NULL)
            return NULL;
        ((FixedOffset *)*slot)->cached = 1;
    }
    Py_INCREF(*slot);
    return *slot;
}

static int FixedOffset_init(FixedOffset *self, PyObject *args, PyObject *kwargs) {
    static char *keywords[] = {"offset", NULL};
    int offset = 0;

    if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|i", keywords, &offset))
        return -1;

    self->offset = offset;
    Py_CLEAR(self->delta);
    return 0;
}

static void FixedOffset_dealloc(FixedOffset *self) {
    Py_XDECREF(self->delta);
    Py_TYPE(self)->tp_free((PyObject *)self);
}

static PyObject *FixedOffset_utcoffset(FixedOffset *self, PyObject *args) {
    if (self->delta == NULL) {
        self->delta = PyDelta_FromDSU(0, self->offset * 60, 0);
        if (self->delta == NULL)
            return NULL;
    }
    Py_INCREF(self->delta);
    return self->delta;
}

static PyObject *FixedOffset_dst(FixedOffset *self, PyObject *args) {
    Py_INCREF(zero_delta);
    return zero_delta;
}

static PyObject *FixedOffset_tzname(FixedOffset *self, PyObject *args) {
    char tzname[16] = {0};
    char sign = '+';
    int offset = self->offset;

    if (offset < 0) {
        sign = '-';
        offset *= -1;
    }

    snprintf(tzname, sizeof(tzname), "%c%02d:%02d", sign, offset / HOUR_IN_MINS, offset % HOUR_IN_MINS);
    return PyUnicode_FromString(tzname);
}

static PyObject *FixedOffset_repr(FixedOffset *self) {
    return FixedOffset_tzname(self, NULL);
}

static PyObject *FixedOffset_deepcopy(FixedOffset *self, PyObject *args) {
    return new_fixed_offset(self->offset);
}

static PyObject *FixedOffset_reduce(FixedOffset *self, PyObject *Py_UNUSED(ignored)) {
    return Py_BuildValue("(O(i))", (PyObject *)Py_TYPE(self), self->offset);
}

static PyObject *FixedOffset_getstate(FixedOffset *self, PyObject *Py_UNUSED(ignored)) {
    return Py_BuildValue("{si}", "offset", self->offset);
}

/*
 * Kept so that pickles written before __reduce__ existed still load: they
 * call TZFixedOffset() and then __setstate__ on the new object.
 */
static PyObject *FixedOffset_setstate(FixedOffset *self, PyObject *state) {
    if (self->cached) {
        PyErr_SetString(PyExc_TypeError, "cannot modify a shared TZFixedOffset");
        return NULL;
    }
    if (!PyDict_CheckExact(state)) {
        PyErr_SetString(PyExc_ValueError, "Pickled object is not an offset.");
        return NULL;
    }
    PyObject *number = PyDict_GetItemString(state, "offset");
    if (number == NULL) {
        PyErr_SetString(PyExc_KeyError, "No \"offset\" in pickled.");
        return NULL;
    }
    int offset = (int)PyLong_AsLong(number);
    if (offset == -1 && PyErr_Occurred())
        return NULL;
    self->offset = offset;
    Py_CLEAR(self->delta);
    Py_RETURN_NONE;
}

static PyMemberDef FixedOffset_members[] = {
    {"offset", T_INT, offsetof(FixedOffset, offset), READONLY, "UTC offset in minutes"},
    {NULL}
};

static PyMethodDef FixedOffset_methods[] = {
    {"utcoffset", (PyCFunction)FixedOffset_utcoffset, METH_VARARGS, ""},
    {"dst", (PyCFunction)FixedOffset_dst, METH_VARARGS, ""},
    {"tzname", (PyCFunction)FixedOffset_tzname, METH_VARARGS, ""},
    {"__deepcopy__", (PyCFunction)FixedOffset_deepcopy, METH_VARARGS, ""},
    {"__reduce__", (PyCFunction)FixedOffset_reduce, METH_NOARGS, ""},
    {"__getstate__", (PyCFunction)FixedOffset_getstate, METH_NOARGS, ""},
    {"__setstate__", (PyCFunction)FixedOffset_setstate, METH_O, ""},
    {NULL}
};

static PyTypeObject FixedOffset_type = {
    PyVarObject_HEAD_INIT(NULL, 0)
    .tp_name = "medatetime.rfc3339.TZFixedOffset",
    .tp_basicsize = sizeof(FixedOffset),
    .tp_dealloc = (destructor)FixedOffset_dealloc,
    .tp_repr = (reprfunc)FixedOffset_repr,
    .tp_str = (reprfunc)FixedOffset_repr,
    .tp_flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
    .tp_doc = "TZInfo with fixed offset",
    .tp_methods = FixedOffset_methods,
    .tp_members = FixedOffset_members,
    .tp_init = (initproc)FixedOffset_init,
    .tp_new = PyType_GenericNew,
};

static PyObject *dtstruct_to_datetime_obj(date_time_struct *dt) {
    if ((*dt).ok != 1)
        Py_RETURN_NONE;

    PyObject *tz = tz_for_offset((*dt).time.offset);
    if (tz == NULL)
        return NULL;

    PyObject *new_datetime = PyDateTimeAPI->DateTime_FromDateAndTime(
        (*dt).date.year,
        (*dt).date.month,
        (*dt).date.day,
        (*dt).time.hour,
        (*dt).time.minute,
        (*dt).time.second,
        (*dt).time.fraction,
        tz,
        PyDateTimeAPI->DateTimeType
    );
    Py_DECREF(tz);
    return new_datetime;
}

static void check_timestamp_platform_support(double timestamp) {
    double diff = timestamp - (double)((time_t)timestamp);

    if (diff <= -1.0 || diff >= 1.0) {
        PyErr_SetString(
            PyExc_ValueError, "timestamp out of range for platform time_t"
        );
    }
}

static void check_date_time_struct(date_time_struct *dt) {
    if ((*dt).ok != 1) {
        if ((*dt).date.ok != 1) {
            PyErr_SetString(
                PyExc_ValueError,
                "Invalid RFC3339 date-time string. Date invalid."
            );
        } else if ((*dt).time.ok != 1) {
            PyErr_SetString(
                PyExc_ValueError,
                "Invalid RFC3339 date-time string. Time invalid."
            );
        } else {
            PyErr_SetString(PyExc_ValueError, "Not supposed to happen!");
        }
    }
}

static PyObject *utcnow(PyObject *self) {
    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _utcnow(&dt);
    return dtstruct_to_datetime_obj(&dt);
}

static PyObject *localnow(PyObject *self) {
    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _localnow(&dt);
    return dtstruct_to_datetime_obj(&dt);
}

static PyObject *from_rfc3339_string(PyObject *self, PyObject *args) {
    char *rfc3339_string;

    if (!PyArg_ParseTuple(args, "s", &rfc3339_string))
        return NULL;

    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _parse_date_time(rfc3339_string, &dt);

    check_date_time_struct(&dt);
    if(PyErr_Occurred())
        return NULL;

    return dtstruct_to_datetime_obj(&dt);
}

static PyObject *to_rfc3339_string(PyObject *self, PyObject *args) {
    PyObject *obj = NULL;

    if (!PyArg_ParseTuple(args, "O", &obj))
        return NULL;

    if (!PyDateTime_Check(obj)) {
        PyErr_SetString(PyExc_ValueError, "Expected a datetime object.");
        return NULL;
    }

    PyDateTime_DateTime *datetime_obj = (PyDateTime_DateTime *)obj;
    int offset = 0;

    // TODO: Support all tzinfo subclasses by calling utcoffset()
    if (datetime_obj->hastzinfo) {
        if (Py_TYPE(datetime_obj->tzinfo) == &FixedOffset_type) {
            FixedOffset *tzinfo = (FixedOffset *)datetime_obj->tzinfo;
            offset = tzinfo->offset;
        } else {
            PyErr_SetString(PyExc_ValueError, "Only TZFixedOffset supported.");
            return NULL;
        }
    }

    date_time_struct dt = {
        {
            (datetime_obj->data[0] << 8) | datetime_obj->data[1],
            datetime_obj->data[2],
            datetime_obj->data[3],
            0, // wday, not needed
            1
        },
        {
            datetime_obj->data[4],
            datetime_obj->data[5],
            datetime_obj->data[6],
            (
                (datetime_obj->data[7] << 16) |\
                (datetime_obj->data[8] << 8) |\
                datetime_obj->data[9]
            ),
            offset,
            1
        },
        1
    };

    char datetime_string[33] = {0};
    _format_date_time(&dt, datetime_string);

    return PyUnicode_FromString(datetime_string);
}

static PyObject *from_timestamp(PyObject *self, PyObject *args, PyObject *kw) {
    double timestamp;
    PyObject *tz = Py_None;
    static char *keywords[] = {"timestamp", "tz", NULL};

    if (!PyArg_ParseTupleAndKeywords(args, kw, "d|O",
                                     keywords, &timestamp, &tz))
        return NULL;

    check_timestamp_platform_support(timestamp);
    if(PyErr_Occurred())
        return NULL;

    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};

    // TODO: Support all tzinfo subclasses by calling utcoffset()
    if (tz && tz != Py_None) {
        if (Py_TYPE(tz) != &FixedOffset_type) {
            PyErr_Format(PyExc_TypeError, "tz must be of type TZFixedOffset.");
            return NULL;
        } else {
            // Call gmtime based timestamp to datetime convertsion, offset provided
            _timestamp_to_date_time(
                timestamp, &dt, ((FixedOffset *)tz)->offset
            );
        }
    } else {
        // Call localtime based timestamp to datetime convertsion, no offset
        // provided, account for daylight saving
        _local_timestamp_to_date_time(timestamp, &dt);
    }

    if (!dt.ok) {
        PyErr_SetFromErrno(PyExc_OSError);
        return NULL;
    }

    check_date_time_struct(&dt);
    if(PyErr_Occurred())
        return NULL;

    return dtstruct_to_datetime_obj(&dt);
}

static PyObject *from_utctimestamp(PyObject *self, PyObject *args) {
    double timestamp;

    if (!PyArg_ParseTuple(args, "d", &timestamp))
        return NULL;

    check_timestamp_platform_support(timestamp);
    if(PyErr_Occurred())
        return NULL;

    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _timestamp_to_date_time(timestamp, &dt, 0);

    if (!dt.ok) {
        PyErr_SetFromErrno(PyExc_OSError);
        return NULL;
    }

    check_date_time_struct(&dt);
    if(PyErr_Occurred())
        return NULL;

    return dtstruct_to_datetime_obj(&dt);
}

static PyObject *utcnow_to_string(PyObject *self) {
    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _utcnow(&dt);

    char datetime_string[33] = {0};
    _format_date_time(&dt, datetime_string);

    return PyUnicode_FromString(datetime_string);
}

static PyObject *localnow_to_string(PyObject *self) {
    date_time_struct dt = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, 0};
    _localnow(&dt);

    char datetime_string[33] = {0};
    _format_date_time(&dt, datetime_string);

    return PyUnicode_FromString(datetime_string);
}

static PyMethodDef rfc3339_methods[] = {
    {
        "utcnow",
        (PyCFunction) utcnow,
        METH_NOARGS,
        PyDoc_STR("datetime aware object in UTC with current date and time.")
    },
    {
        "now",
        (PyCFunction) localnow,
        METH_NOARGS,
        PyDoc_STR(
            "datetime aware object in local timezone with current date and time."
        )
    },
    {
        "from_timestamp",
        (PyCFunction) from_timestamp,
        METH_VARARGS | METH_KEYWORDS,
        PyDoc_STR("timestamp[, tz] -> tz's local time from POSIX timestamp.")
    },
    {
        "from_utctimestamp",
        (PyCFunction)from_utctimestamp,
        METH_VARARGS,
        PyDoc_STR(
            "timestamp -> UTC datetime from a POSIX timestamp (like time.time())."
        )
    },
    {
        "from_rfc3339_string",
        (PyCFunction) from_rfc3339_string,
        METH_VARARGS,
        PyDoc_STR("Parse RFC3339 compliant date-time string.")
    },
    {
        "to_rfc3339_string",
        (PyCFunction) to_rfc3339_string,
        METH_VARARGS,
        PyDoc_STR("Serialize datetime to RFC3339 compliant date-time string.")
    },
    {
        "utcnow_to_string",
        (PyCFunction) utcnow_to_string,
        METH_NOARGS,
        PyDoc_STR("Current UTC date and time RFC3339 compliant date-time string.")
    },
    {
        "now_to_string",
        (PyCFunction) localnow_to_string,
        METH_NOARGS,
        PyDoc_STR("Local date and time RFC3339 compliant date-time string.")
    },
    {NULL}
};


static struct PyModuleDef rfc3339_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "medatetime.rfc3339",
    .m_size = -1,
    .m_methods = rfc3339_methods,
};

PyMODINIT_FUNC PyInit_rfc3339(void) {
    _get_local_utc_offset(); // call once to set local_utc_offset

    PyDateTime_IMPORT;
    if (PyDateTimeAPI == NULL)
        return NULL;

    zero_delta = PyDelta_FromDSU(0, 0, 0);
    if (zero_delta == NULL)
        return NULL;

    FixedOffset_type.tp_base = PyDateTimeAPI->TZInfoType;
    if (PyType_Ready(&FixedOffset_type) < 0)
        return NULL;

    PyObject *m = PyModule_Create(&rfc3339_module);
    if (m == NULL)
        return NULL;

    Py_INCREF(&FixedOffset_type);
    if (PyModule_AddObject(m, "TZFixedOffset", (PyObject *)&FixedOffset_type) < 0) {
        Py_DECREF(&FixedOffset_type);
        Py_DECREF(m);
        return NULL;
    }
    return m;
}
