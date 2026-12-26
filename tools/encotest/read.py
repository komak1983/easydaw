#!/usr/bin/env python3
"""ENCOTEST's SIGNALS.BIN: how much each knob's contacts bounce. python3 -B tools/encotest/read.py SIGNALS.BIN

The file: four uint32 (magic, marks, most marks, readings), then two uint32 a mark: the time in cycles / 32 (372 MHz),
and the contacts at that moment (two bits a knob from A, 3 at rest) | the step << 16 | 1 << 24 when read again after a pause.
Steps 0 to 7: A to the right, A to the left, B to the right... 7 s each."""
import struct
import sys

data = open(sys.argv[1], 'rb').read()
magic, count, most, readings = struct.unpack_from('<4I', data)
if magic != 0x4F434E45:
    sys.exit('not a file of ENCOTEST')
marks = struct.unpack_from('<%dI' % (2 * count), data, 16)
print('%d marks%s' % (count, ' (full: the last steps are cut)' if count == most else ''))
print('step          changes   phases under 0.05 ms   median phase')
now, before, seen = 0, marks[0], {}
for i in range(count):
    at, what = marks[2 * i], marks[2 * i + 1]
    now, before = now + (at - before) % (1 << 32), at
    step = what >> 16 & 0xFF
    phase = what >> (2 * (step // 2)) & 3
    turns = seen.setdefault(step, [])
    if not turns or turns[-1][1] != phase:
        turns.append((now * 32 / 372000, phase))
for step, turns in sorted(seen.items()):
    lasted = sorted(b[0] - a[0] for a, b in zip(turns, turns[1:]))
    if lasted:
        print('%s %-9s %9d %15.0f %% %16.3f ms' % ('ABCD'[step // 2], 'to the left' if step & 1 else 'to the right', len(turns) - 1,
                                               100 * sum(d < 0.05 for d in lasted) / len(lasted), lasted[len(lasted) // 2]))
