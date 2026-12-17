# sqlite-template: C99 + POSIX programs and extensions built on SQLite and sqlite-vec.
#
# Run `make` (or `make help`) to list targets. Each build mode has its own output
# directory, build/<mode>/, so objects from different compilers never mix:
#
#   fast      tcc, for quick edit-compile-run cycles (default for run/test)
#   debug     clang -O0 -g3
#   release   clang -O2 -g, asserts kept on (no NDEBUG)
#   sanitize  AddressSanitizer + UndefinedBehaviorSanitizer (clang if its runtime is installed, else gcc)

.DEFAULT_GOAL := help
SHELL := /bin/bash
.SHELLFLAGS := -eo pipefail -c
.SUFFIXES:
.DELETE_ON_ERROR:
.SECONDARY:
.SECONDEXPANSION:

# ---------------------------------------------------------------------------
# Configuration (override on the command line, e.g. `make debug CC=gcc`)
# ---------------------------------------------------------------------------

MODE        ?= fast
CC_FAST     ?= tcc
CC          := clang
SAN_CC      ?= $(shell printf 'int main(void){return 0;}\n' | \
                 clang -fsanitize=address,undefined -x c - -o /dev/null 2>/dev/null \
                 && echo clang || echo gcc)
VEC_PATH    ?= $(shell python3 -c 'import sqlite_vec; print(sqlite_vec.loadable_path())' 2>/dev/null)
MIN_ASSERTS ?= 2.0

STD_FLAGS := -std=c99 -D_POSIX_C_SOURCE=200809L -Iinclude
WARNINGS  := -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes \
             -Wvla -Wformat=2 -Wundef -Wconversion -Werror
LDLIBS    := -lsqlite3

ifeq ($(MODE),fast)
  MODE_CC     := $(CC_FAST)
  MODE_CFLAGS := -g -Wall -Werror
else ifeq ($(MODE),debug)
  MODE_CC     := $(CC)
  MODE_CFLAGS := -O0 -g3 $(WARNINGS)
else ifeq ($(MODE),release)
  MODE_CC     := $(CC)
  MODE_CFLAGS := -O2 -g $(WARNINGS)
else ifeq ($(MODE),sanitize)
  MODE_CC     := $(SAN_CC)
  MODE_CFLAGS := -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined \
                 -fno-sanitize-recover=all $(WARNINGS)
else
  $(error unknown MODE '$(MODE)': use fast, debug, release or sanitize)
endif

BUILD := build/$(MODE)

# ---------------------------------------------------------------------------
# Sources: every src/app/*.c is a program, every ext/<name>/ is an extension,
# every tests/test_*.c is a test program. All programs link the src/lib objects.
# ---------------------------------------------------------------------------

