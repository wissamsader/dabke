#!/usr/bin/env python3
"""(0.42) DABKE's pass over the LLVM IR of each unit before its code is made (fm1.toml ir_pass: fm1-base's build runs
`layout042.py IN.ll OUT.ll [UNIT]`, the unity build first (UNIT none), then each o2 unit in fm1.toml's order, UNIT its
path; IN is the compiler's IR before its optimiser). With it every function, constant and static of 0.41 sits where 0.41
has it, and 0.42's own after all of them (dabke.h DAB42_CODE). What it does:

  0.41's pass, app/layout041.py, as it was: layout_inline, layout_pad (see there)
  layout_arg = ["UNIT FUNCTION N VALUE", ...]: in UNIT, FUNCTION's argument N (counted from 0) read as VALUE, the one
      value every call gives it. 0.41's compiler saw every call and wrote the value in; 0.42 calls it from another unit,
      where the compiler can't see the calls, so the pass writes it in and the function's code stays 0.41's
  the unity build: the panel's 0.42 code (app.c's functions in section .dab42_code_const, its constants .dab42_ro_const
      and statics .dab42_bss) taken out into a unit of its own, written beside OUT as unity.x42.ll, which x42.c's pass
      gives the build (below). The linker places the sections named *_const by file, in the files' order: in the unity
      build's file 0.42's would sit before dabke.o's .dab41_code_const and move 0.41's engine code. What the new unit
      reads or calls of the panel's: fm1.toml
        layout_share = ["NAME", ...]   0.41's own functions and statics there (each out of line in 0.41, kept where 0.41
            has it): one of the unity build's own (static) is given a second name, x42.NAME, which the new unit calls or
            reads (a static: an alias; a function: a name for the assembler only, with the function kept in
            llvm.compiler.used: an alias the optimiser sees renames the function); one already seen from outside
            (app_say), by its name
      every other function of the panel's it calls is written into it (a copy, alwaysinline), with the constants that
      reads (copied into .dab42_ro_const). A static of the panel's that is not shared, or a function of its own
      (noinline, its own section) that is not, stops the build: shared, 0.41's stays where it is; copied, there would
      be two
  dabke.c: its 0.42 functions and statics moved to the module's end, after all of 0.41's
  x42.c: the unit taken out of the unity build (x42.c itself is empty)
  every 0.42 function: no jump tables ("no-jump-tables"="true"): a switch's table is a constant of the file's .rodata,
      among 0.41's
  0.41's order, from app/layout041.txt (written from 0.41's build by `layout042.py --record DIR`, DIR its app/build):
      the linker places a file's sections in the file's order, and the compiler makes them in the order it writes the
      functions (each after the ones it calls, walking from those seen from outside, in the module's order), which
      0.42's calls change. So the unity build's and dabke.c's sections are made first, empty, in 0.41's order (module
      asm), 0.42's after them; and dabke.c's statics are written in 0.41's order, 0.42's after them (the compiler
      writes a static where its first use is, and 0.42's code uses some first). A static of 0.41's that is gone stops
      the build. (Functions sharing a section, .dab41_code_const, are written in the order the compiler comes to them:
      kept by keeping 0.41's calls to them, and the panel's 0.41 functions x42.c calls written last)"""
import re
import struct
import sys
from pathlib import Path

SYM = r'@(?:"[^"]*"|[-a-zA-Z$._][-a-zA-Z$._0-9]*|\d+)'
SIDE = "unity.x42.ll"                   # the unity build's 0.42 panel code, for x42.c's pass
ORDER = Path(__file__).resolve().parent / "layout041.txt"
CODE, RO = '".dab42_code_const"', '".dab42_ro_const"'
PARAM_ATTR = re.compile(r'\b(zeroext|signext|inreg|noalias|nocapture|readonly|readnone|writeonly|returned|nonnull|sret|'
                        r'byval|inalloca|nest|swiftself|swifterror|immarg|noundef)\b|\b(align|dereferenceable|'
                        r'dereferenceable_or_null)\s*(\(\d+\)|\d+)')


