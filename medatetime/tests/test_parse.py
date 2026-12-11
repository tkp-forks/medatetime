import json
import re
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

import pytest
from hypothesis import given, settings, strategies as st

from medatetime import from_string

try:
    import udatetime
except ImportError:
    udatetime = None

CORPUS = json.loads((Path(__file__).parent / "corpus.json").read_text(encoding="utf-8"))

# the accepted grammar, applied after spaces are removed
GRAMMAR = re.compile(r"^(\d{4})-(\d{2})-(\d{2})[Tt](\d{2}):(\d{2}):(\d{2})(?:\.(\d{1,6}))?([Zz]|[+-]\d{2}:\d{2})?$", re.ASCII)


def expected(s):
    """The datetime a string must parse to, or None if it must be rejected."""
    m = GRAMMAR.match(s.replace(" ", ""))
    if not m:
        return None
    y, mo, d, h, mi, sec, frac, off = m.groups()
    try:
        date(int(y), int(mo), int(d))
    except ValueError:
        return None
    if int(h) > 23 or int(mi) > 59 or int(sec) > 59:
        return None
    offset = 0
    if off and off[0] in "+-":
        if int(off[1:3]) > 23 or int(off[4:6]) > 59:
            return None
        offset = (int(off[1:3]) * 60 + int(off[4:6])) * (-1 if off[0] == "-" else 1)
    us = int((frac or "0").ljust(6, "0"))
    return datetime(int(y), int(mo), int(d), int(h), int(mi), int(sec), us, timezone(timedelta(minutes=offset)))


@st.composite
def valid_strings(draw):
    dt = draw(st.datetimes())
    # strftime("%Y") does not zero-pad years before 1000 on glibc
    s = f"{dt.year:04d}-{dt.month:02d}-{dt.day:02d}{draw(st.sampled_from('Tt'))}{dt.hour:02d}:{dt.minute:02d}:{dt.second:02d}"
    digits = draw(st.integers(0, 6))
    if digits:
        s += "." + f"{dt.microsecond:06d}"[:digits]
    kind = draw(st.sampled_from(["none", "Z", "z", "offset"]))
    if kind == "offset":
        minutes = draw(st.integers(-1439, 1439))
        s += f"{'-' if minutes < 0 else '+'}{abs(minutes) // 60:02d}:{abs(minutes) % 60:02d}"
    elif kind != "none":
        s += kind
    for _ in range(draw(st.integers(0, 3))):
        i = draw(st.integers(0, len(s)))
        s = s[:i] + " " + s[i:]
    return s


@st.composite
def mutated(draw, strings):
    s = draw(strings)
    for _ in range(draw(st.integers(1, 3))):
        i = draw(st.integers(0, max(len(s) - 1, 0)))
        c = draw(st.sampled_from("0123456789-:.TtZz+ x"))
        op = draw(st.sampled_from(["replace", "insert", "delete"]))
        s = {"replace": s[:i] + c + s[i + 1 :], "insert": s[:i] + c + s[i:], "delete": s[:i] + s[i + 1 :]}[op]
    return s


def stdlib_form(s):
    """Rewrite a valid string in a form datetime.fromisoformat accepts on every supported version."""
    s = s.replace(" ", "").replace("t", "T").replace("z", "Z")
    m = GRAMMAR.match(s)
    assert m is not None
    frac, off = m.group(7), m.group(8)
    head = s[:19]
    tail = "+00:00" if off in (None, "Z") else off
    return f"{head}.{(frac or '').ljust(6, '0')}{tail}"


@pytest.mark.parametrize("case", CORPUS, ids=lambda c: repr(c["input"]))
def test_corpus(case):
    if "error" in case:
        with pytest.raises(ValueError, match=f"{case['error'].capitalize()} invalid"):
            from_string(case["input"])
    else:
        y, mo, d, h, mi, s, us, off = case["expect"]
        result = from_string(case["input"])
        assert result == datetime(y, mo, d, h, mi, s, us, timezone(timedelta(minutes=off)))
        assert result.utcoffset() == timedelta(minutes=off)


def test_argument_types():
    for bad in (b"2016-07-18T12:58:26Z", None, 1):
        with pytest.raises(TypeError):
            from_string(bad)
    with pytest.raises(ValueError, match="embedded null"):
        from_string("2016-07-18T12:58:26Z\x00")


@given(valid_strings())
def test_matches_stdlib(s):
    result = from_string(s)
    assert result == datetime.fromisoformat(stdlib_form(s))
    assert result.utcoffset() == datetime.fromisoformat(stdlib_form(s)).utcoffset()


@pytest.mark.skipif(udatetime is None, reason="udatetime is not installed")
@settings(max_examples=3000)
@given(st.one_of(valid_strings(), mutated(valid_strings()), st.text(max_size=40)))
def test_matches_udatetime(s):
    assert udatetime is not None
    if "\x00" in s:
        return
    want = expected(s)
    try:
        old = udatetime.from_string(s)
    except ValueError:
        old = None
    if want is None:
        # udatetime may still return a value here, from sscanf accepting a
        # sign or a short field (behavior change 4)
        with pytest.raises(ValueError):
            from_string(s)
        return
    result = from_string(s)
    assert result == want
    assert result.utcoffset() == want.utcoffset()
    assert old is not None
    # udatetime scales the fraction with pow() under -Ofast, which can come out
    # just below the exact value and truncate to 1 µs less on some compilers
    assert old.replace(microsecond=0) == result.replace(microsecond=0)
    assert result.microsecond - old.microsecond in (0, 1)
    assert old.utcoffset() == result.utcoffset()
