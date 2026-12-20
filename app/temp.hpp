// EasyDAW: marks for code by how often it runs (docs/DEVELOPERS.md, "Hot, step, cold").
//
// The unit's cache (L2, 256 KB, shared by code and data) is the bottleneck, not its arithmetic: the code an audio
// block runs has to stay in it. Code that runs once a step (a note started, its settings read) is not worth the
// room -O3 gives it: EASYDAW_STEP_CODE compiles one function for size, whatever its file's flags. Per-sample
// loops stay at their file's flags. tools/hot_text.txt lists both kinds for the link (tools/build.py).
#pragma once

#if defined(__GNUC__) && !defined(__clang__)
#define EASYDAW_STEP_CODE __attribute__((optimize("Os")))
#else
#define EASYDAW_STEP_CODE
#endif
// The same for code that runs every block but only reads settings (no loop over samples): small beats fast there too,
// the room it leaves in the cache is worth more than its few cycles.
#define EASYDAW_SMALL_CODE EASYDAW_STEP_CODE
