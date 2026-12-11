import re
from datetime import UTC, datetime, timedelta, timezone

import pytest
from hypothesis import given, strategies as st

from medatetime import TZFixedOffset, from_string, to_string, utcnow_to_string

try:
    import udatetime
except ImportError:
    udatetime = None


@given(st.datetimes(), st.integers(-1439, 1439) | st.none())
def test_matches_stdlib(naive, offset):
    dt = naive if offset is None else naive.replace(tzinfo=TZFixedOffset(offset))
    expected = naive.replace(tzinfo=timezone(timedelta(minutes=offset or 0))).isoformat(timespec="microseconds")
    assert to_string(dt) == expected


def test_negative_sub_hour_offset():
    assert to_string(from_string("2016-07-18T12:58:26-00:30")) == "2016-07-18T12:58:26.000000-00:30"


def test_rejects():
    with pytest.raises(ValueError, match="Expected a datetime object."):
        to_string("2016-07-18")
    with pytest.raises(ValueError, match="Only TZFixedOffset supported."):
        to_string(datetime.now(UTC))


def test_utcnow_to_string_shape():
    assert re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{6}\+00:00", utcnow_to_string())


@pytest.mark.skipif(udatetime is None, reason="udatetime is not installed")
@given(st.datetimes(), st.integers(-1439, 1439))
def test_matches_udatetime(naive, offset):
    assert udatetime is not None
    old = udatetime.to_string(naive.replace(tzinfo=udatetime.TZFixedOffset(offset)))
    assert to_string(naive.replace(tzinfo=TZFixedOffset(offset))) == old


def test_offset_outside_a_day():
    # datetime itself rejects these offsets as soon as utcoffset() is called
    for offset in (1440, -1440, 10000, -(2**31)):
        with pytest.raises(ValueError):
            to_string(datetime(2016, 7, 18, tzinfo=TZFixedOffset(offset)))
