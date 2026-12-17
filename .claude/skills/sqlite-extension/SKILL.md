---
name: sqlite-extension
description: How to create, build and test a new SQLite loadable extension in ext/<name>/ in this repository. Use when asked to write a SQLite extension, add SQL functions, or start an extension project from this template.
---

# Adding a SQLite loadable extension

Start from `ext/example/example.c`. Every directory `ext/<name>/` is built
into `build/<mode>/<name>.so` by `make ext` (and by every build mode); its
`.c` files are compiled together into one shared library.

## Steps

1. `mkdir ext/<name>` and copy `ext/example/example.c` to `ext/<name>/<name>.c`.
2. Rename the entry point to `sqlite3_<name>_init`. SQLite derives it from the
   file name (`<name>.so` → `sqlite3_<name>_init`, lower-case, without a `lib`
   prefix). Keep the prototype line above it (`-Wmissing-prototypes`); every
   other function is `static`.
3. Keep `#include <sqlite3ext.h>` then `SQLITE_EXTENSION_INIT1` at the top and
   `SQLITE_EXTENSION_INIT2(api)` first in the entry point. Do not include
   `<sqlite3.h>` or link the repository library (`src/lib`): extensions are
   self-contained.
4. Register functions with `sqlite3_create_function()` (or `_v2`/window/
   collation/virtual table APIs). Flags:
   - `SQLITE_DETERMINISTIC` when the result depends only on the arguments;
   - `SQLITE_INNOCUOUS` when it has no side effects and is safe on untrusted
     schemas; `SQLITE_DIRECTONLY` otherwise.
5. Results and memory:
   - static strings → `sqlite3_result_text(ctx, s, -1, SQLITE_STATIC)`;
   - computed strings → allocate with `sqlite3_malloc64`, then
     `sqlite3_result_text64(ctx, buf, len, sqlite3_free, SQLITE_UTF8)` (SQLite now owns it);
   - errors → `sqlite3_result_error`, `_error_nomem`, `_error_toobig`;
   - NULL arguments → usually return NULL (`sqlite3_result_null`).
   - Bound result size to avoid overflow (`example_repeat` shows how).
6. Assertions: the extension is its own group for `make lint-asserts` and needs
   ≥ 2 asserts per function on average. Assert the API contract (`context !=
   NULL`, `argc == <registered arity>`), never argument *values* from SQL - those
   are user input and get `sqlite3_result_error`. Asserts stay on in release
   builds and abort the host process, so they must only catch programming errors.
7. Add `tests/test_<name>_ext.c` modelled on `tests/test_example_ext.c`: load
   `"$EXT_DIR/<name>"` (the Makefile sets `EXT_DIR=build/<mode>` when running
   tests, so each mode tests its own build) and check every function, including
   NULL arguments and error results.
8. Build and check: `/build ext`, `/test`, `/test sanitize`, `/lint`.

## Trying it by hand

```bash
make ext MODE=debug
sqlite3 :memory: '.load build/debug/<name>' "SELECT <name>_function('x');"
```

With sqlite-vec in the same session, load both:
`.load <vec0 path>` (`make info` prints `VEC_PATH`).
