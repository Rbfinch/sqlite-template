---
name: make
description: Run any target of this repository's Makefile (build, test, lint, demo, clean...). Use when the user runs /make or asks to run a make target by name.
argument-hint: "[target ...] [VAR=value ...]"
allowed-tools: Bash(make:*)
---

Run `make $ARGUMENTS` from the repository root.

- No arguments: run `make help` and show the target list as-is.
- Otherwise run exactly the targets and variables given (e.g. `/make debug`, `/make run ARGS="query build/demo.db 3 '[0.3,0.3,0.3,0.3]'"`).
- Report the outcome in one or two lines. On failure, quote the first real error
  (file:line and message, not the make[1] noise), say which target failed, and
  offer to fix it. Do not edit code unless the user asks or the request implies it.
