#include <Python.h>
#include <datetime.h>
#include <structmember.h>

#include <stdio.h>
#include <string.h>

#include "core.h"

#define HOUR_IN_MINS 60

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

    if (self->cached) {
        PyErr_SetString(PyExc_TypeError, "cannot modify a shared TZFixedOffset");
        return -1;
    }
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

static PyObject *datetime_from_md(const md_datetime *dt) {
    PyObject *tz = tz_for_offset(dt->offset);
    if (tz == NULL)
        return NULL;

    PyObject *result = PyDateTimeAPI->DateTime_FromDateAndTime(
        dt->year, dt->month, dt->day, dt->hour, dt->minute, dt->second, dt->usec, tz, PyDateTimeAPI->DateTimeType
    );
    Py_DECREF(tz);
    return result;
}

/* UTC now; cannot fail for any clock value inside years 1..9999 */
static void utc_now(md_datetime *dt) {
    int64_t sec;
    int32_t nsec;
    md_now(&sec, &nsec);
    md_from_unix(sec, nsec / 1000, 0, dt);
}

static PyObject *utcnow(PyObject *self, PyObject *Py_UNUSED(ignored)) {
    md_datetime dt;
    utc_now(&dt);
    return datetime_from_md(&dt);
}

static void local_now(md_datetime *dt) {
    int64_t sec;
    int32_t nsec;
    md_now(&sec, &nsec);
    int offset;
    if (md_local_offset_now(sec, &offset) < 0)
        offset = 0;
    md_from_unix(sec, nsec / 1000, offset, dt);
}

static PyObject *localnow(PyObject *self, PyObject *Py_UNUSED(ignored)) {
    md_datetime dt;
    local_now(&dt);
    return datetime_from_md(&dt);
}

static PyObject *from_rfc3339_string(PyObject *self, PyObject *arg) {
    if (!PyUnicode_Check(arg)) {
        PyErr_Format(PyExc_TypeError, "argument must be str, not %.200s", Py_TYPE(arg)->tp_name);
        return NULL;
    }

    Py_ssize_t n;
    const char *s = PyUnicode_AsUTF8AndSize(arg, &n);
    if (s == NULL)
        return NULL;
    if (memchr(s, 0, (size_t)n) != NULL) {
        PyErr_SetString(PyExc_ValueError, "embedded null character");
        return NULL;
    }

    md_datetime dt;
    switch (md_parse(s, (size_t)n, &dt)) {
    case MD_OK:
        return datetime_from_md(&dt);
    case MD_DATE_INVALID:
        PyErr_SetString(PyExc_ValueError, "Invalid RFC3339 date-time string. Date invalid.");
        return NULL;
    default:
        PyErr_SetString(PyExc_ValueError, "Invalid RFC3339 date-time string. Time invalid.");
        return NULL;
    }
}

static PyObject *format_to_str(const md_datetime *dt) {
    PyObject *result = PyUnicode_New(32, 127);
    if (result == NULL)
        return NULL;
    md_format(dt, (char *)PyUnicode_1BYTE_DATA(result));
    return result;
}

static PyObject *to_rfc3339_string(PyObject *self, PyObject *obj) {
    if (!PyDateTime_Check(obj)) {
        PyErr_SetString(PyExc_ValueError, "Expected a datetime object.");
        return NULL;
    }

    int offset = 0;
    // TODO: Support all tzinfo subclasses by calling utcoffset()
    if (((PyDateTime_DateTime *)obj)->hastzinfo) {
        PyObject *tz = ((PyDateTime_DateTime *)obj)->tzinfo;
        if (Py_TYPE(tz) != &FixedOffset_type) {
            PyErr_SetString(PyExc_ValueError, "Only TZFixedOffset supported.");
            return NULL;
        }
        offset = ((FixedOffset *)tz)->offset;
        if (offset < -CACHED_OFFSETS || offset > CACHED_OFFSETS) {
            PyErr_SetString(PyExc_ValueError, "offset must be strictly between -24:00 and +24:00");
            return NULL;
        }
    }

    md_datetime dt = {
        PyDateTime_GET_YEAR(obj), PyDateTime_GET_MONTH(obj), PyDateTime_GET_DAY(obj),
        PyDateTime_DATE_GET_HOUR(obj), PyDateTime_DATE_GET_MINUTE(obj), PyDateTime_DATE_GET_SECOND(obj),
        PyDateTime_DATE_GET_MICROSECOND(obj), offset
    };
    return format_to_str(&dt);
}

