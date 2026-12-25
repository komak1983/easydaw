#!/usr/bin/env python3
"""The sound's code that tools/hot_text.txt leaves out (its names fall behind as functions are added or change).

usage: SDK=... python3 -B tools/hot_check.py [app/build/app.elf] [app/build/app.map]

After tools/build.py: follows every call from EasyDaw::render_job and EasyDaw::audio in the built app (the code the
sound runs), and lists the functions that lie past easydaw_step_end (outside the [hot]/[step] block linked first),
the largest first, with the name to put in hot_text.txt ([hot]: run each block; [step]: at a note or a step). Also the
size of that block. Run it after any change to the sound's code (simon: the hot code must stay in the fast memory).
"""
import bisect
import collections
import os
import re
import subprocess
import sys
from pathlib import Path


def main():
    root = Path(__file__).resolve().parent.parent
    elf = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "app/build/app.elf"
    mapf = Path(sys.argv[2]) if len(sys.argv) > 2 else root / "app/build/app.map"
    sdk = os.environ.get("SDK") or os.environ.get("ENAGA_SDK")
    if not sdk:
        sys.exit("tools/hot_check.py: set SDK to Enaga's SDK folder")
    objdump = Path(sdk) / "tools/tic6x/bin/tic6x-elf-objdump"
    dis = subprocess.run([str(objdump), "-d", "-C", str(elf)], capture_output=True, text=True, check=True).stdout
    funcs, refs, cur = {}, collections.defaultdict(set), None
    for line in dis.split("\n"):
        m = re.match(r"^([0-9a-f]{8}) <(.*)>:$", line)
        if m:
            cur = m.group(2)
            funcs[cur] = int(m.group(1), 16)
            continue
        if cur:
            for r in re.findall(r"<([^>+]*)>", line):
                if r != cur:
                    refs[cur].add(r)
    order = sorted((a, n) for n, a in funcs.items())
    size = {n: (order[i + 1][0] - a if i + 1 < len(order) else 0) for i, (a, n) in enumerate(order)}
    roots = [n for n in funcs if n.startswith(("EasyDaw::render_job", "EasyDaw::audio(", "easydaw::Groove::render_part("))]   # (the last one: called through a register)
    seen, todo = set(roots), list(roots)
    while todo:
        for r in refs[todo.pop()]:
            if r in funcs and r not in seen and not r.startswith(("EasyDaw::draw", "EasyDaw::update(")):
                seen.add(r)
                todo.append(r)
    full = mapf.read_text()
    mark = {k: int(v, 16) for v, k in re.findall(r"0x([0-9a-f]+)\s+(easydaw_hot_begin|easydaw_step_end) = \.", full)}
    if len(mark) < 2:
        sys.exit("tools/hot_check.py: no easydaw_hot_begin / easydaw_step_end in the map (built by tools/build.py?)")
    first, last = mark["easydaw_hot_begin"], mark["easydaw_step_end"]
    mp = full.split("Linker script and memory map")[1]
    secs = []
    for m in re.finditer(r"^ (\.text[^\s]*)\s*\n?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)$", mp, re.M):
        a, s = int(m.group(2), 16), int(m.group(3), 16)
        if a and s:
            secs.append((a, s, m.group(1), m.group(4)))
    secs.sort()
    starts = [s[0] for s in secs]
    out = collections.defaultdict(int)
    for n in seen:
        if funcs[n] < last:
            continue
        i = bisect.bisect_right(starts, funcs[n]) - 1
        if i < 0 or funcs[n] >= secs[i][0] + secs[i][1]:
            continue
        sec, obj = secs[i][2], secs[i][3]
        name = obj.split("/")[-1].replace("(", ":").replace(")", "") if sec == ".text" else sec[6:]
        if not re.search(r"_init$|_memory$|guard", name):   # (set up once: not the sound's every block)
            out[name] += size[n]
    print(f"hot + step block: {(last - first) // 1024} KB (the L2 cache: 256 KB for code and data)")
    total = sum(out.values())
    print(f"the sound's code outside it: {total // 1024} KB in {len(out)} sections")
    for name, b in sorted(out.items(), key=lambda kv: -kv[1]):
        print(f"  {b:6d}  {name}")
    return 1 if total > 8192 else 0


if __name__ == "__main__":
    sys.exit(main())
