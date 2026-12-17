---
name: check
description: Full pre-push / pre-PR gate - every lint check plus tests with tcc, clang debug and sanitizers. Use for /check, before pushing, or before opening a pull request.
allowed-tools: Bash(make:*)
---

Run `make check` (= `make lint test test-debug test-sanitize`).

- If it passes, say so in one line.
- If it fails, identify the failing stage and its first real error, fix the
  cause (not the check), and run `make check` again until it passes or a fix
  needs the user's decision. Summarise what you changed.
