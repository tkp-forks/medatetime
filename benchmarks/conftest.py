import pytest


@pytest.hookimpl(tryfirst=True)
def pytest_configure(config):
    # Most calls take about 40 ns, one tick of the macOS timer. Without a
    # warmup, one slow first call can calibrate a benchmark to a single
    # iteration per round, which rounds every sample to whole ticks.
    config.option.benchmark_warmup = True
