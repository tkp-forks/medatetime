#########
# BUILD #
#########
.PHONY: develop
develop:  ## setup project for development
	python -m pip install -e .[develop]

.PHONY: build-py build-cpp build
build-py:
	python -m build -w -n

build-cpp:
	python -m hatchling build --hooks-only

build: build-cpp build-py  ## build the project

.PHONY: install
install:  ## install python library
	python -m pip install .

#########
# LINTS #
#########
.PHONY: lint-py lint-cpp lint-docs lint lints
lint-py:  ## run python linter with ruff
	python -m ruff check medatetime benchmarks
	python -m ruff format --check medatetime benchmarks

lint-cpp:  ## run cpp linter
	clang-format --dry-run -Werror -i -style=file `find ./cpp -name "*.*pp"`

lint-docs:  ## lint docs with mdformat and codespell
	python -m mdformat --check README.md $(wildcard docs/src) 
	python -m codespell_lib README.md $(wildcard docs/src) 

lint: lint-py  ## run project linters

# alias
lints: lint

.PHONY: fix-py fix-cpp fix format
fix-py:  ## fix python formatting with ruff
	python -m ruff check --fix medatetime benchmarks
	python -m ruff format medatetime benchmarks

fix-cpp:  ## fix cpp formatting
	clang-format -i -style=file `find ./cpp -name "*.*pp"`

fix-docs:  ## autoformat docs with mdformat and codespell
	python -m mdformat README.md $(wildcard docs/src) 
	python -m codespell_lib --write README.md $(wildcard docs/src) 

fix: fix-py fix-docs  ## run project autoformatters

# alias
format: fix

################
# Other Checks #
################
.PHONY: check-dist check-types checks check

check-dist:  ## check python sdist and wheel with check-dist
	check-dist -v

check-types:  ## check python types with ty
	python -m ty check

checks: check-dist check-types

# alias
check: checks

#########
# TESTS #
#########
.PHONY: test-py tests-py coverage-py
test-py:  ## run python tests
	python -m pytest -v medatetime/tests

# alias
tests-py: test-py

coverage-py:  ## run python tests and collect test coverage
	python -m pytest -v medatetime/tests --cov=medatetime --cov-report term-missing --cov-report xml

.PHONY: test coverage tests
test: test-py  ## run all tests

coverage: coverage-py  ## run all tests and collect test coverage

# alias
tests: test

FUZZ_SECONDS ?= 60
.PHONY: fuzz
fuzz:  ## fuzz the parser under ASan and UBSan
	python -c "import json, pathlib; d = pathlib.Path('build/fuzz-corpus'); d.mkdir(parents=True, exist_ok=True); [(d / str(i)).write_bytes(c['input'].encode()) for i, c in enumerate(json.load(open('medatetime/tests/corpus.json', encoding='utf-8')))]"
ifeq ($(shell uname),Darwin)
	clang -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all cpp/medatetime/fuzz/driver.c cpp/medatetime/fuzz/fuzz_parse.c cpp/medatetime/core.c -o build/fuzz_parse
	./build/fuzz_parse build/fuzz-corpus 2000000
else
	clang -g -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all cpp/medatetime/fuzz/fuzz_parse.c cpp/medatetime/core.c -o build/fuzz_parse
	./build/fuzz_parse build/fuzz-corpus -max_total_time=$(FUZZ_SECONDS)
endif

##############
# BENCHMARKS #
##############
.PHONY: benchmark benchmark-quick benchmark-list benchmark-publish benchmark-view
benchmark:  ## run benchmarks and record results
	python -m benched run

benchmark-quick:  ## run benchmarks with minimal rounds
	python -m benched run --quick

benchmark-list:  ## list collected benchmarks
	python -m benched list

benchmark-publish:  ## generate website of benchmark results
	python -m benched report --format html --output build/benchmarks

benchmark-view: benchmark-publish  ## view website of benchmark results
	python -m benched serve build/benchmarks --port 8000 --open

###########
# VERSION #
###########
.PHONY: show-version patch minor major

show-version:  ## show current library version
	@bump-my-version show current_version

patch:  ## bump a patch version
	@bump-my-version bump patch

minor:  ## bump a minor version
	@bump-my-version bump minor

major:  ## bump a major version
	@bump-my-version bump major

########
# DIST #
########
.PHONY: dist-py-wheel dist-py-sdist dist-check dist publish

dist-py-wheel:  ## build python wheel
	python -m cibuildwheel --output-dir dist

dist-py-sdist:  ## build python sdist
	python -m build --sdist -o dist

dist-check:  ## run python dist checker with twine
	python -m twine check dist/*

dist: clean build dist-py-wheel dist-py-sdist dist-check  ## build all dists

publish: dist  ## publish python assets

#########
# CLEAN #
#########
.PHONY: deep-clean clean

deep-clean: ## clean everything from the repository
	git clean -fdx

clean: ## clean the repository
	rm -rf .coverage coverage cover htmlcov logs build dist *.egg-info

############################################################################################

.PHONY: help

# Thanks to Francoise at marmelab.com for this
.DEFAULT_GOAL := help
help:
	@grep -E '^[a-zA-Z_-]+:.*?## .*$$' $(MAKEFILE_LIST) | sort | awk 'BEGIN {FS = ":.*?## "}; {printf "\033[36m%-30s\033[0m %s\n", $$1, $$2}'

print-%:
	@echo '$*=$($*)'
