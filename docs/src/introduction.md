# Introduction

Handling date-times is a painful act because of the sheer endless amount
of formats used by people. Luckily there are a couple of specified standards
out there like [ISO 8601](https://en.wikipedia.org/wiki/ISO_8601). But even
ISO 8601 leaves too many options on how to define date and time. That's why I
encourage using the [RFC3339](https://www.ietf.org/rfc/rfc3339.txt) specified
date-time format.

`medatetime` speeds up `datetime` object instantiation, serialization and
deserialization of RFC3339 date-time strings. See [Benchmarks](benchmarks.md)
for measurements against the standard library. `medatetime` is using Python's
[datetime class](https://docs.python.org/3/library/datetime.html) under the
hood and code already using `datetime` should be able to easily switch to
`medatetime`. All `datetime` objects created by `medatetime` are
timezone-aware. The timezones that `medatetime` uses are fixed-offset
timezones, meaning that they don't observe daylight savings time (DST), and
thus return a fixed offset from UTC all year round.

|         | Support | Performance optimized | Implementation |
| ------- | :-----: | :-------------------: | -------------- |
| CPython |   Yes   |          Yes          | C              |
| PyPy    |   Yes   |          Yes          | Pure Python    |

The PyPy implementation is the original pure Python code from `udatetime`. It
does not include the behavior changes listed in the README.

```python
>>> medatetime.from_string("2016-07-15T12:33:20.123000+02:00")
datetime.datetime(2016, 7, 15, 12, 33, 20, 123000, tzinfo=+02:00)

>>> dt = medatetime.from_string("2016-07-15T12:33:20.123000+02:00")
>>> medatetime.to_string(dt)
'2016-07-15T12:33:20.123000+02:00'

>>> medatetime.now()
datetime.datetime(2016, 7, 29, 10, 15, 24, 472467, tzinfo=+02:00)

>>> medatetime.utcnow()
datetime.datetime(2016, 7, 29, 8, 15, 36, 184762, tzinfo=+00:00)

>>> medatetime.now_to_string()
'2016-07-29T10:15:46.641233+02:00'

>>> medatetime.utcnow_to_string()
'2016-07-29T08:15:56.129798+00:00'

>>> medatetime.to_string(medatetime.utcnow() - timedelta(hours=6))
'2016-07-29T02:16:05.770358+00:00'

>>> medatetime.fromtimestamp(time.time())
datetime.datetime(2016, 7, 30, 17, 45, 1, 536586, tzinfo=+02:00)

>>> medatetime.utcfromtimestamp(time.time())
datetime.datetime(2016, 8, 1, 10, 14, 53, tzinfo=+00:00)
```

## Installation

```bash
pip install medatetime
```

Wheels are published for Linux, macOS, and Windows. Building from source needs
a C compiler and the header files of your Python installation.

## Why RFC3339

The RFC3339 specification has the following advantages:

- Defined date, time, timezone, date-time format
- 4 digit year
- Fractional seconds
- Human readable
- No redundant information like weekday name
- Simple specification, easily machine readable

### RFC3339 format specification

```
date-fullyear   = 4DIGIT
date-month      = 2DIGIT  ; 01-12
date-mday       = 2DIGIT  ; 01-28, 01-29, 01-30, 01-31 based on
                          ; month/year
time-hour       = 2DIGIT  ; 00-23
time-minute     = 2DIGIT  ; 00-59
time-second     = 2DIGIT  ; 00-58, 00-59, 00-60 based on leap second
                          ; rules
time-secfrac    = "." 1*DIGIT
time-numoffset  = ("+" / "-") time-hour ":" time-minute
time-offset     = "Z" / time-numoffset

partial-time    = time-hour ":" time-minute ":" time-second [time-secfrac]

full-date       = date-fullyear "-" date-month "-" date-mday
full-time       = partial-time time-offset

date-time       = full-date "T" full-time
```

`medatetime` specific format addons:

- time-secfrac from 1DIGIT up to 6DIGIT
- time-secfrac will be normalized to microseconds
- time-offset is optional. Missing time-offset will be treated as UTC.
- spaces will be eliminated

## Why in C?

Since Python 3.11, `datetime.fromisoformat` is written in C, so the standard
library is no longer slow at parsing. `medatetime` is faster because it does
less work for each call. It parses a string in one pass over its UTF-8 buffer
without copying it, reuses one tzinfo object for each UTC offset instead of
creating a `timedelta` and a `timezone` for every result, and writes formatted
strings directly into the new `str`. Accepting a single format is what allows
one pass over a fixed layout. See [Benchmarks](benchmarks.md) for the
measurements.
