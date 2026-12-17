---
name: lint
description: Run lint checks - clang-format check, clang-tidy, cppcheck, assertion density (>= 2 asserts per function on average) and banned C calls. Use for /lint or when asked to lint or statically check the code.
argument-hint: "[all|fmt|tidy|cppcheck|asserts|banned]"
allowed-tools: Bash(make:*), Bash(python3 tools/assert_density.py:*)
---

Run the check named in `$ARGUMENTS` (default `all`):

- `all` → `make lint` (the same checks as the pre-commit hook, on every file)
- `fmt` → `make fmt-check`
- `tidy` → `make tidy`
- `cppcheck` → `make cppcheck`
- `asserts` → `make lint-asserts`; for the per-function table run
  `python3 tools/assert_density.py --list src,include ext/<name>...`
- `banned` → `make lint-banned`

Report pass/fail per check. When something fails:

- formatting: offer `/fmt`;
- clang-tidy / cppcheck: fix the code; add a `NOLINT(check): reason` only for a
  proven false positive;
- assertion density: add meaningful asserts (argument preconditions, invariants,
  postconditions) to the functions with the fewest, as listed. Never add
  always-true or redundant asserts just to raise the number - the linter
  rejects constant ones and they hide real checks. See the c99-style skill.
