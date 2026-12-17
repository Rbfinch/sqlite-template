#!/usr/bin/env python3
"""Enforce an average number of assert() calls per C function.

Usage: assert_density.py [--min N] [--list] GROUP [GROUP ...]

Each GROUP is one codebase that must meet the minimum on its own: a directory,
or several joined with commas (e.g. "src,include"). All *.c and *.h files under
a group are scanned. The check fails if, for any group,

    total assert() calls / total function definitions < N   (default 2.0)

Constant assertions that are always true, such as assert(1) or assert(!0),
are reported as errors: they would satisfy the metric without checking
anything. Constant false assertions (assert(0 && "unreachable")) are allowed.

The scanner is a small tokenizer, not a compiler: it strips comments, string
and character literals and preprocessor lines, then treats a '{' at file scope
that directly follows ')' as the start of a function body. clang-format keeps
the code in a shape where that is reliable.
"""

import argparse
import pathlib
import re
import sys

TOKEN_RE = re.compile(
    r"""
      (?P<space>\s+)
    | (?P<comment>//[^\n]*|/\*.*?\*/)
    | (?P<string>"(?:\\.|[^"\\\n])*")
    | (?P<char>'(?:\\.|[^'\\\n])*')
    | (?P<ident>[A-Za-z_]\w*)
    | (?P<number>\.?\d(?:[\w.]|[eEpP][+-])*)
    | (?P<op>&&|\|\||==|!=|<=|>=|.)
    """,
    re.DOTALL | re.VERBOSE,
)

# Tokens allowed in a constant assert expression, mapped to Python.
CONSTANT_TOKENS = {"!": " not ", "&&": " and ", "||": " or ", "(": "(", ")": ")",
                   "true": "True", "false": "False"}


class Function:
    def __init__(self, path, name, line):
        self.path = path
        self.name = name
        self.line = line
        self.asserts = 0


def blank_preprocessor_lines(text):
    """Replace preprocessor directives (and their continuations) with blank lines."""
    out = []
    continuing = False
    for line in text.split("\n"):
        is_directive = continuing or line.lstrip().startswith("#")
        continuing = is_directive and line.endswith("\\")
        out.append("" if is_directive else line)
    return "\n".join(out)


def tokenize(text):
    """Yield (kind, value, line) for significant tokens."""
    line = 1
    for match in TOKEN_RE.finditer(text):
        kind = match.lastgroup
        value = match.group()
        if kind not in ("space", "comment"):
            yield kind, value, line
        line += value.count("\n")


def constant_value(tokens):
    """Return the truth value of a constant assert expression, or None if not constant."""
    parts = []
    for kind, value, _ in tokens:
        if kind == "number":
            digits = value.rstrip("uUlLfF")
            try:
                parts.append(str(int(digits, 0)))
            except ValueError:
                try:
                    parts.append(str(float(digits)))
                except ValueError:
                    return None
        elif kind == "string":
            parts.append("True")
        elif value in CONSTANT_TOKENS:
            parts.append(CONSTANT_TOKENS[value])
        else:
            return None
    try:
        return bool(eval("".join(parts) or "False", {"__builtins__": {}}, {}))
    except Exception:  # not a simple constant expression after all
        return None


def scan_file(path, problems):
    """Return the Function definitions in path, with their assert counts."""
    text = blank_preprocessor_lines(path.read_text(encoding="utf-8", errors="replace"))
    tokens = list(tokenize(text))
    functions = []
    depth = 0
    paren_stack = []          # indexes of '(' at file scope
    last_call_name = None     # identifier before the most recent file-scope (...)
    current = None
    i = 0
    while i < len(tokens):
        kind, value, line = tokens[i]
        if depth == 0:
            if value == "(":
                paren_stack.append(i)
            elif value == ")" and paren_stack:
                open_index = paren_stack.pop()
                if not paren_stack and open_index > 0 and tokens[open_index - 1][0] == "ident":
                    last_call_name = tokens[open_index - 1][1]
            elif value == "{":
                if i > 0 and tokens[i - 1][1] == ")" and last_call_name:
                    current = Function(path, last_call_name, line)
                    functions.append(current)
                depth = 1
            elif value == ";":
                last_call_name = None
        else:
            if value == "{":
                depth += 1
            elif value == "}":
                depth -= 1
                if depth == 0:
                    current = None
                    last_call_name = None
            elif (current is not None and kind == "ident" and value == "assert"
                  and i + 1 < len(tokens) and tokens[i + 1][1] == "("):
                # Collect the argument tokens up to the matching ')'.
                nesting = 0
                j = i + 1
                while j < len(tokens):
                    if tokens[j][1] == "(":
                        nesting += 1
                    elif tokens[j][1] == ")":
                        nesting -= 1
                        if nesting == 0:
                            break
                    j += 1
                if constant_value(tokens[i + 2:j]) is True:
                    problems.append(f"{path}:{line}: always-true assert in {current.name}()")
                else:
                    current.asserts += 1
                i = j
        i += 1
    return functions


def scan_group(spec, problems):
    functions = []
    for root in spec.split(","):
        root_path = pathlib.Path(root)
        if not root_path.exists():
            continue
        files = [root_path] if root_path.is_file() else sorted(
            p for p in root_path.rglob("*") if p.suffix in (".c", ".h"))
        for path in files:
            functions.extend(scan_file(path, problems))
    return functions


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("groups", nargs="+", help="directory, or comma-joined directories")
    parser.add_argument("--min", type=float, default=2.0, help="minimum average (default 2.0)")
    parser.add_argument("--list", action="store_true", help="print every function's count")
    args = parser.parse_args()

    problems = []
    failed = False
    for spec in args.groups:
        functions = scan_group(spec, problems)
        if not functions:
            continue
        total = sum(f.asserts for f in functions)
        average = total / len(functions)
        ok = average >= args.min
        failed = failed or not ok
        print(f"lint-asserts: {spec}: {total} asserts / {len(functions)} functions"
              f" = {average:.2f} (min {args.min:.2f}) {'ok' if ok else 'FAIL'}")
        if args.list or not ok:
            for f in sorted(functions, key=lambda f: (f.asserts, str(f.path), f.line)):
                print(f"  {f.asserts:3d}  {f.path}:{f.line}: {f.name}()")
            if not ok:
                print("  Add asserts for preconditions (arguments), invariants and"
                      " postconditions; see the c99-style skill.")

    for problem in problems:
        print(f"lint-asserts: {problem}")
    if problems:
        print("lint-asserts: an always-true assert checks nothing; assert a real condition.")
    return 1 if failed or problems else 0


if __name__ == "__main__":
    sys.exit(main())
