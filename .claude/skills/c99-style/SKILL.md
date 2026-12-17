---
name: c99-style
description: Coding conventions for this repository's C99 + POSIX code - goto-cleanup error handling, getline() buffer ownership, arena allocation, assertions, naming, headers and banned calls. Use whenever writing, reviewing or refactoring C code here.
---

# C99 + POSIX style

Readable, simple code first; performance comes from simple memory patterns
(one buffer reused, arenas, prepared statements reused), not cleverness.
Single-threaded. Build flags: `-std=c99 -D_POSIX_C_SOURCE=200809L` (POSIX.1-2008:
`getline`, `strtok_r`, `mkstemp`...). No compiler extensions, no VLAs.

## Error handling: return codes and one `cleanup:` label

Fallible functions return `int`: `0` success, `-1` failure (or a documented
tri-state like `1/0/-1`). Report the error once, where it is detected, with
`log_error()`. Every function that owns resources has exactly one exit:

```c
int do_work(const char *path)
{
    assert(path != NULL);

    int rc = -1;                 /* pessimistic: set to 0 only at the end */
    sqlite3 *db = NULL;          /* every resource declared and NULL-initialised */
    sqlite3_stmt *stmt = NULL;   /* before the first goto */
    struct arena arena;
    arena_init(&arena, 0);

    if (db_open(path, &db) != 0) {
        goto cleanup;
    }
    if (db_prepare(db, "SELECT 1", &stmt) != 0) {
        goto cleanup;
    }
    /* ... */
    rc = 0;

cleanup:
    sqlite3_finalize(stmt);      /* release in reverse order; all accept NULL */
    sqlite3_close(db);
    arena_free(&arena);
    return rc;
}
```

- `goto` only jumps forward to `cleanup`. No other labels.
- Release functions must accept "empty" state (NULL / zeroed struct), so cleanup
  needs no flags. Write new release functions the same way.
- Split a function rather than nest; clang-tidy limits cognitive complexity to 25.

## Reading lines: `getline()` owns one buffer

`getline(&buf, &cap, fp)` mallocs `buf` when it is NULL and reallocs it when a
line is longer than `cap`; the caller frees it once. Use `line_reader`
(`include/line_reader.h`), which keeps that single buffer for the whole file:

- The line it returns is a view into the buffer, valid until the next read.
- Parse in place (split on separators by writing `'\0'`); do not copy lines.
- Copy only what must outlive the next read, and only that part:
  `arena_strndup(&arena, field, len)`. No intermediate copies, no fixed-size
  `char line[1024]` buffers, no `fgets` loops.
- Never point getline at arena memory: it must be able to `realloc`.
- Binding a view to SQLite with `SQLITE_STATIC` is fine if the statement is
  stepped and reset before the next read (see `src/app/vecdemo.c`).

## Memory: arenas for owned data with one lifetime

- Many objects that die together (a parsed file, query results, a request) →
  one `struct arena`, released with one `arena_free()` in cleanup.
- Per-iteration scratch → `arena_reset()` at the top of each iteration.
- A single long-lived object or a buffer that must grow → plain `malloc`/`free`.
- SQLite values: `sqlite3_column_*` pointers die at the next step; copy into an
  arena if you keep them. Inside extensions use `sqlite3_malloc64`/`sqlite3_free`.
- Check every allocation; arena functions return NULL on failure.

## Assertions: at least 2 per function on average (enforced)

`make lint-asserts` fails if `asserts / functions < 2.0` for `src`+`include`,
or for any `ext/<name>`. Asserts document and check programmer errors - never
validate user input or runtime failures with them (those return errors).

Good asserts:
- preconditions: `assert(db != NULL);`, `assert(len <= cap);`, `assert(argc == 2);`
- invariants: `assert(chunk->used <= chunk->capacity);`
- postconditions: `assert(strlen(text) == tab);`, `assert(written < sizeof(buf));`
- unreachable paths: `assert(0 && "unhandled enum value");`

Never write always-true asserts (`assert(1)`, `assert(!0)`) - the linter
rejects them. Prefer two separate asserts over one `&&` chain when each
condition is meaningful on its own (clearer failure messages). Release builds
keep asserts enabled (no `NDEBUG`), so do not put side effects or expensive work
inside `assert()`.

## Naming and layout

- `lower_case` functions, variables, struct tags and members; `UPPER_CASE`
  macros and enum constants. Prefix public functions with their module:
  `arena_alloc`, `line_reader_next`, `db_open`.
- No typedefs for structs: write `struct arena`.
- Constants: `enum { NAME = value };` for integers, `#define` for strings.
- `static` for everything not declared in a header (`-Wmissing-prototypes`).
- Public API in `include/<module>.h` with an include guard and a comment block
  explaining ownership and lifetime; implementation in `src/lib/<module>.c`.
- Includes: own header first, then project headers, then system headers.
- Mark intentionally ignored results with `(void)`, e.g. `(void)printf(...)`.
- Formatting is clang-format's job: run `/fmt`.

## Banned calls (`make lint-banned`)

`gets strcpy strcat sprintf vsprintf strtok atoi atol atoll atof alloca` →
use `snprintf` (check truncation), `memcpy` with known lengths, `strtok_r`,
`strtol`/`strtoll`/`strtod` with `errno` and end-pointer checks.

## SQLite

- One prepared statement per query shape, reused with `sqlite3_reset()`; bulk
  writes inside one `BEGIN`/`COMMIT` (with `ROLLBACK` in cleanup).
- Bind parameters (`?`); never build SQL from data with `snprintf` (table
  definitions with numeric sizes are the exception).
- `db_open()` enables extension loading through the C API only.
