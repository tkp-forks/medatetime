import os
import subprocess
import sys
from datetime import datetime

import pytest

from medatetime import from_string, now, now_to_string


def run_with_tz(tz, code):
    if not os.path.exists(f"/usr/share/zoneinfo/{tz}"):
        pytest.skip(f"no tz data for {tz}")
    return subprocess.run([sys.executable, "-c", code], env={**os.environ, "TZ": tz}, capture_output=True, text=True, check=True).stdout


def test_now_matches_stdlib():
    local = datetime.now().astimezone().utcoffset()
    assert now().utcoffset() == local
    assert from_string(now_to_string()).utcoffset() == local


@pytest.mark.skipif(sys.platform == "win32", reason="TZ is POSIX")
@pytest.mark.parametrize(
    "tz, ts, minutes",
    [
        ("America/New_York", 1468846706, -240),  # July, daylight saving time
        ("America/New_York", 1453125506, -300),  # January
        ("Asia/Kathmandu", 1468846706, 345),
        ("Europe/Paris", -2208988800, 9),  # 1900, local mean time +0:09:21 rounds to +00:09
    ],
)
def test_fromtimestamp_local(tz, ts, minutes):
    # behavior change 1: the local offset is part of the result
    out = run_with_tz(tz, f"import medatetime as m; d = m.fromtimestamp({ts}); print(d.utcoffset().total_seconds() // 60, d.timestamp())")
    assert out.split() == [f"{float(minutes)}", f"{float(ts)}"]


@pytest.mark.skipif(sys.platform == "win32", reason="TZ is POSIX")
def test_now_offset_follows_tz():
    # behavior change 2: the offset comes from the current TZ
    out = run_with_tz("Asia/Kathmandu", "import medatetime as m; print(m.now().utcoffset().total_seconds() // 60)")
    assert out.strip() == "345.0"
