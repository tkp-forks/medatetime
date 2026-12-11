from datetime import UTC, datetime
from time import time

import pytest

import medatetime

RFC3339_DATE_TIME = "2016-07-18T12:58:26.485897+02:00"
DATE_TIME = medatetime.from_string(RFC3339_DATE_TIME)
DATE_TIME_NEGATIVE = medatetime.from_string("2016-07-18T12:58:26.485897-02:30")
TIMESTAMP = time()
LOCAL = datetime.now().astimezone().tzinfo

# each operation maps an implementation to its closest equivalent call
OPERATIONS = {
    "parse": {
        "datetime": lambda: datetime.fromisoformat(RFC3339_DATE_TIME),
        "medatetime": lambda: medatetime.from_string(RFC3339_DATE_TIME),
    },
    "parse_z": {
        "datetime": lambda: datetime.fromisoformat("2016-07-18T12:58:26.485897Z"),
        "medatetime": lambda: medatetime.from_string("2016-07-18T12:58:26.485897Z"),
    },
    "parse_seconds": {
        "datetime": lambda: datetime.fromisoformat("2016-07-18T12:58:26Z"),
        "medatetime": lambda: medatetime.from_string("2016-07-18T12:58:26Z"),
    },
    "parse_naive": {
        "datetime": lambda: datetime.fromisoformat("2016-07-18T12:58:26.485897"),
        "medatetime": lambda: medatetime.from_string("2016-07-18T12:58:26.485897"),
    },
    "format": {
        "datetime": lambda: DATE_TIME.isoformat(),
        "medatetime": lambda: medatetime.to_string(DATE_TIME),
    },
    "format_negative": {
        "datetime": lambda: DATE_TIME_NEGATIVE.isoformat(),
        "medatetime": lambda: medatetime.to_string(DATE_TIME_NEGATIVE),
    },
    "utcnow": {
        "datetime": lambda: datetime.now(UTC),
        "medatetime": medatetime.utcnow,
    },
    "now": {
        "datetime": lambda: datetime.now(LOCAL),
        "medatetime": medatetime.now,
    },
    "utcnow_to_string": {
        "datetime": lambda: datetime.now(UTC).isoformat(),
        "medatetime": medatetime.utcnow_to_string,
    },
    "now_to_string": {
        "datetime": lambda: datetime.now(LOCAL).isoformat(),
        "medatetime": medatetime.now_to_string,
    },
    "fromtimestamp": {
        "datetime": lambda: datetime.fromtimestamp(TIMESTAMP),
        "medatetime": lambda: medatetime.fromtimestamp(TIMESTAMP),
    },
    "utcfromtimestamp": {
        "datetime": lambda: datetime.fromtimestamp(TIMESTAMP, UTC),
        "medatetime": lambda: medatetime.utcfromtimestamp(TIMESTAMP),
    },
}


@pytest.mark.parametrize("implementation", ["datetime", "medatetime"])
@pytest.mark.parametrize("operation", list(OPERATIONS))
def test_rfc3339(benchmark, operation, implementation):
    benchmark(OPERATIONS[operation][implementation])
