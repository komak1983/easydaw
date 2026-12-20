#!/usr/bin/env python3
"""Build EasyDAW for the unit with the audio code linked together.

    SDK=/path/to/enaga-sdk-v1.0.0 python3 -B tools/build.py app --name EasyDAW     -> app/build/APP.ENA
    SDK=... python3 -B tools/build.py --release -o dist                             (Enaga's release_app.py)

Same arguments and same result as Enaga's tools/build_app.py, which this runs, but for where the code sits in
the image. Enaga's app.ld places code file by file, so the functions an audio block runs lie scattered over the
1.1 MB of code and push each other out of the unit's caches (L2: 256 KB, 4 ways of 64 KB). Here they come
first and in one piece:

  tools/hot_text.txt   [hot]   what every audio block runs, between easydaw_hot_begin and easydaw_hot_end
                       [step]  what only a step's block runs (notes started, settings read), between
                               easydaw_step_begin and easydaw_step_end: app/warm.hpp reads it into the cache
                               in the blocks before a step

Each line names a function's section without ".text." (see app/build/app.map), or "archive.a:member.o" for all
of a library member's code. A name the build no longer has matches nothing and costs nothing; a new audio
function that is not in the list still works, only from farther away. docs/DEVELOPERS.md says how to measure
and refresh the list.
"""
import importlib
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
HOT_TEXT = HERE / "hot_text.txt"
ANCHOR = "*(.text .text.* .text:*)"     # app.ld's catch-all for code
LINE = 128                              # L2's line, in bytes


def groups(path=HOT_TEXT):
    """{"hot": [names], "step": [names]} from the list; an unknown group is an error."""
    found, current = {"hot": [], "step": []}, None
    for raw in Path(path).read_text().splitlines():
        line = raw.split("#")[0].strip()
        if not line:
            continue
        if line.startswith("["):
            current = line.strip("[]")
            if current not in found:
                raise ValueError(f"{path}: unknown group [{current}]")
        elif current is None:
            raise ValueError(f"{path}: {line} comes before any [group]")
        else:
            found[current].append(line)
    return found


def patterns(names):
    rows = []
    for name in names:
        if ":" in name:                 # archive.a:member.o
            rows.append(f"*{name}(.text .text.* .text:*)")
        else:                           # GCC's .text.NAME, cl6x's .text:NAME
            rows.append(f"*(.text.{name} .text:{name})")
    return rows


def script(app_ld, found):
    """app.ld's text with the two groups ahead of its catch-all, or None where it has no such statement once
    (another Enaga's app.ld: link as Enaga does)."""
    if app_ld.count(ANCHOR) != 1:
        return None
    pad = "\n        "
    text = (f"/* EasyDAW: the audio code together (tools/hot_text.txt) */{pad}. = ALIGN({LINE});{pad}"
            f"easydaw_hot_begin = .;{pad}{pad.join(patterns(found['hot']))}{pad}easydaw_hot_end = .;{pad}"
            f". = ALIGN({LINE});{pad}easydaw_step_begin = .;{pad}{pad.join(patterns(found['step']))}{pad}"
            f"easydaw_step_end = .;{pad}. = ALIGN({LINE});{pad}")
    return app_ld.replace(ANCHOR, text + ANCHOR)


def wrap(build_app, hot_text=HOT_TEXT):
    """build_app.run with the link's -T app.ld swapped for script()'s copy, written beside the objects
    (app.hot.ld). Every other command runs as it is."""
    real = build_app.run
    if getattr(real, "easydaw", False):
        return

    def run(args, cwd):
        args = list(args)
        if args and str(args[0]) == str(build_app.LD) and "-T" in args[:-1] and Path(hot_text).exists():
            at = args.index("-T") + 1
            text = script(Path(args[at]).read_text(), groups(hot_text))
            if text is None:
                print(f"tools/build.py: {Path(args[at]).name} has no single {ANCHOR}; linked as Enaga does", file=sys.stderr)
            else:
                ordered = Path(cwd) / "app.hot.ld"
                ordered.write_text(text)
                args[at] = ordered
        return real(args, cwd)

    run.easydaw = True
    build_app.run = run


def main(argv=None):
    sdk = os.environ.get("SDK") or os.environ.get("ENAGA_SDK")
    if not sdk or not (Path(sdk) / "tools" / "build_app.py").exists():
        sys.exit("tools/build.py: set SDK to Enaga's SDK folder (the one that holds tools/build_app.py)")
    sys.path.insert(0, str(Path(sdk) / "tools"))
    build_app = importlib.import_module("build_app")
    wrap(build_app)
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:1] == ["--release"]:       # Enaga's release_app.py (the catalogue's package), linked the same way
        return importlib.import_module("release_app").main(argv[1:])
    return build_app.main(argv)


if __name__ == "__main__":
    sys.exit(main())