def fail(msg):
    raise SystemExit("layout042: " + msg)


def lists():
    """fm1.toml's layout_inline, layout_pad, layout_share and layout_arg (lists of strings, over one line or several)"""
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
    for key in ("layout_inline", "layout_pad", "layout_share", "layout_arg"):
        m = re.search(r"^" + key + r"\s*=\s*\[(.*?)\]", text, re.S | re.M)
        out[key] = re.findall(r'"([^"]*)"', m.group(1)) if m else []
    return out


class Module:
    """a module's lines, and where each function, global, declaration and attribute group is"""
    def __init__(self, lines):
        self.lines = lines
        self.funcs, self.globs, self.decls, self.attrs = {}, {}, {}, {}
        i = 0
        while i < len(lines):
            l = lines[i]
            if l.startswith("define "):
                name = re.search("(" + SYM + r")\(", l).group(1)
                j = i
                while lines[j] != "}":
                    j += 1
                self.funcs[name] = (i, j)
                i = j + 1
                continue
            if l.startswith("declare "):
                self.decls[re.search("(" + SYM + r")\(", l).group(1)] = i
            elif l.startswith("@"):
                self.globs[re.match("(" + SYM + ") = ", l).group(1)] = i
            elif l.startswith("attributes #"):
                self.attrs[int(re.match(r"attributes #(\d+)", l).group(1))] = i
            i += 1

    def text(self, name):
        """a function's body, or a global's initializer (what it refers to)"""
        if name in self.funcs:
            a, b = self.funcs[name]
            return "\n".join(self.lines[a + 1:b + 1]) + " " + self.lines[a].split(")", 1)[-1]
        return self.lines[self.globs[name]].split("=", 1)[1]

    def refs(self, name):
        return set(re.findall(SYM, self.text(name))) - {name}

    def internal(self, name):
        l = self.lines[self.funcs[name][0]] if name in self.funcs else self.lines[self.globs[name]]
        return re.match(r"(define|" + SYM + r" =) (internal|private)\b", l) is not None


def balanced(s, i):
    """the index just past the bracket that closes the one at s[i]"""
    pair = {"(": ")", "[": "]", "{": "}", "<": ">"}
    depth, j, q = 0, i, False
    while j < len(s):
        c = s[j]
        if c == '"':
            q = not q
        elif not q and c in pair:
            depth += 1
        elif not q and c in pair.values():
            depth -= 1
            if not depth:
                return j + 1
        j += 1
    fail(f"unbalanced: {s[i:i + 80]}")


def signature(line, name):
    """a define line's return (with its attributes), its parameters (types and attributes) and its attribute group"""
    m = re.match(r"define\s+((?:(?:internal|private|dso_local|hidden|protected|unnamed_addr|local_unnamed_addr)\s+)*)",
                 line)
    at = line.index(name + "(")
    ret = line[m.end():at].strip()
    end = balanced(line, at + len(name))
    params = line[at + len(name) + 1:end - 1]
    grp = re.search(r"#(\d+)", line[end:])
    return ret, params, grp.group(0) if grp else ""


def split_top(types):
    """a parameter list split at its top level (each parameter with its attributes and name)"""
    out, cur, depth = [], "", 0
    for c in types:
        if c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
        if c == "," and not depth:
            out.append(cur)
            cur = ""
        else:
            cur += c
    if cur.strip():
        out.append(cur)
    return out


def plain(types):
    """a parameter list's types alone (no attributes, no names)"""
    res = []
    for p in split_top(types):
        p = PARAM_ATTR.sub("", p)
        p = re.sub(r"\s%[-\w.$]+\s*$", "", p)          # (a name)
        res.append(" ".join(p.split()))
    return ", ".join(res)


def fn_type(line, name):
    """a defined function's type, as a pointer to it is written"""
    ret, params, _ = signature(line, name)
    rt = re.sub(r"^((fastcc|coldcc|ccc|cc \d+)\s+)", "", " ".join(PARAM_ATTR.sub("", ret).split()))
    return f"{rt} ({plain(params)})"


