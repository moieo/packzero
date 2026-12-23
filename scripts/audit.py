#!/usr/bin/env python3
"""Static and compiler-assisted audit for the packzero library sources."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIB_FILES = [ROOT / "include" / "packzero.h", ROOT / "src" / "packzero.c"]
FORBIDDEN = re.compile(r"\b(malloc|calloc|realloc|free|alloca|strdup|strndup)\s*\(")


def strip_c(text):
    """Replace comments and literals with spaces while preserving newlines."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            if j < 0:
                j = n
            out.append(" " * (j - i))
            i = j
        elif c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            if j < 0:
                raise ValueError("unterminated block comment")
            j += 2
            out.append("".join(ch if ch == "\n" else " " for ch in text[i:j]))
            i = j
        elif c in ('"', "'"):
            quote = c
            start = i
            i += 1
            while i < n:
                if text[i] == "\\":
                    i += 2
                    continue
                if text[i] == quote:
                    i += 1
                    break
                i += 1
            out.append("".join(ch if ch == "\n" else " " for ch in text[start:i]))
        else:
            out.append(c)
            i += 1
    return "".join(out)


def main():
    errors = []
    doc_comments = 0
    total_comments = 0
    for path in LIB_FILES:
        text = path.read_text(encoding="utf-8")
        comments = re.findall(r"/\*.*?\*/|//[^\n]*", text, flags=re.S)
        total_comments += len(comments)
        for comment in comments:
            if not (comment.startswith("/**") and comment.endswith("*/")):
                errors.append(f"non-documentation comment in {path.relative_to(ROOT)}: {comment[:60]!r}")
            else:
                doc_comments += 1
        code = strip_c(text)
        for match in FORBIDDEN.finditer(code):
            errors.append(f"forbidden heap call in {path.relative_to(ROOT)}: {match.group(1)}")

    src = strip_c((ROOT / "src" / "packzero.c").read_text(encoding="utf-8")).splitlines()
    knr_defs = 0
    ansi_defs = 0
    i = 0
    fn_re = re.compile(r"^(?:static\s+)?[A-Za-z_][A-Za-z0-9_ \t\*]*\b(packzero_[A-Za-z0-9_]+)\s*\(([^)]*)\)\s*$")
    while i < len(src):
        m = fn_re.match(src[i].strip())
        if not m:
            i += 1
            continue
        j = i + 1
        while j < len(src) and src[j].strip() == "":
            j += 1
        if j < len(src) and src[j].strip().startswith("{"):
            ansi_defs += 1
            i = j + 1
            continue
        # K&R parameter declarations end with ';' before the opening brace.
        decls = 0
        k = j
        while k < len(src) and src[k].strip() != "{":
            if ";" in src[k]:
                decls += 1
            elif src[k].strip().endswith(")"):
                break
            k += 1
        if k < len(src) and src[k].strip() == "{" and decls > 0:
            knr_defs += 1
            i = k + 1
        else:
            i += 1
    if knr_defs:
        errors.append(f"K&R-style definitions found (must be ANSI C89 for MSVC compatibility): {knr_defs}")

    gcc = "gcc"
    with tempfile.TemporaryDirectory() as td:
        obj = Path(td) / "audit.o"
        cmd = [gcc, "-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror",
               "-Wdeclaration-after-statement", "-DPACKZERO_USE_LIBC_MEMCPY=0", "-ffreestanding",
               "-fno-stack-protector", "-O2", f"-I{ROOT / 'include'}", "-c",
               str(ROOT / "src" / "packzero.c"), "-o", str(obj)]
        proc = subprocess.run(cmd, capture_output=True, text=True)
        if proc.returncode != 0:
            errors.append("strict C89 compilation failed: " + proc.stderr.strip()[:300])
        else:
            nm_all = subprocess.run(["nm", "--defined-only", str(obj)], capture_output=True, text=True).stdout
            names = []
            for line in nm_all.splitlines():
                parts = line.split()
                if len(parts) >= 3 and parts[1] in "tT":
                    names.append(parts[2])
                    if not parts[2].startswith("packzero_"):
                        errors.append(f"defined symbol lacks packzero_ prefix: {parts[2]}")
            undef = subprocess.run(["nm", "-u", str(obj)], capture_output=True, text=True).stdout.strip()
            if undef:
                errors.append(f"libc-free build has undefined symbols: {undef}")

    if errors:
        for err in errors:
            print("AUDIT_FAIL:", err)
        return 1
    print(f"AUDIT_PASS doc_comments={doc_comments} total_comments={total_comments} "
          f"ansi_definitions={ansi_defs} knr_definitions={knr_defs} heap_calls=0 undefined_libc_symbols=0")
    return 0


if __name__ == "__main__":
    sys.exit(main())