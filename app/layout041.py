#!/usr/bin/env python3
"""(0.41) DABKE's pass over the LLVM IR of each unit before its code is made (fm1.toml ir_pass: fm1-base's build runs
`layout041.py IN.ll OUT.ll [UNIT]`, UNIT an o2 unit's path, none for the unity build). With it every function and
constant of 0.40 sits where 0.40 has it (dabke.h DAB41_CODE), from two lists in fm1.toml:

  layout_inline = ["UNIT FUNCTION", ...]   a function of fm1-base's (not changed here) written into every function that
      calls it (LLVM's alwaysinline). The FM-1's compiler never writes a function into one placed in another section
      unless told to: 0.41's code, placed after 0.40's, would call it, a function of its own among 0.40's
  layout_pad = ["UNIT FUNCTION BYTES", ...]   that many zero bytes just before the function (LLVM's prefix data, in its
      own section, before its first instruction): the function after one 0.41 made shorter starts where it did in 0.40

UNIT: "unity" (fm1-base's device/unity.c: the platform and app.c) or an o2 unit's path (dabke.c). A function named that
is not defined in its unit, or a size that is not a whole number of instructions' bytes (even), stops the build."""
import re
import sys
from pathlib import Path


def lists():
    """fm1.toml's layout_inline and layout_pad (lists of strings, over one line or several)"""
    def bare(line):                      # the line without its comment (a # outside the quotes)
        q = False
        for i, c in enumerate(line):
            if c == '"':
                q = not q
            elif c == "#" and not q:
                return line[:i]
        return line
    text = "\n".join(bare(l) for l in (Path(__file__).resolve().parent / "fm1.toml").read_text().splitlines())
    out = {}
    for key in ("layout_inline", "layout_pad"):
        m = re.search(r"^" + key + r"\s*=\s*\[(.*?)\]", text, re.S | re.M)
        out[key] = re.findall(r'"([^"]*)"', m.group(1)) if m else []
    return out


def main():
    src, dst = sys.argv[1], sys.argv[2]
    unit = sys.argv[3] if len(sys.argv) > 3 else "unity"
    conf = lists()
    inline, pad = set(), {}
    for e in conf["layout_inline"]:
        u, f = e.split()
        if u == unit:
            inline.add(f)
    for e in conf["layout_pad"]:
        u, f, n = e.split()
        if u == unit:
            if int(n) <= 0 or int(n) % 2:
                raise SystemExit(f"layout041: {e}: the bytes are a whole number of instructions' (even, more than 0)")
            pad[f] = int(n)
    lines = Path(src).read_text().split("\n")
    seen = set()
    for i, l in enumerate(lines):
        m = re.match(r"^define\b.*?@([\w.$]+)\(", l)
        if not m or (m.group(1) not in inline and m.group(1) not in pad):
            continue
        f = m.group(1)
        if not l.endswith("{") or re.search(r"\b(prefix|prologue|personality)\b|!\w", l):
            raise SystemExit(f"layout041: {unit} {f}: its definition reads otherwise than this pass knows:\n{l}")
        head = l[:-1].rstrip()
        if f in inline:
            head += " alwaysinline"
        if f in pad:
            head += f" prefix [{pad[f]} x i8] zeroinitializer"
        lines[i] = head + " {"
        seen.add(f)
    missing = sorted((inline | set(pad)) - seen)
    if missing:
        raise SystemExit(f"layout041: {unit}: not defined here: {', '.join(missing)}")
    Path(dst).write_text("\n".join(lines))
    for f in sorted(seen):
        print(f"layout041 {unit}: {f}" + (" written into its callers" if f in inline else "")
              + (f", {pad[f]} B before it" if f in pad else ""))


if __name__ == "__main__":
    main()
