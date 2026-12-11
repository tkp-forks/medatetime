# medatetime

Fast RFC3339 compliant date-time library

[![Build Status](https://github.com/tkp-forks/medatetime/actions/workflows/build.yaml/badge.svg?branch=main&event=push)](https://github.com/tkp-forks/medatetime/actions/workflows/build.yaml)
[![codecov](https://codecov.io/gh/tkp-forks/medatetime/branch/main/graph/badge.svg)](https://codecov.io/gh/tkp-forks/medatetime)
[![License](https://img.shields.io/github/license/tkp-forks/medatetime)](https://github.com/tkp-forks/medatetime)
[![PyPI](https://img.shields.io/pypi/v/medatetime.svg)](https://pypi.python.org/pypi/medatetime)

## Overview

`medatetime` is a fork of [`udatetime`](https://github.com/freach/udatetime) with the following changes applied:

- faster clock for `utcnow()`, with microseconds support ([#36](https://github.com/freach/udatetime/pull/36))
- fixes for deepcopy and pickle ([#37](https://github.com/freach/udatetime/pull/37))

> [!NOTE]
> This library was generated using [copier](https://copier.readthedocs.io/en/stable/) from the [Base Python Project Template repository](https://github.com/python-project-templates/base).
