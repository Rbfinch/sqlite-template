# sqlite-template

A starting point for single-threaded **C99 + POSIX** programs that create and query SQLite
databases, including vector search with [sqlite-vec](https://github.com/asg017/sqlite-vec),
and for new **SQLite loadable extensions**. It's built for development with Claude Code: the
build, test and lint steps are Makefile targets, and each one is also a slash command.

The template favours readable code and simple memory patterns over maximum performance.
Tooling enforces this:

- One reused `getline()` buffer per file. Lines are parsed in place and never copied twice.
- Arena allocation for memory that shares a lifetime.
- A single `goto cleanup` exit in every function that holds resources.
- An average of at least two `assert()` calls per function, checked on every commit.

## Requirements

- clang, clang-format and clang-tidy (18 or later)
- tcc
- GNU make
- cppcheck
- python3
- SQLite 3 with development headers and loadable-extension support
- sqlite-vec (`pip install sqlite-vec`; the Makefile finds `vec0` through the Python package)
- Optional: gcc and valgrind. gcc is used for sanitizer builds when clang's sanitizer
  runtime (`libclang-rt-18-dev` on Ubuntu) isn't installed.

`make info` shows which compilers and which sqlite-vec library the build will use.

## Quick start

```bash
make test
```

```bash
make demo
```

`make demo` loads `tests/data/vectors.txt` into a sqlite-vec table and runs a
nearest-neighbour query:

```
loaded 5 rows into build/demo.db
     rowid  label   distance
         3  cherry  0.000000
         4  date    0.200000
         2  banana  0.200000
```

Before pushing, run the full gate: lint, plus tests with tcc, clang and the sanitizers.

```bash
make check
```

## Using the template

1. On GitHub, choose **Use this template** to create your own repository from this one.
2. Enable the pre-commit hook. Claude Code sessions enable it automatically.
   ```bash
   make hooks
   ```
3. Add programs as `src/app/<name>.c`. Each file becomes `build/<mode>/<name>` and is linked
   with the library in `src/lib/`.
4. Add extensions as `ext/<name>/`, starting from a copy of `ext/example`. Each directory
   becomes `build/<mode>/<name>.so`.
5. Add tests as `tests/test_<name>.c`, using the small harness in `tests/test.h`.

## Layout

| Path | Contents |
|------|----------|
| `include/` | Public headers: `common.h`, `arena.h`, `line_reader.h`, `db.h` |
| `src/lib/` | Library code linked into every program and test |
| `src/app/` | Programs, one per file. `vecdemo.c` is the worked example |
| `ext/` | Loadable extensions, one per directory. `ext/example` is the starting point |
| `tests/` | Test programs and test data |
| `tools/assert_density.py` | The assertion-density linter |
| `.githooks/pre-commit` | The pre-commit gate |
| `.claude/skills/` | Claude Code slash commands and coding guides |
| `CLAUDE.md` | Instructions Claude Code reads in every session |

## Make targets

Run `make` with no target to list them all.

| Target | Slash command | What it does |
|--------|---------------|--------------|
| `fast` | `/build` | Build with tcc, for quick iteration |
| `debug` | `/build debug` | clang `-O0 -g3` with strict warnings as errors |
| `release` | `/build release` | clang `-O2 -g`. Asserts stay enabled |
| `sanitize` | `/build sanitize` | AddressSanitizer + UndefinedBehaviorSanitizer |
| `ext` | `/build ext` | Build only the extensions |
| `test` | `/test` | Run the tests built with tcc |
| `test-debug`, `test-sanitize`, `valgrind` | `/test debug`, `/test sanitize`, `/test valgrind` | Run the tests in other modes |
| `lint` | `/lint` | All static checks, the same ones the pre-commit hook runs |
| `fmt` | `/fmt` | Reformat with clang-format |
| `check` | `/check` | `lint`, `test`, `test-debug` and `test-sanitize` |
| `run`, `demo`, `info`, `clean`, `hooks` | `/make <target>` | Any other target |

Each build mode writes to its own `build/<mode>/` directory, so objects from different
compilers never mix.

## Checks

The pre-commit hook runs these on staged `.c` and `.h` files. It blocks the commit on
failure and never rewrites what you staged.

| Check | Target | Fails on |
|-------|--------|----------|
| Formatting | `fmt-check` | Code that doesn't match `.clang-format`. Fix with `make fmt` |
| clang-tidy | `tidy` | Findings from the checks in `.clang-tidy`, all treated as errors |
| cppcheck | `cppcheck` | Warning, style, performance and portability findings |
| Assertion density | `lint-asserts` | Fewer than 2 asserts per function on average, or an always-true assert like `assert(1)` |
| Banned calls | `lint-banned` | `strcpy`, `sprintf`, `atoi`, `strtok` and other unsafe C library calls |

Assertion density is measured separately for `src` with `include`, and for each extension.
To see the count for every function:

```bash
python3 tools/assert_density.py --list src,include ext/example
```

## Coding conventions

The full guide, with examples, is in
[`.claude/skills/c99-style/SKILL.md`](.claude/skills/c99-style/SKILL.md). In short:

- Compile as `-std=c99 -D_POSIX_C_SOURCE=200809L`. Code must also build with tcc.
- Functions that can fail return `0` or `-1`. Each function that holds resources releases
  them at one `cleanup:` label.
- Read files with `line_reader`. Copy only the parts of a line you need to keep, into an arena.
- Use asserts for programming errors (preconditions, invariants, postconditions), never to
  validate input.
- Reuse prepared statements, and wrap bulk writes in a single transaction.

To write an extension, follow
[`.claude/skills/sqlite-extension/SKILL.md`](.claude/skills/sqlite-extension/SKILL.md).

## Workflow

`main` holds reviewed, merged work. Make changes on a feature branch, run `make check`, then
open a pull request into `main`. Claude Code follows the same workflow; see
[`CLAUDE.md`](CLAUDE.md).
