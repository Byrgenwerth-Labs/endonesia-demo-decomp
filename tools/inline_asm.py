"""Is the assembly of the header's inline functions the original's? Compares each one with every place where the original has it.

The inline functions of src/disp/inline.h and src/src/util.h have no code of their own in the executable: the compiler put them into their callers. The
debug info has the header's line for each instruction there, so every place can be found, without the caller being decompiled. This script compiles each
function of the headers by itself, as the only call in a function of its own, and compares the instructions of the two. Which register holds an address or
a number is left to the caller, so those are left out, and so are the ordinary instructions that the compiler moved in between.

tools/inlines.py uses the result too: it says on which lines of the original's header each function stands."""
import collections
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
import compare
import show
import stabs

HEADERS = ("disp/inline.h", "src/util.h")
FOLDER = "build/inline_asm"


def pure(words):
    """The instructions that only assembly gives, without the registers that the caller chooses"""
    out = []
    for w in words:
        op = w >> 26
        if op in (30, 31, 54, 62):                           # lq, sq, lqc2, sqc2: the address
            out.append(w & ~(31 << 21))
        elif op == 17 and not w >> 21 & 31:                  # mfc1: the number
            out.append(w & ~(31 << 11))
        elif op in (18, 28):
            out.append(w)
    return out


def compiled():
    """{(header, function): instructions} of ours"""
    top = os.path.join(build.ROOT, FOLDER)
    source, names = '#include "common.h"\n', []
    for h in HEADERS:
        with open(os.path.join(build.SRC, h), encoding="utf-8") as f:
            text = f.read()
        os.makedirs(os.path.join(top, "src", os.path.dirname(h)), exist_ok=True)
        with open(os.path.join(top, "src", h), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        source += f'#include "../{h}"\n'
        for m in re.finditer(r"^static inline void (\w+)\(([^)]*)\)", text, re.M):
            args = ", ".join(re.search(r"(\w+)$", p.strip())[1] for p in m[2].split(","))
            source += f"void only_{m[1]}({' '.join(m[2].split())})\n{{\n    {m[1]}({args});\n}}\n"
            names.append((h, m[1]))
    with open(os.path.join(top, "src", "disp", "only.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write(source)
    env = {**os.environ, "HH_SRC": FOLDER + "/src", "HH_BUILD": FOLDER}
    subprocess.run([sys.executable, os.path.join(build.TOP, "tools", "build.py")], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, check=True)
    o = stabs.Elf(os.path.join(top, "obj", "disp", "only.o"))
    text, code = o.section(".text"), {}
    for start, size, name, _is_code in o.symbols():
        if name.startswith("only_"):
            code[name[5:]] = pure(struct.unpack(f"<{size // 4}I", text[start:start + size]))
    return {(h, n): code[n] for h, n in names}


def places(r, records):
    """{(header, line): [(caller, instructions)]}: every unbroken stretch of the original that comes from that line"""
    out = collections.defaultdict(list)
    for f in r.funcs:
        start, size = int(f["address"], 16), int(f["size"])
        at = {a: what for a, _j, kind, what in records.get(start, []) if kind == "line"}
        now, stretch = (0, ""), []
        for i, w in enumerate(struct.unpack(f"<{size // 4}I", r.elf.read(start, size))):
            new = at.get(start + 4 * i, now)
            if new != now and stretch:
                out[now[1], now[0]].append((f["name"], pure(stretch)))
                stretch = []
            now = new
            if now[1] in HEADERS:
                stretch.append(w)
        if stretch:
            out[now[1], now[0]].append((f["name"], pure(stretch)))
    return out


def prove(r, records):
    """{(header, line): (function, places, [callers where it differs])}"""
    ours, theirs, out = compiled(), places(r, records), {}
    for (h, line), found in theirs.items():
        found = [(f, code) for f, code in found if code]
        best = None
        for (h2, name), mine in ours.items():
            if h2 == h:
                n, same = len(mine), 0
                bad = [f for f, code in found if len(code) % n or any(code[i:i + n] != mine for i in range(0, len(code), n))]
                same = sum(len(code) // n for f, code in found if f not in bad)
                if same and (not best or same > best[1]):
                    best = name, same, bad
        if found:
            out[h, line] = best or ("", 0, [f for f, _code in found])
    return out


def owners(r, records):
    """{(header, line): function} for every line that the debug info has of the two headers. A function's opening brace is the last line in front of its
    assembly; what stands between two functions otherwise is the first one's closing brace."""
    proved = {at: name for at, (name, _same, other) in prove(r, records).items() if name and not other}
    out = dict(proved)
    for h in HEADERS:
        lines = sorted({what[0] for rows in records.values() for _a, _j, kind, what in rows if kind == "line" and what[1] == h})
        assembly = [x for x in lines if (h, x) in proved]
        for x in lines:
            before, behind = [a for a in assembly if a < x], [a for a in assembly if a > x]
            if x not in assembly:
                opens = behind and x == max(y for y in lines if y < behind[0])
                out[h, x] = proved[h, behind[0] if opens or not before else before[-1]]
    return out


def main():
    r = compare.Retail()
    result, bad = prove(r, show.cached_records(r.elf, compare.retail_path())), 0
    for (h, line), (name, same, other) in sorted(result.items()):
        bad += bool(other)
        print(f"  {h}:{line:<4} {name or 'nothing of ours':<20} {same:3} places" + (f"; different in {', '.join(other)}" if other else ""))
    lost = [n for h, n in compiled() if n not in {x[0] for x in result.values()}]
    print(f"{len(result)} pieces of assembly in the two headers, {sum(x[1] for x in result.values())} places identical, {bad} pieces with a difference" +
          (f"; no place has {', '.join(lost)}" if lost else ""))
    return bool(bad or lost)


if __name__ == "__main__":
    sys.exit(main())