def gtype(line):
    """a global's type"""
    m = re.match(SYM + r" = (?:[a-z_]+\s+)*?(?:global|constant)\s+", line)
    s = line[m.end():]
    if s[0] in "[{<":
        t = s[:balanced(s, 0)]
    else:
        t = re.match(r'(%"[^"]*"|%[-\w.$]+|[a-z]\w*)', s).group(1)
    rest = s[len(t):]
    while rest.startswith("*"):
        t, rest = t + "*", rest[1:]
    return t


def rename(text, names):
    """each @NAME of names written @x42.NAME"""
    if not names:
        return text
    alt = "|".join(re.escape(n[1:]) for n in sorted(names, key=len, reverse=True))
    return re.sub(r"@(" + alt + r")(?![-\w.$])", r"@x42.\1", text)


def no_jump_tables(mod_lines, attrs, groups, extra):
    """for each attribute group of groups, its copy with "no-jump-tables"="true" (new numbers, written into extra):
    old number -> new"""
    top = max(attrs) + 1
    new = {}
    for g in sorted(groups):
        l = mod_lines[attrs[g]]
        if '"no-jump-tables"="false"' in l:
            body = l.replace('"no-jump-tables"="false"', '"no-jump-tables"="true"')
        elif '"no-jump-tables"=' not in l:
            body = l[:l.rindex("}")] + '"no-jump-tables"="true" }'
        else:
            body = l
        new[g] = top
        extra.append(re.sub(r"^attributes #\d+", f"attributes #{top}", body))
        top += 1
    return new


def regroup(line, new):
    """a define line's attribute group (#N after its parameters) changed by new"""
    name = re.search("(" + SYM + r")\(", line).group(1)
    end = balanced(line, line.index(name + "(") + len(name))
    tail = re.sub(r"#(\d+)", lambda m: f"#{new.get(int(m.group(1)), int(m.group(1)))}", line[end:], count=1)
    return line[:end] + tail


def module_asm(lines, asm):
    """lines of module asm (each a line of the assembler's), after the module's target lines"""
    at = max(i for i, l in enumerate(lines[:12]) if l.startswith(("source_filename", "target ")))
    lines[at + 1:at + 1] = ['module asm "' + a.replace('"', "\\22") + '"' for a in asm]


def inline_pad(lines, unit, conf):
    """0.41's pass (app/layout041.py): layout_inline, layout_pad"""
    inline, pad = set(), {}
    for e in conf["layout_inline"]:
        u, f = e.split()
        if u == unit:
            inline.add(f)
    for e in conf["layout_pad"]:
        u, f, n = e.split()
        if u == unit:
            if int(n) <= 0 or int(n) % 2:
                fail(f"{e}: the bytes are a whole number of instructions' (even, more than 0)")
            pad[f] = int(n)
    seen = set()
    for i, l in enumerate(lines):
        m = re.match(r"^define\b.*?@([\w.$]+)\(", l)
        if not m or (m.group(1) not in inline and m.group(1) not in pad):
            continue
        f = m.group(1)
        if not l.endswith("{") or re.search(r"\b(prefix|prologue|personality)\b|!\w", l):
            fail(f"{unit} {f}: its definition reads otherwise than this pass knows:\n{l}")
        head = l[:-1].rstrip()
        if f in inline:
            head += " alwaysinline"
        if f in pad:
            head += f" prefix [{pad[f]} x i8] zeroinitializer"
        lines[i] = head + " {"
        seen.add(f)
    missing = sorted((inline | set(pad)) - seen)
    if missing:
        fail(f"{unit}: not defined here: {', '.join(missing)}")
    for f in sorted(seen):
        print(f"layout042 {unit}: {f}" + (" written into its callers" if f in inline else "")
              + (f", {pad[f]} B before it" if f in pad else ""))


