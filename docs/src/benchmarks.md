# Benchmarks

The suite in `benchmarks/test_rfc3339.py` times each `medatetime` operation
against the closest standard library call:

| Operation          | `datetime`                        | `medatetime`                     |
| ------------------ | --------------------------------- | -------------------------------- |
| `parse`            | `datetime.fromisoformat(s)`       | `medatetime.from_string(s)`      |
| `format`           | `dt.isoformat()`                  | `medatetime.to_string(dt)`       |
| `utcnow`           | `datetime.now(UTC)`               | `medatetime.utcnow()`            |
| `now`              | `datetime.now(local)`             | `medatetime.now()`               |
| `utcnow_to_string` | `datetime.now(UTC).isoformat()`   | `medatetime.utcnow_to_string()`  |
| `now_to_string`    | `datetime.now(local).isoformat()` | `medatetime.now_to_string()`     |
| `fromtimestamp`    | `datetime.fromtimestamp(t)`       | `medatetime.fromtimestamp(t)`    |
| `utcfromtimestamp` | `datetime.fromtimestamp(t, UTC)`  | `medatetime.utcfromtimestamp(t)` |

`local` is the machine's current UTC offset as a fixed-offset timezone.

## Comparison with the standard library

Each row divides the `medatetime` median by the `datetime` median for the same
operation in the latest recorded run. A ratio below 1 means `medatetime` is faster.

```{benched-comparison} ../../benchmarks/results
---
baseline: implementation=datetime
---
```

## History

```{benched} ../../benchmarks/results
---
view: trend
metric: median
x-axis: time
---
```

## Recording results

Results are recorded with [benched](https://github.com/1kbgz/benched) and committed
under `benchmarks/results`. To run the suite and add a run to the history:

```bash
make benchmark
```

`make benchmark-quick` runs fewer rounds for a quick check, and `make benchmark-view`
builds the interactive report and opens it in a browser.
