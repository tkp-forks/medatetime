# medatetime

Fast RFC3339 compliant date-time library

[![Build Status](https://github.com/tkp-forks/medatetime/actions/workflows/build.yaml/badge.svg?branch=main&event=push)](https://github.com/tkp-forks/medatetime/actions/workflows/build.yaml)
[![codecov](https://codecov.io/gh/tkp-forks/medatetime/branch/main/graph/badge.svg)](https://codecov.io/gh/tkp-forks/medatetime)
[![License](https://img.shields.io/github/license/tkp-forks/medatetime)](https://github.com/tkp-forks/medatetime)
[![PyPI](https://img.shields.io/pypi/v/medatetime.svg)](https://pypi.python.org/pypi/medatetime)

## Overview

`medatetime` started as a fork of [`udatetime`](https://github.com/freach/udatetime) and no longer tracks it.
It keeps the `udatetime` API, with a rewritten C extension that is faster than the standard library for every
operation. See the [benchmarks](docs/src/benchmarks.md) for measurements.

Differences from `udatetime`:

- `fromtimestamp(t)` without a `tz` labels the local time with the local UTC offset instead of `+00:00`.
- `now()` and `now_to_string()` follow daylight saving changes in a running process and report the local offset on Windows.
- `utcnow()` and `now()` read a clock with microsecond resolution on Linux, which used a clock with 1 to 4 ms resolution.
- `from_string` rejects signed or short numeric fields such as `+016-07-18T...`, `T1:58:26Z` and `+2:00`. Spaces are still ignored.
- Timestamps more than 12 hours before 1970 work on Windows, and timestamps from 2038 on give correct microseconds.
- `TZFixedOffset()` defaults to an offset of 0 and accepts `offset` as a keyword.
- `TZFixedOffset.offset` is read-only, and results share one `TZFixedOffset` instance for each offset.
- `deepcopy` and pickling of `TZFixedOffset` work ([#37](https://github.com/freach/udatetime/pull/37)).

> [!NOTE]
> This library was generated using [copier](https://copier.readthedocs.io/en/stable/) from the [Base Python Project Template repository](https://github.com/python-project-templates/base).