def arg_value(lines, unit, conf):
    """layout_arg: a function's argument read as the one value every call gives it"""
    M = Module(lines)
    for e in conf["layout_arg"]:
        u, f, n, v = e.split()
        if u != unit:
            continue
        if "@" + f not in M.funcs or not re.fullmatch(r"-?\d+", v):
            fail(f"layout_arg {e}: no function {f} in {unit}, or {v} not a whole number")
        a, b = M.funcs["@" + f]
        params = split_top(signature(lines[a], "@" + f)[1])
        if int(n) >= len(params) or any(re.search(r"\s%[-\w.$]+\s*$", p) for p in params) \
                or not re.match(r"\s*i\d+\b", params[int(n)]):
            fail(f"layout_arg {e}: {f} has no unnamed whole-number argument {n} (its parameters: {', '.join(params)})")
        arg, k = f"%{n}", 0                 # (unnamed parameters: %0, %1 ..)
        for i in range(a + 1, b + 1):
            lines[i], c = re.subn(re.escape(arg) + r"(?![-\w.$])", v, lines[i])
            k += c
        if k != 1:
            fail(f"layout_arg {e}: {f} reads its argument {n} {k} times, not once (its store to its own place)")
        print(f"layout042 {unit}: {f}'s argument {n} is {v}")


