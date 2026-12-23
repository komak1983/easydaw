#!/usr/bin/env python3
"""The try page's module, web/app.wasm: the app's own code compiled to WebAssembly with Enaga's stand-in host.

    git clone --branch v1.0.0 https://github.com/seawaffle/enaga ~/enaga
    ENAGA=~/enaga EMSDK=~/emsdk python3 -B web/build.py        # then: python3 -m http.server -d web

Needs Enaga's repository (its tools/web.py isn't in the SDK) and Emscripten. The module isn't committed.
"""
import os
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(Path(os.environ["ENAGA"]).expanduser() / "tools"))
import web  # noqa: E402

own = web.sources
web.sources = lambda app, folders=("",): [*own(app, folders)[:3], (HERE / "host_extra.cpp", []), *own(app, folders)[3:]]
web.COMMON.append("-w")
# Memory taken once: growing it while the music plays would be heard.
web.LINK[:] = [f for f in web.LINK if "INITIAL_MEMORY" not in f] + ["-sINITIAL_MEMORY=96MB"]
wasm = web.build(HERE.parent / "app", HERE.parent / "app" / "build" / "web")
shutil.copyfile(wasm, HERE / "app.wasm")
print(f"web/app.wasm: {wasm.stat().st_size} bytes")
