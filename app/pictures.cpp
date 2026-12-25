#include "pictures.hpp"

#include <stdint.h>

namespace easydaw {
namespace {

#include "pictures.inc"
static_assert(sizeof kPictureIcons / sizeof kPictureIcons[0] == kPictureCount, "an icon a picture");

struct Named { const char *name; Picture picture; };
const Named kNamed[] = {
    {"> REVERB", kPicReverb}, {"> DELAI", kPicDelay}, {"TPS DELAI", kPicDelay}, {"FLANGER", kPicFlanger}, {"LARGEUR", kPicWidth}, {"DISTO", kPicDisto},
    {"DISTO SON", kPicDisto}, {"DISTO OSC", kPicDisto}, {"SATURATION", kPicDisto}, {"ECRASE", kPicCrush}, {"TRITURE", kPicCrush},
    {"LOFI", kPicLofi}, {"CRUNCH", kPicCrunch}, {"CRUNCH SON", kPicCrunch}, {"FILTRE", kPicFilter},
    {"COUPURE", kPicFilter}, {"RESO", kPicReso}, {"RESONANCE", kPicReso}, {"ENVELOPPE", kPicEnv}, {"WAH", kPicEnv}, {"TYPE", kPicType}, {"COMPRESSE", kPicComp},
    {"COMPRESS", kPicComp}, {"POMPE", kPicPump}, {"PUNCH", kPicPunch}, {"HACHE", kPicChop}, {"AUTOPAN", kPicPan},
    {"VIBRATO", kPicVibrato}, {"VAGUE", kPicVibrato}, {"TREMOLO", kPicTremolo}, {"OCTAVE", kPicOctave}, {"OCTAVE +", kPicOctave}, {"BITS", kPicCrush}, {"ECHANT", kPicCrunch}, {"FLOU", kPicBlur},
    {"ATTAQUE", kPicAttack}, {"RELACHE", kPicRelease}, {"REV TAILLE", kPicRoom}, {"DUB", kPicDub}, {"PEIGNE", kPicComb},
    {"BEGAIE", kPicStutter}, {"ROBOT", kPicRobot}, {"UNISSON", kPicUnison}, {"GRAIN SON", kPicGrain}, {"NUAGE SON", kPicCloud}, {"CHUTE HAUTEUR", kPicFall}, {"TENSION", kPicTension}, {"SCRATCH", kPicScratch}, {"ANNEAU", kPicRing},
    {"FORME", kPicWave}, {"LARGEUR ONDE", kPicWave}, {"SYNC", kPicSync}, {"TENUE", kPicRelease}, {"ARRET BANDE", kPicStop}, {"ACCELERE", kPicStutter}};

// Sine, a turn = 256: -127 to 127.
int wave(int turn) {
    static const int8_t kQuarter[17] = {0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127};
    const int t = turn & 127, q = t > 64 ? 128 - t : t, i = q >> 2;
    const int v = i >= 16 ? 127 : kQuarter[i] + (kQuarter[i + 1] - kQuarter[i]) * (q & 3) / 4;
    return turn & 128 ? -v : v;
}
int most(int a, int b) { return a > b ? a : b; }
int least(int a, int b) { return a < b ? a : b; }

// The picture's inside: drawn from its own top left, kept within it.
struct Pen {
    enaga::Canvas &canvas;
    int x, y, w, h;
    uint8_t ink, mid, faint;
    int last = 0;
    void dot(int i, int j, uint8_t g) { if (unsigned(i) < unsigned(w) && unsigned(j) < unsigned(h)) canvas.pixel(x + i, y + j, g); }
    void box(int i, int j, int bw, int bh, uint8_t g) {
        if (i < 0) bw += i, i = 0;
        if (j < 0) bh += j, j = 0;
        bw = least(bw, w - i), bh = least(bh, h - j);
        if (bw > 0 && bh > 0) canvas.rect(x + i, y + j, bw, bh, g);
    }
    void bar(int i, int bw, int high, uint8_t g) { box(i, h - high, bw, high, g); }   // standing on the bottom
    // A curve, a column at a time: joined to the column before.
    void trace(int i, int j, uint8_t g) {
        j = j < 0 ? 0 : j >= h ? h - 1 : j;
        if (i == 0) last = j;
        const int from = j > last ? last + 1 : j, to = j < last ? last - 1 : j;
        box(i, from, 1, to - from + 1, g);
        last = j;
    }
    void hill(int i, int high) {                       // a column of a filled shape, its edge in ink
        high = high < 1 ? 1 : high > h ? h : high;
        bar(i, 1, high, faint);
    }
    void person(int i, int j) { box(i - 1, j - 5, 3, 2, ink), box(i - 2, j - 2, 5, 3, ink); }   // who listens, the feet at j
};

Pen ground(enaga::Canvas &canvas, int x, int y, int w, int h, int look) {
    const uint8_t back = look == 2 ? 15 : look == 1 ? 5 : 0;
    canvas.rect(x + 1, y, w - 2, h, back), canvas.rect(x, y + 1, w, h - 2, back);
    if (look == 0 || look == 3) {
        const uint8_t rim = look == 3 ? 15 : 5;
        canvas.rect(x + 1, y, w - 2, 1, rim), canvas.rect(x + 1, y + h - 1, w - 2, 1, rim);
        canvas.rect(x, y + 1, 1, h - 2, rim), canvas.rect(x + w - 1, y + 1, 1, h - 2, rim);
    }
    return {canvas, x + 3, y + 3, w - 6, h - 6, uint8_t(look == 2 ? 0 : 15), uint8_t(look == 2 ? 5 : 11), uint8_t(look == 2 ? 9 : look == 1 ? 9 : 6)};
}

// The song's DELAI, a ping-pong (WideEcho): a ball over a net, from side to side. more: how many times it comes back
// (0-127); time: how long it flies (0-127), so how high.
void ping_pong(Pen &p, int more, int time) {
    const int floor = p.h - 2, right = p.w - 1, times = more ? 1 + more * 4 / 128 : 0;
    p.box(0, p.h - 1, p.w, 1, p.ink);                                                  // the table, its net, the bats
    p.box(p.w / 2, floor - 4, 1, 5, p.mid);
    p.box(0, floor - 9, 2, 8, p.ink), p.box(right - 1, floor - 9, 2, 8, p.ink);
    const int tall = 7 + time * (floor - 10) / 127, span = p.w - 9;
    for (int n = times - 1; n >= 0; n--) {
        const int up = tall * (5 - n) / 5 - n;
        for (int i = 0; i <= span; i++) {
            const int t = i * 2 - span, j = floor - 2 - (up - up * t / span * t / span);
            if (n == 0 || i % 4 < 4 - n) p.dot(4 + i, j, n == 0 ? p.ink : n < 3 ? p.mid : p.faint);
        }
    }
    if (times) p.box(p.w / 2 - 2, floor - 3 - tall, 4, 3, p.ink), p.box(p.w / 2 - 1, floor - 4 - tall, 2, 5, p.ink);   // the ball
    else p.box(3, floor - 4, 3, 3, p.ink);
}
// DUB, a tape echo on the whole song (simon: the effect is the tape, not a loudspeaker): two reels, turning as the knob
// turns (time: 0 off, to 127), the tape between them over its head, warped as the sound is; below, the repeats wearing out.
void tape_echo(Pen &p, int time, uint8_t back) {
    constexpr int r = 7, r2 = r * r + r / 2;
    const int cj = p.h - r - 1, right = p.w - 1 - r, mid = p.w / 2, top = cj - r;
    for (int j = -r; j <= r; j++) {
        int half = r;
        while (half * half + j * j > r2) half--;
        p.box(r - half, cj + j, 2 * half + 1, 1, p.ink), p.box(right - half, cj + j, 2 * half + 1, 1, p.ink);
    }
    for (int n = 0; n < 3; n++) {                      // each reel's three holes: what is seen to turn
        const int t = time * 6 + n * 85, i = (wave(t + 64) * 4 + 508) / 127 - 4, j = (wave(t) * 4 + 508) / 127 - 4;
        p.box(r + i, cj + j, 2, 2, back), p.box(right + i, cj + j, 2, 2, back);
    }
    const int span = right - r, by = time ? 1 + time * 3 / 127 : 0;
    for (int i = 0; i <= span; i++) {                  // the tape, held at the reels
        const int held = least(least(i, span - i) * 16, 127);
        const int up = (wave(i * 512 / span + time * 8) * held / 127 * by + 127 * 4 + 63) / 127 - 4;
        p.box(r + i, top - up, 1, 2, p.ink);
    }
    p.box(mid - 1, top + 3, 3, 1, p.ink), p.box(mid - 3, top + 4, 7, 4, p.ink);     // the head
    const int gap = 4 + time * 3 / 127;
    for (int n = 0; time && n < 4; n++) p.box(mid - gap * 3 / 2 - 1 + n * gap, p.h - 5 + n, 3, 5 - n, n < 1 ? p.ink : n < 3 ? p.mid : p.faint);
}
// A music note standing on j, high tall.
void note(Pen &p, int i, int j, int high, int head, uint8_t g) {
    const int fat = high > 14 ? 4 : high > 6 ? 3 : 2;
    p.box(i, j - fat + 1, head, fat, g);
    p.box(i + head - 1, j - high + 1, 1, high, g);
    if (high > 8) p.box(i + head, j - high + 2, 2, 2, g);
}

// The oscillator's wave at a turn (256 a cycle), -127 to 127, as BassVoice and ChipVoice make it, a little plainer to be read. c: 0 a saw towards a
// square (LARGEUR brings the square in, thinner), 1 a sine, 2 the string (FORME: where it is plucked), 3 the 8 BITS (triangle, square, noise).
int shape_at(int turn, const PictureValues &v) {
    const int t = turn & 255, f = v.a, w = v.b, edge = 128 - 102 * w / 127;
    const int pulse = t < edge ? 127 : -127, saw = 127 - t;
    if (v.c == 3) {
        const int thin = 128 - 120 * w / 127, tri = t < thin ? 254 * t / thin - 127 : 127 - 254 * (t - thin) / (256 - thin);
        const int box = t < thin ? 127 : -127, n = (turn + 32) / 11, noise = (((n * 7349) ^ (n * n * 421)) >> 2 & 255) - 128;
        return f <= 42 ? (tri * (42 - f) + box * f) / 42 : f <= 85 ? box : (box * (127 - f) + noise * (f - 85)) / 42;
    }
    if (v.c == 2) {
        const int at = 64 - 51 * f / 127, string = t < at ? 127 * t / at : t < 256 - at ? 127 - 254 * (t - at) / (256 - 2 * at) : -127 + 127 * (t - 256 + at) / at;
        return (string * 127 + pulse * w) / (127 + w);
    }
    if (v.c == 1) return ((wave(t) * (127 - f) + (t < 128 ? 127 : -127) * f) + pulse * w) / (127 + w);
    const int square = f + (127 - f) * least(w * 3, 127) / 127;
    return (saw * (127 - square) + pulse * square) / 127;
}
// SYNC: a saw up to four times faster, begun again at each turn of the note's own (256 a turn).
int synced_at(int turn, int a) { return (((turn & 255) * (127 + 3 * a) / 127) & 255) - 128; }

}  // namespace

Picture picture_of(const char *name) {
    for (const Named &n : kNamed) {
        int i = 0;
        while (n.name[i] && n.name[i] == name[i]) i++;
        if (!n.name[i] && !name[i]) return n.picture;
    }
    return kNoPicture;
}

void picture_icon(enaga::Canvas &canvas, Picture p, int x, int y, uint8_t grey) {
    if (p < 0 || p >= kPictureCount) return;
    for (int j = 0; j < 9; j++)
        for (int i = 0, row = kPictureIcons[p][j]; row; i++, row = (row << 1) & 0x7FF)
            if (row & 0x400) canvas.pixel(x + i, y + j, grey);
}

void draw_wave_icon(enaga::Canvas &canvas, Picture p, int x, int y, uint8_t grey, const PictureValues &v) {
    Pen pen{canvas, x, y, 11, 9, grey, grey, grey};
    for (int i = 0; i < 11; i++) pen.trace(i, 4 - (p == kPicSync ? synced_at(i * 47, v.a) : shape_at(i * 30 - 28, v)) * 4 / 127, grey);
}

void draw_echoes(enaga::Canvas &canvas, int x, int y, int w, int h, int look, int times, float steps, int keep) {
    Pen p = ground(canvas, x, y, w, h, look);
    // The notes played again (simon: not the DELAI, which repeats the sound): each a note, on its step, smaller and smaller.
    for (int s = 0; s < 17; s++) p.dot(1 + s * (p.w - 6) / 16, p.h - 1, p.faint);     // the steps
    const int tall = p.h * 4 / 5, head = steps < 2.0f ? 2 : 4;
    note(p, 0, p.h - 3, tall, head, p.ink);
    int high = tall * 128;
    const float apart = steps < 1.0f ? 0.4f + 0.6f * steps : steps;                     // (a part of a step: closer, still seen one by one)
    for (int i = 1; i <= times && float(i) * apart <= 16.0f; i++) {
        high = high * keep / 128;
        note(p, int(float(i) * apart * float(p.w - 6) * (1.0f / 16.0f)), p.h - 3, most(high / 128, 3), head, i < 3 ? p.mid : p.faint);
    }
}

void draw_arpeggio(enaga::Canvas &canvas, int x, int y, int w, int h, int look, int mode, int octaves, int speed) {
    Pen p = ground(canvas, x, y, w, h, look);
    if (octaves == 0 && mode) {                        // STRUM: a chord's notes once, one just after the other, then held
        const int apart = 2 + (127 - speed) / 4;
        for (int i = 0; i < 4; i++) {
            const int n = mode == 2 || mode == 4 ? 3 - i : mode == 5 ? (i * 2 + 1) % 5 % 4 : i, from = 2 + i * apart;
            p.box(from, p.h - 6 - n * (p.h - 8) / 4, p.w - 4 - from, 2, p.ink);
        }
        return;
    }
    const int notes = 3 * (octaves ? octaves : 1), gap = mode ? 4 + (127 - speed) / 12 : 0;
    const int around = notes * 2 - 2;
    for (int i = 0; i < (gap ? p.w / gap + 1 : notes); i++) {
        const int turn = i % around, there = turn < notes ? turn : around - turn;
        const int n = !gap ? i : mode == 1 ? i % notes : mode == 2 ? notes - 1 - i % notes : mode == 3 ? there
                    : mode == 4 ? notes - 1 - there : (i * 7 + i * i * 3) % notes;
        p.box(gap ? i * gap : p.w / 2 - 4, p.h - 3 - n * (p.h - 3) / 8, gap ? 3 : 8, 2, p.ink);   // (OFF: the chord at once)
    }
}

void draw_picture(enaga::Canvas &canvas, Picture pic, int x, int y, int w, int h, int look, const PictureValues &v) {
    Pen p = ground(canvas, x, y, w, h, look);
    const int a = v.a < 0 ? 0 : v.a > 127 ? 127 : v.a, b = v.b < 0 ? 0 : v.b > 127 ? 127 : v.b, c = v.c < 0 ? 0 : v.c > 127 ? 127 : v.c;
    const int m = (p.h - 1) / 2, wide = p.w, high = p.h;
    switch (pic) {
    case kPicReverb: case kPicBlur: {                  // a sound, then its tail, thinner as it dies; FLOU: a haze round it
        const bool haze = pic == kPicBlur;
        const int from = haze ? wide / 2 : 3, tail = (haze ? wide / 2 : wide - 3) * a / 127;
        for (int i = 0; i < tail; i++) {
            const int left = 128 - i * 128 / tail;
            const int up = high * left / 128 * (90 + (i * 37 + i * i * 11) % 31) / 128;
            for (int j = 0; j < up; j++)
                if (left > 96 || ((i + j) & 1) == 0) {
                    const uint8_t g = left > 64 ? p.mid : p.faint;
                    const int at = haze ? (high - up) / 2 + j : high - 1 - j;
                    p.dot(from + i, at, g);
                    if (haze) p.dot(from - 1 - i, at, g);
                }
        }
        p.bar(haze ? wide / 2 - 1 : 0, 2, high, p.ink);
        break;
    }
    case kPicDelay: ping_pong(p, a, b); break;
    case kPicDub: tape_echo(p, a, look == 2 ? 15 : look == 1 ? 5 : 0); break;
    case kPicFlanger: {                                // the sound; then its copies fed back, more and more of them (b: how late each; c: each upside down of the one before)
        const int copies = a > 1 ? 1 + a * 4 / 128 : 0, apart = high / 8, top = m - copies * apart / 2;
        for (int k = copies; k >= 0; k--)
            for (int i = 0; i < wide; i++)
                p.trace(i, top + k * apart - wave(i * 8 - k * (3 + b * 16 / 127) + (c ? k * 128 : 0)) * (high / 4) / 127, k == 0 ? p.ink : k == 1 ? p.mid : p.faint);
        break;
    }
    case kPicWave:                                     // the wave itself, two turns of it
        for (int i = 0; i < wide; i++) {
            const int j = m - shape_at(i * 512 / wide, v) * (m - 1) / 127;
            p.box(i, least(j, m), 1, most(j, m) - least(j, m) + 1, p.faint);
        }
        for (int i = 0; i < wide; i++) p.trace(i, m - shape_at(i * 512 / wide, v) * (m - 1) / 127, p.ink);
        break;
    case kPicSync:                                     // three turns of the note; its wave, faster, cut and begun again at each
        for (int k = 0; k < 3; k++) for (int j = 0; j < high; j += 2) p.dot(k * wide / 3, j, p.mid);
        for (int i = 0; i < wide; i++) p.trace(i, m - synced_at((i % (wide / 3)) * 256 / (wide / 3), a) * (m - 2) / 128, p.ink);
        break;
    case kPicWidth: {                                  // a loudspeaker in front, then two, further and further apart
        const int out = (wide / 2 - 4) * a / 127, mid = wide / 2;
        for (int s = -1; s <= 1; s += 2) {
            const int at = mid + s * out - 3;
            p.box(at, 0, 7, 10, p.ink);
            p.box(at + 2, 1, 3, 2, look == 2 ? 15 : look == 1 ? 5 : 0), p.box(at + 2, 5, 3, 3, look == 2 ? 15 : look == 1 ? 5 : 0);
        }
        p.person(mid, high - 1);
        break;
    }
    case kPicDisto:                                    // a wave pushed until it is square
        for (int i = 0; i < wide; i++) {
            const int s = wave(i * 512 / wide) * (32 + a + a * a / 32) / 64;
            p.trace(i, m - (s > 127 ? 127 : s < -127 ? -127 : s) * m / 127, p.ink);
        }
        break;
    case kPicCrush: {                                  // a wave on fewer and fewer levels (b: fewer samples too; c: whole, bits beside it)
        if (c == 1 && a) {
            for (int i = 0; i < wide; i++) p.trace(i, m - wave(i * 256 / wide) * m / 127, p.ink);
            const int bits = 1 + a * 5 / 127;
            for (int k = 0; k < bits; k++) {
                const int i = wide / 2 * (k & 1) + (k / 2 * 2 + 1) * wide / 12;
                p.box(i, k & 1 ? 1 + k % 3 : high - 4 - k % 3, 2, 2, p.mid);
            }
            break;
        }
        const int hold = 1 + b * (wide / 8) / 127;
        const int levels = a == 0 ? 64 : 1 + (127 - a) * 5 / 127;
        for (int i = 0; i < wide; i++) {
            const int s = wave(i / hold * hold * 256 / wide), l = (s * levels + (s < 0 ? -63 : 63)) / 127;
            p.trace(i, m - l * m / levels, p.ink);
        }
        break;
    }
    case kPicCrunch: {                                 // a wave in fewer and fewer samples (b: on fewer levels too)
        const int each = 2 + a * (wide / 5) / 127, rough = 1 + b * (m - 1) / 127;
        for (int i = 0; i < wide; i += each) {
            const int s = wave((i + each / 2) * 256 / wide) * m / 127 / rough * rough;
            if (a == 0) { p.trace(i, m - s, p.ink), p.trace(i + 1, m - s, p.ink); continue; }
            p.box(i, s > 0 ? m - s : m, each - 1, (s > 0 ? s : -s) + 1, p.ink);
        }
        break;
    }
    case kPicLofi: {                                   // a little radio, more and more dust
        const int rx = wide / 2 - 12, ry = 6;
        for (int i = 0, seed = 7; i < a * wide / 80; i++) {
            seed = (seed * 1103 + 12345) & 0x7FFF;
            p.dot(seed % wide, (seed >> 7) % high, seed & 64 ? p.ink : p.faint);
        }
        for (int i = 0; i < 9; i++) p.box(rx + 13 + i, 5 - i * 5 / 8, 1, 1, p.ink);   // its aerial
        p.box(rx, ry, 24, high - ry, p.ink);
        const uint8_t back = look == 2 ? 15 : look == 1 ? 5 : 0;
        p.box(rx + 1, ry + 1, 22, high - ry - 2, back);
        p.box(rx + 4, ry + 3, 5, 8, p.ink), p.box(rx + 3, ry + 4, 7, 6, p.ink), p.box(rx + 5, ry + 5, 3, 4, back);   // the loudspeaker
        p.box(rx + 13, ry + 3, 8, 1, p.ink), p.box(rx + 13 + a * 7 / 127, ry + 2, 1, 4, p.ink);                      // the dial
        p.box(rx + 13, ry + 9, 2, 2, p.ink), p.box(rx + 18, ry + 9, 2, 2, p.ink);
        break;
    }
    case kPicFilter: case kPicReso: case kPicType: {   // what goes through: a the frequency, b the peak, c 0 low 1 band 2 high
        const int cut = 2 + a * (wide - 4) / 127, flat = high * 5 / 8;
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < wide; i++) {
                const int d = i - cut, off = d < 0 ? -d : d;
                int up = c == 1 ? flat - off * 3 / 2 : (c == 2 ? d < 0 : d > 0) ? flat - off * 5 / 2 : flat;
                if (off < 6) up += (high - flat) * b / 127 * (6 - off) / 6;
                up = most(up, 1);
                if (k == 0) p.hill(i, up);
                else p.trace(i, high - up, p.ink);
            }
        break;
    }
    case kPicEnv: {                                    // each note opens the filter (64 up: opens, down: closes), then it falls back (c: it goes there instead)
        const int half = wide / 2, by = (a - 64) * (high / 2 - 1) / 64, fall = 6 + b * (half - 6) / 127;
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < wide; i++) {
                const int t = i % half, left = t < 2 ? 64 + t * 64 : t - 2 < fall ? 128 - (t - 2) * 128 / fall : 0;
                const int up = high / 2 + by * (c == 1 ? 128 - left : left) / 128;
                if (k == 0) p.hill(i, up);
                else p.trace(i, high - up, p.ink);
            }
        for (int n = 0; n < 2; n++) p.box(n * half + 1, high - 4, 3, 3, p.ink);        // the notes
        break;
    }
    case kPicComp: {                                   // loud and soft drawn together (c: further apart)
        static const int8_t kLevels[6] = {122, 45, 90, 32, 110, 58};
        for (int i = 0; i < 6; i++) {
            const int l = c ? kLevels[i] - (122 - kLevels[i]) * kLevels[i] / 122 * a / 127 : kLevels[i] + (92 - kLevels[i]) * a / 138;
            p.bar(i * wide / 6, wide / 6 - 2, high * l / 128, p.ink);
        }
        p.box(0, high - high * (122 - (c ? 0 : 30 * a / 138)) / 128 - 1, wide, 1, p.faint);
        break;
    }
    case kPicPump: {                                   // down at each kick, then back up, later past half way (c: open at each kick, then closed)
        const int half = wide / 2;
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < wide; i++) {
                const int left = least(128, most(0, 128 + (c ? 0 : most(0, a - 64) / 2) - i % half * 150 / half)), kick = left * left / 128, up = high - (high - 2) * a / 127 * (c ? 128 - kick : kick) / 128;
                if (k == 0) p.hill(i, up);
                else p.trace(i, high - up, p.ink);
            }
        break;
    }
    case kPicPunch:                                    // each hit: its attack sharper (64 up) or softer
        for (int i = 0; i < wide; i++) {
            const int t = i % (wide / 3), body = most(0, high * 5 / 8 - t * high / (wide / 2));
            const int edge = t < 3 ? (a - 64) * (high * 3 / 8) / 64 * (3 - t) / 3 : 0;
            p.bar(i, 1, most(1, body + (edge < 0 ? edge * 3 / 2 : edge)), t < 3 && a > 64 ? p.ink : p.mid);
        }
        break;
    case kPicChop: {                                   // cut in time (a: the choice, 0 whole, 1 to 8; b: off the beat, its marks below)
        static const int8_t kCuts[9] = {0, 1, 2, 3, 4, 6, 8, 11, 14};
        const int cuts = kCuts[a > 8 ? 8 : a];
        if (cuts == 0) { p.box(0, high / 5, wide, high * 3 / 5, p.ink); break; }
        const int late = b ? most(1, wide / cuts / 2) : 0;
        for (int i = 0; i < cuts; i++) {
            const int from = i * wide / cuts;
            p.box(from + late, high / 5, least(most(1, wide / cuts * 5 / 9), wide - from - late), high * 3 / 5, p.ink);
            p.box(from, high - 2, 1, 2, p.ink);        // the beat
        }
        break;
    }
    case kPicPan: {                                    // from one side to the other, seen from above
        int was = wide / 2;
        for (int j = 0; j < high; j++) {
            const int at = wide / 2 + wave(j * 256 / (high - 1)) * (wide / 2 - 1) / 127 * a / 127;
            p.box(least(at, was), j, (at > was ? at - was : was - at) + 2, 1, p.ink);
            was = at;
            if (j % 3 == 0) p.dot(0, j, p.faint), p.dot(wide - 1, j, p.faint);
        }
        break;
    }
    case kPicVibrato:                                  // the pitch swinging (b: how fast; c: how late, 0 at once)
        for (int i = 0; i < wide; i++) {
            const int from = c * (wide * 2 / 3) / 127, t = i - from;
            p.trace(i, m - (t < 0 ? 0 : wave(t * (3 + b / 8))) * m * a / (127 * 127), p.ink);
        }
        break;
    case kPicTremolo:                                  // the level swinging (b: how fast)
        for (int i = 0; i < wide; i++) {
            const int up = m * (127 - a * (127 - wave(i * (3 + b / 8) + 64)) / 254) / 127;
            p.box(i, m - up, 1, 2 * up + 1, p.ink);
        }
        break;
    case kPicOctave:                                   // the note, and the same higher, louder
        p.box(1, high * 5 / 8, wide / 2, high / 4, p.ink);
        if (a) p.box(wide * 3 / 8, high / 8, wide / 2, high / 4, a > 84 ? p.ink : a > 42 ? p.mid : p.faint);
        break;
    case kPicAttack: case kPicRelease: {               // how the note comes, how it goes
        const int long_ = 1 + a * (wide * 3 / 4) / 127;
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < wide; i++) {
                const int t = i - wide / 4;
                const int up = pic == kPicAttack ? least(high, 1 + i * high / long_) : t < 0 ? high : most(1, high - t * high / long_);
                if (k == 0) p.hill(i, up);
                else p.trace(i, high - up, p.ink);
            }
        break;
    }
    case kPicScratch: {                                // the sound, and the place read under the hand: back (left) or on
        const int from = wide / 2, at = from + (a - 64) * (from - 2) / 64;
        for (int i = 0; i < wide; i += 2) {
            const int in = (i * 3) % 22, up = most(1, (m - 2) * (22 - in) / 22 * (96 + wave(i * 23) / 4) / 128);   // (a hit after another)
            p.box(i, m - up, 1, 2 * up + 1, (i > from) != (i > at) ? p.ink : p.faint);
        }
        p.box(at - 1, 0, 3, high, p.ink);
        break;
    }
    case kPicRing: {                                   // a hit cut into even beads by a note (b: higher, closer beads)
        const int each = 18 - b * 13 / 127;
        for (int i = 0; i < wide; i++) {
            const int bead = wave(i % each * 128 / each), left = m * (wide + 8 - i) / (wide + 8);
            const int up = left * (127 * 127 - a * (127 - bead)) / (127 * 127);
            p.box(i, m - up, 1, 2 * up + 1, p.ink);
        }
        break;
    }
    case kPicFall: {                                   // where the note comes from: above (right), below (left), onto its own (the dots)
        const int off = (a - 64) * (m - 1) / 63;
        for (int i = 0; i < wide; i += 3) p.dot(i, m, p.faint);
        int far = off * 256;
        for (int i = 0; i < wide; i++) {
            p.trace(i, m - far / 256, p.ink);
            far -= far * 3 / wide;
        }
        break;
    }
    case kPicTension: {                                // a drum's skin between its two rims: it hangs (left), it is pulled flat (right)
        const int rim = 3, sag = (127 - a) * (high * 2 / 3) / 127, half = wide / 2 - rim;
        p.box(0, 0, rim, high, p.mid), p.box(wide - rim, 0, rim, high, p.mid);
        for (int i = rim; i < wide - rim; i += 3) p.dot(i, 1, p.faint);
        p.last = 1;
        for (int i = rim; i < wide - rim; i++) {
            const int far = i - wide / 2;
            p.trace(i, 1 + sag * (half * half - far * far) / (half * half), p.ink);
        }
        break;
    }
    case kPicStop: {                                   // the tape let go: its speed down to nothing, sooner or later
        const int from = wide / 5, long_ = 2 + a * (wide - from - 2) / 127;
        for (int i = from % 3; i < wide; i += 3) p.dot(i, 0, p.faint);
        for (int i = 0; i < wide; i++) p.trace(i, i < from ? 0 : least(high - 1, (i - from) * (high - 1) / long_), p.ink);
        break;
    }
    case kPicRoom: {                                   // the room round who listens (a: its size, b: its tone, dull to bright)
        const int rw = 13 + (wide - 13) * a / 127, rh = 11 + (high - 11) * a / 127, rx = (wide - rw) / 2;
        const int every = 6 - b * 4 / 127;             // brighter: more light in it
        for (int j = high - rh; j < high; j++)
            for (int i = rx; i < rx + rw; i++) if ((i + j * 2) % every == 0) p.dot(i, j, p.faint);
        p.box(rx, high - rh, rw, 1, p.ink), p.box(rx, high - 1, rw, 1, p.ink);
        p.box(rx, high - rh, 1, rh, p.ink), p.box(rx + rw - 1, high - rh, 1, rh, p.ink);
        p.box(wide / 2 - 3, high - 7, 7, 6, look == 2 ? 15 : look == 1 ? 5 : 0);
        p.person(wide / 2, high - 2);
        break;
    }
    case kPicComb: {                                   // it rings on one note (b): its harmonics stand out (c: every other one alone)
        const int gap = 5 + b * 10 / 127;
        p.box(0, high - 1, wide, 1, p.faint);
        for (int i = 0, n = 0; i < wide; i += c ? 2 * gap : gap, n += c ? 2 : 1) p.bar(i, 2, 2 + (high - 2) * a / 127 * 8 / (8 + n), p.ink);
        break;
    }
    case kPicStutter: {                                // the same bit again and again (b: slowing down, under 0 speeding up, c: how each fades, 64 even)
        int i = 0, gap = a ? 4 + (127 - a) / 10 - (b < 0 ? b / 8 : 0) : wide;
        for (int n = 0; i < wide && n < 40; n++) {
            const int long_ = a ? most(2, gap * 2 / 3) : wide;
            for (int q = 0; q < long_; q++) {
                const int up = c >= 64 ? high - (c - 64) * high * q / (64 * long_) : high - (64 - c) * high * (long_ - q) / (64 * long_);
                p.bar(i + q, 1, most(1, up), p.ink);
            }
            i += gap, gap = most(3, gap + b / 24);
        }
        break;
    }
    case kPicRobot:                                    // a voice's round wave turned into steps on one note (b: its pitch)
        for (int i = 0; i < wide; i++) {
            const int t = i * (4 + b / 10), s = wave(t), q = (s < 0 ? -127 : 127);
            p.trace(i, m - (s * (127 - a) + q * a) / 127 * m / 127, p.ink);
        }
        break;
    case kPicUnison:                                   // the same voice, doubled (b: how far apart)
        for (int k = 0; k < 3; k++) {
            if (k < 2 && a == 0) continue;
            const int off = k == 0 ? -1 : k == 1 ? 1 : 0;
            for (int i = 0; i < wide; i++)
                p.trace(i, m + off * (2 + b * (high / 3 - 2) / 127) - wave(i * 8 + off * b / 4) * (high / 6) / 127, k == 2 ? p.ink : a > 64 ? p.mid : p.faint);
        }
        break;
    case kPicGrain: {                                  // the sound in crumbs (b: their size)
        if (a == 0) { p.box(0, high / 4, wide, high / 2, p.ink); break; }
        const int size = 2 + b * 7 / 127, gap = size + 1 + a / 24;
        for (int i = 0, n = 0; i < wide; i += gap, n++) p.box(i, high / 2 - size / 2 + (n * 5 % 7 - 3) * a / 127 * (high / 2 - size / 2) / 3, size, size, p.ink);
        break;
    }
    case kPicCloud:                                    // the crumbs scattered (b: how high and low)
        if (a == 0) { p.box(0, high / 4, wide, high / 2, p.ink); break; }
        for (int i = 0, seed = 5; i < (10 + a / 3) * wide / 56; i++) {
            seed = (seed * 1103 + 12345) & 0x7FFF;
            const int j = m + ((seed >> 7) % 128 - 64) * (2 + (b + a) * (m - 2) / 254) / 64;
            p.box((i * 23 + (seed & 15)) % (wide - 2), j, 2, 2, seed & 32 ? p.ink : p.mid);
        }
        break;
    default: break;
    }
}

}  // namespace easydaw