def split_unity(lines, share, side):
    """the unity build's 0.42 panel code out into a module of its own (side); the unity build calling it there"""
    M = Module(lines)
    moved_f = [f for f, (a, _) in M.funcs.items() if "section " + CODE in lines[a]]
    moved_g = [g for g, a in M.globs.items() if re.search(r'section "\.dab42_(ro_const|bss)"', lines[a])]
    moved = set(moved_f) | set(moved_g)
    share = {"@" + s for s in share}
    for s in share:
        if s not in M.funcs and s not in M.globs:
            fail(f"layout_share: {s[1:]} is not defined in the unity build")
    copy_f, copy_g, alias, direct, decl = [], [], set(), set(), set()
    seen, work = set(moved), list(moved)
    while work:
        n = work.pop()
        for r in sorted(M.refs(n)):
            if r in seen:
                continue
            seen.add(r)
            if r in share:
                (alias if M.internal(r) else direct).add(r)
            elif r in M.decls or (r in M.globs and re.match(SYM + r" = external ", lines[M.globs[r]])):
                decl.add(r)
            elif r in M.funcs:
                head = lines[M.funcs[r][0]]
                grp = re.search(r"\) .*?#(\d+)", head)
                own = " section " in head or (grp and re.search(r"\bnoinline\b", lines[M.attrs[int(grp.group(1))]]))
                if own:
                    fail(f"0.42's panel code calls {r[1:]}, a function of its own in the unity build: layout_share "
                         f"(0.41 has it out of line), or not called")
                copy_f.append(r)            # (one seen from outside too, as plat_ms: called by its name, its code
                work.append(r)              # would be in the image where 0.41 has none, the compiler wrote it in)
            elif r in M.globs and not M.internal(r):
                direct.add(r)               # (fm1-base's, seen from outside: by its name)
            elif r in M.globs:
                if not re.search(r" constant ", lines[M.globs[r]]):
                    fail(f"0.42's panel code reads {r[1:]}, a static of the unity build's: layout_share")
                copy_g.append(r)
                work.append(r)
            else:
                fail(f"0.42's panel code refers to {r}, which this pass does not find")
    unused = sorted(s[1:] for s in share - alias - direct)
    if unused:
        fail(f"layout_share: 0.42's panel code does not use {', '.join(unused)}")
    # what stays in the unity build refers to: moved functions (declared there, external now), moved statics
    gone = set()
    for f in moved_f:
        a, b = M.funcs[f]
        gone.update(range(a, b + 1))
    for g in moved_g:
        gone.add(M.globs[g])
    rest = "\n".join(l for i, l in enumerate(lines) if i not in gone)
    used = {r for r in set(re.findall(SYM, rest)) if r in moved}
    # the new module
    head = [l for l in lines[:8] if l.startswith(("source_filename", "target "))]
    x = ["; (0.42) DABKE's panel code placed after all of 0.41's: app/layout042.py, taken out of the unity build"]
    x += [l.replace('"base/device/unity.c"', '"x42.c"') for l in head]
    x += [l for l in lines if re.match(r'%("[^"]*"|[-\w.$]+) = type ', l)]
    for r in sorted(direct | decl):
        if r in M.globs and not re.match(SYM + r" = external ", lines[M.globs[r]]):
            x.append(f"{r} = external global {gtype(lines[M.globs[r]])}")
        elif r in M.globs:
            x.append(lines[M.globs[r]])
        elif r in M.funcs:
            ret, params, grp = signature(lines[M.funcs[r][0]], r)
            x.append(f"declare {ret} {r}({params}) {grp}".rstrip())
        else:
            x.append(lines[M.decls[r]])
    for r in sorted(alias):
        if r in M.globs:
            x.append(f"@x42.{r[1:]} = external global {gtype(lines[M.globs[r]])}")
        else:
            ret, params, grp = signature(lines[M.funcs[r][0]], r)
            x.append(f"declare {ret} @x42.{r[1:]}({params}) {grp}".rstrip())
    for g in moved_g:
        l = rename(lines[M.globs[g]], alias)
        if g in used:
            l = re.sub(r"^(" + SYM + r" = )(internal|private) ", r"\1", l)
        x.append(l)
    for g in copy_g:
        l = rename(lines[M.globs[g]], alias)
        l = re.sub(r', section "[^"]*"', "", l)
        l = re.sub(r"(, align \d+)?$", lambda m: ", section " + RO + (m.group(0) or ""), l, count=1)
        x.append(l)
    groups = set()
    for f in moved_f + copy_f:
        g = re.search(r"#(\d+)", lines[M.funcs[f][0]].split(")", 1)[-1])
        if g:
            groups.add(int(g.group(1)))
    extra = []
    new = no_jump_tables(lines, M.attrs, groups, extra)
    for f in moved_f + copy_f:
        a, b = M.funcs[f]
        body = [rename(l, alias) for l in lines[a:b + 1]]
        d = regroup(body[0], new)
        if f in moved_f:
            d = re.sub(r"^define (internal|private) ", "define ", d)
        else:
            d = re.sub(r"^define (?!internal |private )", "define internal ", d)
            d = re.sub(r"\s*\{$", f" alwaysinline section {CODE} {{", d)
        x.append("")
        x += [d] + body[1:]
    x.append("")
    x += [lines[i] for i in sorted(M.attrs.values())] + extra
    x += [l for l in lines if l.startswith("!")]
    Path(side).write_text("\n".join(x) + "\n")
    # the unity build without it: what it calls of it declared; its statics' second names (aliases, before its first
    # function), its functions' (the assembler's, each function kept in llvm.compiler.used)
    aliases, asm, keep = [], [], []
    for r in sorted(alias):
        if r in M.globs:
            t = gtype(lines[M.globs[r]])
            aliases.append(f"@x42.{r[1:]} = alias {t}, {t}* {r}")
        else:
            asm += [f".globl x42.{r[1:]}", f".set x42.{r[1:]}, {r[1:]}"]
            keep.append(f"i8* bitcast ({fn_type(lines[M.funcs[r][0]], r)}* {r} to i8*)")
    if keep:
        if "@llvm.compiler.used" in M.globs:
            fail("the unity build has an llvm.compiler.used of its own already")
        aliases.append(f"@llvm.compiler.used = appending global [{len(keep)} x i8*] [{', '.join(keep)}], "
                       f'section "llvm.metadata"')
    out, late = [], []
    first_def = min(a for a, _ in M.funcs.values())
    for r in sorted(alias):             # (each a root of the compiler's call graph now, which it walks, callees
        if r in M.funcs:                # first, in the module's order: written last, walked last)
            a, b = M.funcs[r]
            late += [""] + lines[a:b + 1]
            gone.update(range(a, b + 1))
    for i, l in enumerate(lines):
        if i == first_def:
            out += aliases
        if i in gone:
            if i in M.globs.values():
                g = next(n for n, v in M.globs.items() if v == i)
                if g in used:
                    out.append(f"{g} = external global {gtype(l)}")
            elif any(M.funcs[f][0] == i for f in moved_f):
                f = next(f for f in moved_f if M.funcs[f][0] == i)
                if f in used:
                    ret, params, grp = signature(l, f)
                    out.append(f"declare {ret} {f}({params}) {grp}".rstrip())
            continue
        out.append(l)
    end = max(i for i, l in enumerate(out) if l == "}")
    out[end + 1:end + 1] = late
    module_asm(out, asm)
    print(f"layout042 unity: 0.42's {len(moved_f)} functions, {len(moved_g)} constants and statics to x42.c; written "
          f"into them {len(copy_f)} ({', '.join(f[1:] for f in copy_f)}), {len(copy_g)} constants copied; 0.41's "
          f"called there: {', '.join(sorted(r[1:] for r in alias | direct))}")
    return out