static int split_timestamp(PyObject *obj, int64_t *sec, int32_t *usec) {
    double ts = PyFloat_AsDouble(obj);
    if (ts == -1.0 && PyErr_Occurred())
        return -1;
    if (md_split_timestamp(ts, sec, usec) < 0) {
        PyErr_SetString(PyExc_ValueError, "timestamp out of range for platform time_t");
        return -1;
    }
    return 0;
}

static PyObject *datetime_from_unix(int64_t sec, int32_t usec, int offset) {
    md_datetime dt;
    if (md_from_unix(sec, usec, offset, &dt) < 0) {
        PyErr_SetString(PyExc_OSError, "timestamp out of range for datetime");
        return NULL;
    }
    return datetime_from_md(&dt);
}

static PyObject *from_timestamp(PyObject *self, PyObject *const *args, Py_ssize_t nargs, PyObject *kwnames) {
    PyObject *timestamp = NULL, *tz = NULL;

    if (nargs > 2) {
        PyErr_Format(PyExc_TypeError, "from_timestamp() takes at most 2 arguments (%zd given)", nargs);
        return NULL;
    }
    if (nargs > 0)
        timestamp = args[0];
    if (nargs > 1)
        tz = args[1];

    Py_ssize_t nkw = kwnames == NULL ? 0 : PyTuple_GET_SIZE(kwnames);
    for (Py_ssize_t i = 0; i < nkw; i++) {
        PyObject *key = PyTuple_GET_ITEM(kwnames, i);
        PyObject **slot;
        if (PyUnicode_CompareWithASCIIString(key, "timestamp") == 0) {
            slot = &timestamp;
        } else if (PyUnicode_CompareWithASCIIString(key, "tz") == 0) {
            slot = &tz;
        } else {
            PyErr_Format(PyExc_TypeError, "from_timestamp() got an unexpected keyword argument '%U'", key);
            return NULL;
        }
        if (*slot != NULL) {
            PyErr_Format(PyExc_TypeError, "from_timestamp() got multiple values for argument '%U'", key);
            return NULL;
        }
        *slot = args[nargs + i];
    }

    if (timestamp == NULL) {
        PyErr_SetString(PyExc_TypeError, "from_timestamp() missing required argument 'timestamp' (pos 1)");
        return NULL;
    }

    int64_t sec;
    int32_t usec;
    if (split_timestamp(timestamp, &sec, &usec) < 0)
        return NULL;

    // TODO: Support all tzinfo subclasses by calling utcoffset()
    if (tz != NULL && tz != Py_None) {
        if (Py_TYPE(tz) != &FixedOffset_type) {
            PyErr_SetString(PyExc_TypeError, "tz must be of type TZFixedOffset.");
            return NULL;
        }
        return datetime_from_unix(sec, usec, ((FixedOffset *)tz)->offset);
    }

    // local time, accounts for daylight saving
    int offset;
    if (md_local_offset(sec, &offset) < 0) {
        PyErr_SetString(PyExc_OSError, "timestamp out of range for platform localtime()");
        return NULL;
    }
    return datetime_from_unix(sec, usec, offset);
}

static PyObject *from_utctimestamp(PyObject *self, PyObject *arg) {
    int64_t sec;
    int32_t usec;
    if (split_timestamp(arg, &sec, &usec) < 0)
        return NULL;
    return datetime_from_unix(sec, usec, 0);
}

static PyObject *utcnow_to_string(PyObject *self, PyObject *Py_UNUSED(ignored)) {
    md_datetime dt;
    utc_now(&dt);
    return format_to_str(&dt);
}

static PyObject *localnow_to_string(PyObject *self, PyObject *Py_UNUSED(ignored)) {
    md_datetime dt;
    local_now(&dt);
    return format_to_str(&dt);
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
        (PyCFunction)(void (*)(void)) from_timestamp,
        METH_FASTCALL | METH_KEYWORDS,
        PyDoc_STR("timestamp[, tz] -> tz's local time from POSIX timestamp.")
    },
    {
        "from_utctimestamp",
        (PyCFunction)from_utctimestamp,
        METH_O,
        PyDoc_STR(
            "timestamp -> UTC datetime from a POSIX timestamp (like time.time())."
        )
    },
    {
        "from_rfc3339_string",
        (PyCFunction) from_rfc3339_string,
        METH_O,
        PyDoc_STR("Parse RFC3339 compliant date-time string.")
    },
    {
        "to_rfc3339_string",
        (PyCFunction) to_rfc3339_string,
        METH_O,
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
