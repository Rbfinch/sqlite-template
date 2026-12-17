---
name: fmt
description: Reformat all C sources in place with clang-format (.clang-format). Use for /fmt or when the pre-commit hook reports formatting errors.
allowed-tools: Bash(make:*), Bash(git status:*), Bash(git diff:*)
---

1. Run `make fmt`.
2. Run `git status --short` and list the files clang-format changed.
3. If the user was committing, remind them to stage the reformatted files.