def move_last(lines, unit):
    """an o2 unit's 0.42 functions and statics after all of 0.41's, without jump tables"""
    M = Module(lines)
    moved_f = [f for f, (a, _) in M.funcs.items() if "section " + CODE in lines[a]]
    moved_g = [g for g, a in M.globs.items() if re.search(r'section "\.dab42_(ro_const|bss)"', lines[a])]
    groups = set()
    for f in moved_f:
        g = re.search(r"#(\d+)", lines[M.funcs[f][0]].split(")", 1)[-1])
        if g:
            groups.add(int(g.group(1)))
    extra = []
    new = no_jump_tables(lines, M.attrs, groups, extra)
    gone = set(M.globs[g] for g in moved_g)
    for f in moved_f:
        a, b = M.funcs[f]
        gone.update(range(a, b + 1))
    last_glob = max(v for g, v in M.globs.items())
    last_fn = max(max(b for a, b in M.funcs.values()), max(M.decls.values(), default=0))
    out = []
    for i, l in enumerate(lines):
        if i not in gone:
            out.append(l)
        if i == last_glob:
            out += [lines[M.globs[g]] for g in moved_g]
        if i == last_fn:
            for f in moved_f:
                a, b = M.funcs[f]
                out += [""] + [regroup(lines[a], new)] + lines[a + 1:b + 1]
        if i == max(M.attrs.values()):
            out += extra
    print(f"layout042 {unit}: 0.42's {len(moved_f)} functions and {len(moved_g)} statics after 0.41's, no jump tables")
    return out


def static_key(name, line):
    """a static as layout041.txt names it: its name; a string (the compiler's @.str.N, numbered as it goes) by what
    follows it (its type and text)"""
    if re.fullmatch(r"@\.str(\.\d+)?", name):
        return line.split(" = ", 1)[1]
    return name


def order():
    """layout041.txt: for each unit, its sections in 0.41's order ([(name, the assembler's flags)]) and its statics in
    0.41's order ([keys])"""
    out = {}
    for l in ORDER.read_text().splitlines():
        if not l.strip() or l.startswith("#"):
            continue
        unit, kind, rest = l.split(" ", 2)
        secs, statics = out.setdefault(unit, ([], []))
        if kind == "section":
            secs.append(tuple(rest.split(" ", 1)))
        elif kind == "static":
            statics.append(rest)
        else:
            fail(f"{ORDER.name}: {l}")
    return out


def place(lines, unit, layout):
    """0.41's order (layout041.txt): its sections made first, in its order; its statics in its order"""
    if unit not in layout:
        fail(f"{ORDER.name} has nothing of {unit}'s")
    secs, statics = layout[unit]
    M = Module(lines)
    if statics:
        where = {k: i for i, k in enumerate(statics)}
        idx = [i for g, i in sorted(M.globs.items(), key=lambda e: e[1])
               if not g.startswith("@llvm.") and " = alias " not in lines[i]]
        keys = {i: static_key(re.match("(" + SYM + ") = ", lines[i]).group(1), lines[i]) for i in idx}
        missing = set(statics) - set(keys.values())
        if missing:
            fail(f"{unit}: 0.41's statics {', '.join(sorted(missing))} are not here")
        now = sorted(idx, key=lambda i: (where.get(keys[i], len(where)), i))
        moved = sum(1 for a, b in zip(idx, now) if a != b)
        text = [lines[i] for i in now]
        for i, l in zip(idx, text):
            lines[i] = l
        print(f"layout042 {unit}: {len(statics)} statics of 0.41's in 0.41's order ({moved} moved), "
              f"{len(idx) - len(statics)} of 0.42's after them")
    module_asm(lines, [f".section {n},{fl}" for n, fl in secs])
    print(f"layout042 {unit}: {len(secs)} sections made in 0.41's order")
    return lines


