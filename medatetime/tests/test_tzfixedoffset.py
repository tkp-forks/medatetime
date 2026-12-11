import copy
import pickle
from datetime import timedelta

import pytest

from medatetime import TZFixedOffset, from_string, fromtimestamp

# pickled by the C extension before results shared TZFixedOffset instances
OLD_PICKLE_TZ = (
    b"\x80\x05\x95:\x00\x00\x00\x00\x00\x00\x00\x8c\x12medatetime.rfc3339\x94\x8c\rTZFixedOffset\x94\x93\x94)R\x94}\x94\x8c\x06offset\x94KZsb."
)
OLD_PICKLE_DT = (
    b"\x80\x05\x95f\x00\x00\x00\x00\x00\x00\x00\x8c\x08datetime\x94\x8c\x08datetime\x94\x93\x94C\n\x07\xe0\x07\x12\x0c:\x1a\x07j\t\x94"
    b"\x8c\x12medatetime.rfc3339\x94\x8c\rTZFixedOffset\x94\x93\x94)R\x94}\x94\x8c\x06offset\x94J\x88\xff\xff\xffsb\x86\x94R\x94."
)


def test_default_and_keyword():
    # behavior change 6: the argument used to be left uninitialized
    assert TZFixedOffset().offset == 0
    assert TZFixedOffset(offset=120).offset == 120
    assert TZFixedOffset(-90).offset == -90


def test_offset_read_only():
    # behavior change 8
    with pytest.raises(AttributeError):
        TZFixedOffset(60).offset = 30


def test_results_share_instances():
    # behavior change 8
    a = from_string("2016-07-18T12:58:26+02:00")
    b = from_string("2017-01-01T00:00:00+02:00")
    assert a.tzinfo is b.tzinfo
    assert TZFixedOffset(120) is not a.tzinfo


def test_setstate_refuses_cached_instance():
    tz = from_string("2016-07-18T12:58:26Z").tzinfo
    with pytest.raises(TypeError):
        tz.__setstate__({"offset": 60})
    assert tz.utcoffset(None) == timedelta(0)


def test_old_pickles_load():
    assert pickle.loads(OLD_PICKLE_TZ).offset == 90
    dt = pickle.loads(OLD_PICKLE_DT)
    assert dt == from_string("2016-07-18T12:58:26.485897-02:00")
    assert dt.utcoffset() == timedelta(hours=-2)
    assert from_string("2016-07-18T12:58:26-02:00").tzinfo.offset == -120


def test_pickle_round_trip():
    dt = from_string("2016-07-18T12:58:26.485897+05:30")
    for protocol in range(2, pickle.HIGHEST_PROTOCOL + 1):
        assert pickle.loads(pickle.dumps(TZFixedOffset(-330), protocol)).offset == -330
        assert pickle.loads(pickle.dumps(dt, protocol)) == dt
        assert pickle.loads(pickle.dumps(dt, protocol)).utcoffset() == timedelta(hours=5, minutes=30)


def test_repr_tzname_utcoffset_dst():
    tz = TZFixedOffset(-90)
    assert repr(tz) == str(tz) == tz.tzname(None) == "-01:30"
    assert tz.utcoffset(None) == timedelta(minutes=-90)
    assert tz.dst(None) == timedelta(0)


def test_deepcopy_is_new_object():
    tz = from_string("2016-07-18T12:58:26+02:00").tzinfo
    c = copy.deepcopy(tz)
    assert c is not tz
    assert c.offset == 120


def test_fromtimestamp_out_of_cache_range_offset():
    dt = fromtimestamp(0, TZFixedOffset(1439))
    assert dt.utcoffset() == timedelta(minutes=1439)
    with pytest.raises(ValueError):
        fromtimestamp(0, TZFixedOffset(5000)).utcoffset()


def test_init_refuses_cached_instance():
    tz = from_string("2016-07-18T12:58:26+02:00").tzinfo
    with pytest.raises(TypeError):
        tz.__init__(7)
    assert from_string("2016-07-18T12:58:26+02:00").utcoffset() == timedelta(hours=2)
