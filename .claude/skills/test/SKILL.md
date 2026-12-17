---
name: test
description: Build and run the unit tests (tests/test_*.c) with tcc, clang debug, sanitizers or valgrind. Use for /test or when asked to run tests.
argument-hint: "[fast|debug|sanitize|valgrind]"
allowed-tools: Bash(make:*)
---

Run the tests for the mode in `$ARGUMENTS` (default `fast`):

- `fast` → `make test` (tcc)
- `debug` → `make test-debug` (clang, strict warnings)
- `sanitize` → `make test-sanitize` (ASan + UBSan)
- `valgrind` → `make valgrind` (debug build under valgrind, leaks are errors)

Lines starting with `error:` in a passing test are expected: tests of failure
paths print the error they provoke. Each test program ends with
`N tests, M failed checks`. Report the totals; for failures quote the
`file:line: CHECK failed: ...` lines and investigate the cause before changing
any test.