def record(build):
    """layout041.txt from 0.41's build (its app/build): unity.o, o2/dabke.o; unity.ll, o2/dabke.ll (the compiler's IR
    before this pass)"""
    out = ["# (0.42) 0.41's order, for app/layout042.py: each unit's sections as 0.41's object has them (the linker",
           "# places a file's sections in that order, with the assembler's flags) and dabke.c's statics in the order",
           "# 0.41's compiler wrote them (a string by its type and text). Written from 0.41's build (release-0.41, its",
           "# package dabke-0.41.fwsc to the byte) by `python3 app/layout042.py --record DIR`, DIR its app/build"]
    for unit, obj, ir in (("unity", "unity.o", None), ("dabke.c", "o2/dabke.o", "o2/dabke.ll")):
        d = (Path(build) / obj).read_bytes()
        shoff, = struct.unpack_from("<I", d, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
        sh = [struct.unpack_from("<10I", d, shoff + i * shentsize) for i in range(shnum)]

        def cstr(off):
            return d[off:d.index(b"\0", off)].decode()
        for i, s in enumerate(sh):
            name, typ, flags, entsize = cstr(sh[shstrndx][4] + s[0]), s[1], s[2], s[9]
            if not flags & 2 or name == ".text":
                continue
            if typ not in (1, 8):
                fail(f"record: {obj} {name}: a section of type {typ}")
            f = ("a" + "w" * bool(flags & 1) + "x" * bool(flags & 4) + "M" * bool(flags & 0x10)
                 + "S" * bool(flags & 0x20))
            out.append(f'{unit} section {name} "{f}",@{"nobits" if typ == 8 else "progbits"}'
                       + (f",{entsize}" if flags & 0x10 else ""))
        if ir:
            for l in (Path(build) / ir).read_text().split("\n"):
                m = re.match("(" + SYM + ") = (.*)", l)
                if m and not m.group(1).startswith("@llvm.") and not re.match(r"(external|extern_weak)\b", m.group(2)):
                    out.append(f"{unit} static {static_key(m.group(1), l)}")
    ORDER.write_text("\n".join(out) + "\n")
    print(f"layout042: {ORDER.name}, {len(out) - 4} lines")


def main():
    if sys.argv[1] == "--record":
        record(sys.argv[2])
        return
    src, dst = sys.argv[1], sys.argv[2]
    unit = sys.argv[3] if len(sys.argv) > 3 else "unity"
    conf = lists()
    side = Path(dst).resolve().parent
    if unit == "x42.c":                 # the unit the unity build's pass took out
        p = next((d / SIDE for d in (side, side.parent) if (d / SIDE).exists()), None)
        if p is None:
            fail(f"x42.c: no {SIDE} (the unity build's pass writes it, before)")
        Path(dst).write_text(p.read_text())
        print(f"layout042 x42.c: {p.name}, the unity build's 0.42 panel code")
        return
    lines = Path(src).read_text().split("\n")
    inline_pad(lines, unit, conf)
    arg_value(lines, unit, conf)
    if unit == "unity":
        (side / SIDE).unlink(missing_ok=True)
        lines = split_unity(lines, conf["layout_share"], side / SIDE)
    else:
        lines = move_last(lines, unit)
    lines = place(lines, unit, order())
    Path(dst).write_text("\n".join(lines))


if __name__ == "__main__":
    main()
