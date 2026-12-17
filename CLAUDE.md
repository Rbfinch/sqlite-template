# CLAUDE.md

## Project

A template for C99 programs that use SQLite with the
[sqlite-vec](https://github.com/asg017/sqlite-vec) extension.

- `smoke_test.c`: creates a database, loads sqlite-vec, builds a `vec0`
  table and runs a KNN query. Exits non-zero on failure.

## Build and test

```bash
cc -std=c99 -Wall -Wextra -o smoke_test smoke_test.c -lsqlite3 && ./smoke_test
```

```bash
tcc -run -lsqlite3 smoke_test.c
```

- Code must build cleanly with both gcc (`-std=c99 -Wall -Wextra`) and tcc.
- The sqlite-vec extension path comes from the first argument, then
  `SQLITE_VEC_PATH`, then the sqlite-vec Python package's `vec0`.
- Do not commit generated binaries or database files (`*.db`).

## Git workflow

- `main` is the default branch and holds reviewed, merged work.
- Never commit or push directly to `main`.
- Do all work on a feature branch. In cloud sessions, use the branch the
  session assigns; otherwise name it after the change.
- Keep commits focused, with a message that explains what changed and why.
- When the work is done and tested, push the feature branch and open a pull
  request into `main`. The repository owner reviews and merges it.
- After a branch's pull request is merged, start further work from the
  latest `main`.