LIB_SRC   := $(wildcard src/lib/*.c)
APP_SRC   := $(wildcard src/app/*.c)
TEST_SRC  := $(wildcard tests/test_*.c)
EXT_NAMES := $(notdir $(patsubst %/,%,$(wildcard ext/*/)))
HEADERS   := $(wildcard include/*.h tests/*.h)

LIB_OBJ   := $(LIB_SRC:%.c=$(BUILD)/%.o)
APPS      := $(APP_SRC:src/app/%.c=$(BUILD)/%)
TESTS     := $(TEST_SRC:tests/%.c=$(BUILD)/tests/%)
EXTS      := $(EXT_NAMES:%=$(BUILD)/%.so)

C_FILES    := $(wildcard include/*.h src/*/*.c src/*/*.h ext/*/*.c ext/*/*.h tests/*.c tests/*.h)
HOOK_FILES ?= $(C_FILES)
TIDY_FILES  = $(filter %.c,$(HOOK_FILES))

# ---------------------------------------------------------------------------
# Help (generated from the "##" comments on each target)
# ---------------------------------------------------------------------------

.PHONY: help
help: ## Show this help
	@printf 'Usage: make <target> [MODE=fast|debug|release|sanitize] [ARGS=...]\n'
	@awk 'BEGIN {FS = ":.*## "} \
	     /^##@/ {printf "\n%s\n", substr($$0, 5); next} \
	     /^[a-zA-Z_-]+:.*## / {printf "  %-15s %s\n", $$1, $$2}' $(MAKEFILE_LIST)

##@ Build
.PHONY: fast debug release sanitize ext all build

fast: ## Build programs and extensions with tcc (quick iteration)
	@$(MAKE) --no-print-directory MODE=fast build

debug: ## Build with clang -O0 -g3 and strict warnings
	@$(MAKE) --no-print-directory MODE=debug build

release: ## Build with clang -O2 -g (asserts stay enabled)
	@$(MAKE) --no-print-directory MODE=release build

sanitize: ## Build with AddressSanitizer + UBSan (SAN_CC=clang|gcc)
	@$(MAKE) --no-print-directory MODE=sanitize build

ext: ## Build only the extensions in ext/ for MODE (default fast)
	@$(MAKE) --no-print-directory MODE=$(MODE) $(EXTS)

all: ## Build every mode
	@$(MAKE) --no-print-directory fast debug release sanitize

build: $(APPS) $(EXTS)

##@ Run and test
.PHONY: run demo test test-debug test-sanitize valgrind tests-run

run: ## Build fast and run the demo program: make run ARGS="query x.db 3 '[0.3,0.3,0.3,0.3]'"
	@$(MAKE) --no-print-directory MODE=fast build
	./build/fast/vecdemo $(ARGS)

demo: ## Load tests/data/vectors.txt into build/demo.db and run a sample query
	@$(MAKE) --no-print-directory MODE=fast build
	@rm -f build/demo.db
	./build/fast/vecdemo load build/demo.db tests/data/vectors.txt
	./build/fast/vecdemo query build/demo.db 3 '[0.3, 0.3, 0.3, 0.3]'

test: ## Build and run all tests with tcc
	@$(MAKE) --no-print-directory MODE=fast tests-run

test-debug: ## Build and run all tests with clang (debug)
	@$(MAKE) --no-print-directory MODE=debug tests-run

test-sanitize: ## Build and run all tests under ASan + UBSan
	@$(MAKE) --no-print-directory MODE=sanitize tests-run

valgrind: ## Run the debug tests under valgrind (memory errors and leaks)
	@$(MAKE) --no-print-directory MODE=debug tests-run \
	    TEST_RUNNER='valgrind --quiet --error-exitcode=1 --leak-check=full --errors-for-leak-kinds=definite'

TEST_RUNNER ?=
tests-run: $(TESTS) $(EXTS)
	@set -e; for t in $(TESTS); do \
	    printf '== %s\n' "$$t"; \
	    SQLITE_VEC_PATH='$(VEC_PATH)' EXT_DIR='$(BUILD)' $(TEST_RUNNER) $$t; \
	done

##@ Lint
.PHONY: lint fmt fmt-check tidy cppcheck lint-asserts lint-banned

lint: fmt-check tidy cppcheck lint-asserts lint-banned ## Run every lint check (what the pre-commit hook runs)
	@echo 'lint: all checks passed'

fmt: ## Reformat all C files in place with clang-format
	clang-format -i $(C_FILES)

fmt-check: ## Fail if any C file is not clang-formatted
	@clang-format --dry-run -Werror $(HOOK_FILES)
	@echo 'fmt-check: ok'

tidy: ## Run clang-tidy (config in .clang-tidy) on the C sources
	@# One clang-tidy process per file: faster in parallel, and avoids analyzer state leaking
	@# between translation units (seen as false valist.Uninitialized reports).
	@printf '%s\n' $(TIDY_FILES) | xargs -r -P "$$(nproc)" -I{} \
	    clang-tidy --quiet {} -- $(STD_FLAGS) $(WARNINGS) -DVEC_DEFAULT_PATH='"$(VEC_PATH)"' \
	    2> >(grep -v 'warnings\? generated\.$$' >&2)
	@echo 'tidy: ok'

cppcheck: ## Run cppcheck static analysis
	@cppcheck --quiet --std=c99 --enable=warning,style,performance,portability \
	    --error-exitcode=1 --inline-suppr --suppress=missingIncludeSystem \
	    -D_POSIX_C_SOURCE=200809L -Iinclude src ext tests
	@echo 'cppcheck: ok'

lint-asserts: ## Require >= MIN_ASSERTS assert() calls per function on average
	@python3 tools/assert_density.py --min $(MIN_ASSERTS) src,include $(EXT_NAMES:%=ext/%)

BANNED := gets|strcpy|strcat|sprintf|vsprintf|strtok|atoi|atol|atoll|atof|alloca
lint-banned: ## Fail on unsafe C library calls (strcpy, sprintf, atoi, ...)
	@if grep -nE '\b($(BANNED))[[:space:]]*\(' $(C_FILES); then \
	    echo 'lint-banned: use snprintf/memcpy/strtol/strtok_r instead of the calls above'; exit 1; \
	fi
	@echo 'lint-banned: ok'

##@ Workflow
.PHONY: check hooks info clean

check: ## Everything before a push/PR: lint, tests (tcc + debug), sanitizer tests
	@$(MAKE) --no-print-directory lint test test-debug test-sanitize
	@echo 'check: all passed'

hooks: ## Install the git pre-commit hook (sets core.hooksPath=.githooks)
	git config core.hooksPath .githooks
	@echo 'hooks: pre-commit hook enabled'

info: ## Show compilers, sanitizer compiler and sqlite-vec path in use
	@printf 'fast:      %s\n' "$$($(CC_FAST) -v 2>&1 | head -1)"
	@printf 'debug:     %s\n' "$$($(CC) --version | head -1)"
	@printf 'sanitize:  %s\n' '$(SAN_CC)'
	@printf 'sqlite:    %s\n' "$$(sqlite3 --version 2>/dev/null | cut -d' ' -f1)"
	@printf 'VEC_PATH:  %s\n' '$(VEC_PATH)'

clean: ## Remove build/
	rm -rf build

# ---------------------------------------------------------------------------
# Pattern rules (objects depend on all project headers: simple and always correct)
# ---------------------------------------------------------------------------

$(BUILD)/%.o: %.c $(HEADERS)
	@mkdir -p $(@D)
	$(MODE_CC) $(STD_FLAGS) $(MODE_CFLAGS) -DVEC_DEFAULT_PATH='"$(VEC_PATH)"' -c $< -o $@

$(BUILD)/%: $(BUILD)/src/app/%.o $(LIB_OBJ)
	$(MODE_CC) $(MODE_CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/tests/%: $(BUILD)/tests/%.o $(LIB_OBJ)
	$(MODE_CC) $(MODE_CFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD)/%.so: $$(wildcard ext/%/*.c) $$(wildcard ext/%/*.h)
	@mkdir -p $(@D)
	$(MODE_CC) $(STD_FLAGS) $(MODE_CFLAGS) -fPIC -shared $(filter %.c,$^) -o $@
