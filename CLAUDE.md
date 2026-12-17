# CLAUDE.md

Template for single-threaded **C99 + POSIX** programs that create and query SQLite
databases (including vector search with [sqlite-vec](https://github.com/asg017/sqlite-vec)),
and for new SQLite loadable extensions. Readable code with simple memory patterns
beats maximum theoretical performance.

## Layout

| Path | Contents |
|------|----------|
| `include/` | Public headers: `common.h` (log_error, ARRAY_LEN), `arena.h`, `line_reader.h`, `db.h` |
| `src/lib/` | Library code linked into every program and test |
| `src/app/*.c` | One program per file → `build/<mode>/<name>` (`vecdemo.c` is the worked example) |
| `ext/<name>/` | One loadable extension per directory → `build/<mode>/<name>.so` (`ext/example`) |
| `tests/test_*.c` | One test program per file, using the tiny harness in `tests/test.h` |
| `tools/assert_density.py` | Assertion-density linter |
| `.githooks/pre-commit` | clang-format + clang-tidy + lint gate |
| `.claude/skills/` | Slash commands and coding guides (below) |

## Commands

Every build, test and lint step is a Makefile target with a matching slash command.
`make` alone prints help.

| Slash command | Make target(s) | What it does |
|---------------|----------------|--------------|
| `/build [mode]` | `fast` `debug` `release` `sanitize` `ext` `all` | tcc (fast iteration), clang -O0 -g3, clang -O2 (asserts on), ASan+UBSan |
| `/test [mode]` | `test` `test-debug` `test-sanitize` `valgrind` | run `tests/test_*` |
| `/lint [check]` | `lint` `fmt-check` `tidy` `cppcheck` `lint-asserts` `lint-banned` | static checks |
| `/fmt` | `fmt` | clang-format in place |
| `/check` | `check` | lint + all test modes: **run before every push / PR** |
| `/make [target]` | any | e.g. `/make demo`, `/make run ARGS="..."`, `/make info`, `/make clean` |

- Sanitizer builds use clang when its runtime is installed, otherwise gcc (`make info` shows which).
- The sqlite-vec path is found from the Python package at build time (`VEC_PATH`); override
  with `make VEC_PATH=...` or the `SQLITE_VEC_PATH` environment variable at run time.
- Every mode builds into its own `build/<mode>/`. Never commit `build/` or `*.db`.

## Code rules (details and examples: the `c99-style` skill)

- `-std=c99 -D_POSIX_C_SOURCE=200809L`; clang/gcc builds use `-Wall -Wextra -Wpedantic
  -Wconversion ... -Werror`. Code must also compile with tcc.
- Fallible functions return `0`/`-1`; resources are released at a single `cleanup:` label.
- Read files with `line_reader` (POSIX `getline()`, one reused buffer it owns). Parse lines
  in place; copy only what must outlive the line, into an arena. No double buffering.
- Owned memory that shares a lifetime goes in a `struct arena`, freed once.
- **At least 2 `assert()` per function on average**, per codebase (`src`+`include`, and each
  `ext/<name>`), enforced by `make lint-asserts` and the pre-commit hook. Assert real
  preconditions, invariants and postconditions; always-true asserts are rejected. Asserts
  stay enabled in release builds. Never use asserts to validate input.
- No banned calls (`strcpy`, `sprintf`, `atoi`, `strtok`, ...): see `make lint-banned`.
- New extensions: follow the `sqlite-extension` skill.
- Fix clang-tidy/cppcheck findings in the code. A `// NOLINT(check): reason` is a last resort
  for a proven false positive.

## Pre-commit hook

`.githooks/pre-commit` runs on staged `.c`/`.h` files: `fmt-check` → `tidy` → `cppcheck`,
`lint-asserts`, `lint-banned`. It is enabled automatically in Claude Code sessions (SessionStart
hook in `.claude/settings.json`) and with `make hooks` elsewhere. It checks and blocks; it never
rewrites staged files. On a formatting failure run `/fmt`, stage, and commit again. Do not
bypass it with `--no-verify`.

## Git workflow

- `main` is the default branch and holds reviewed, merged work.
- Never commit or push directly to `main`.
- Do all work on a feature branch. In cloud sessions, use the branch the
  session assigns; otherwise name it after the change.
- Keep commits focused, with a message that explains what changed and why.
- When the work is done and `make check` passes, push the feature branch and open a pull
  request into `main`. The repository owner reviews and merges it.
- After a branch's pull request is merged, start further work from the
  latest `main`.
