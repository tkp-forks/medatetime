from datetime import UTC, datetime, timedelta
from math import ceil, floor

import pytest
from hypothesis import given, strategies as st

from medatetime import TZFixedOffset, fromtimestamp, utcfromtimestamp, utcnow

try:
    import udatetime
except ImportError:
    udatetime = None

MIN_TS = -62135596800  # 0001-01-01T00:00:00Z
MAX_TS = 253402300799  # 9999-12-31T23:59:59Z


def expected_utc(ts):
    # the same double arithmetic as the C code: truncate, then round the
    # microseconds half away from zero
    sec = int(ts)
    frac = (ts - sec) * 1e6
    us = floor(frac + 0.5) if frac >= 0 else ceil(frac - 0.5)
    return datetime(1970, 1, 1, tzinfo=UTC) + timedelta(seconds=sec, microseconds=us)


@given(st.floats(MIN_TS + 1, MAX_TS - 1))
def test_utcfromtimestamp(ts):
    # covers timestamps past 2038 (behavior change 7) and negative ones on
    # Windows (behavior change 5)
    assert utcfromtimestamp(ts) == expected_utc(ts)


@given(st.floats(MIN_TS + 86400, MAX_TS - 86400), st.integers(-1439, 1439))
def test_fromtimestamp_with_offset(ts, offset):
    result = fromtimestamp(ts, TZFixedOffset(offset))
    assert result == expected_utc(ts)
    assert result.utcoffset() == timedelta(minutes=offset)


def test_range_edges():
    assert utcfromtimestamp(MIN_TS) == datetime(1, 1, 1, tzinfo=UTC)
    assert utcfromtimestamp(MAX_TS + 0.5) == datetime(9999, 12, 31, 23, 59, 59, 500000, tzinfo=UTC)
    for ts in (MIN_TS - 1, MAX_TS + 1, 1e17):
        with pytest.raises(OSError):
            utcfromtimestamp(ts)
    with pytest.raises(OSError):
        fromtimestamp(MAX_TS, TZFixedOffset(60))
    with pytest.raises(OSError):
        fromtimestamp(MIN_TS, TZFixedOffset(-60))
    for ts in (float("nan"), float("inf"), 1e300):
        with pytest.raises(ValueError, match="timestamp out of range for platform time_t"):
            utcfromtimestamp(ts)


def test_int_and_bad_types():
    assert utcfromtimestamp(0) == datetime(1970, 1, 1, tzinfo=UTC)
    with pytest.raises(TypeError):
        utcfromtimestamp("0")
    with pytest.raises(TypeError, match="tz must be of type TZFixedOffset."):
        fromtimestamp(0, UTC)
    assert fromtimestamp(timestamp=0, tz=TZFixedOffset(60)).hour == 1
    assert fromtimestamp(0, tz=None).year in (1969, 1970)
    with pytest.raises(TypeError):
        fromtimestamp()  # ty: ignore[missing-argument]
    with pytest.raises(TypeError):
        fromtimestamp(0, None, 1)  # ty: ignore[too-many-positional-arguments]
    with pytest.raises(TypeError):
        fromtimestamp(0, zone=None)  # ty: ignore[unknown-argument]


def test_utcnow_resolution():
    # behavior change 3: Linux used a clock with 1 to 4 ms resolution
    assert len({utcnow() for _ in range(1000)}) > 10


def test_utcnow_close_to_stdlib():
    assert abs(utcnow() - datetime.now(UTC)) < timedelta(milliseconds=50)


@pytest.mark.skipif(udatetime is None, reason="udatetime is not installed")
# udatetime adds the offset before truncating to int, so stay a day inside int range
@given(st.floats(-(2**31) + 86400, 2**31 - 86400), st.integers(-1439, 1439))
def test_matches_udatetime(ts, offset):
    assert udatetime is not None
    assert utcfromtimestamp(ts) == udatetime.utcfromtimestamp(ts)
    result = fromtimestamp(ts, TZFixedOffset(offset))
    old = udatetime.fromtimestamp(ts, udatetime.TZFixedOffset(offset))
    assert result == old
    assert result.utcoffset() == old.utcoffset()
