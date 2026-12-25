// The WAV files of a folder the user filled on a computer: their names, in order (stems.cpp, kits.cpp).
#pragma once

#include <stdint.h>

namespace easydaw::wav_names {

constexpr uint32_t kText = 64;

inline char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; }
inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline void copy_text(char *out, const char *from) {
    uint32_t n = 0;
    for (; from[n] && n + 1 < kText; n++) out[n] = from[n];
    out[n] = 0;
}
inline bool same_text(const char *a, const char *b) {
    while (*a && upper(*a) == upper(*b)) a++, b++;
    return upper(*a) == upper(*b);
}
// By name, a number inside as a number: 2-BASS before 10-KEYS.
inline bool before(const char *a, const char *b) {
    while (*a && *b) {
        if (digit(*a) && digit(*b)) {
            uint32_t x = 0, y = 0;
            while (digit(*a)) x = x * 10 + uint32_t(*a++ - '0');
            while (digit(*b)) y = y * 10 + uint32_t(*b++ - '0');
            if (x != y) return x < y;
        } else {
            if (upper(*a) != upper(*b)) return upper(*a) < upper(*b);
            a++, b++;
        }
    }
    return !*a && *b;
}
inline bool is_wav(const char *name) {
    uint32_t n = 0;
    while (name[n]) n++;
    return n > 4 && n < kText && name[0] != '.' && same_text(name + n - 4, ".WAV");   // (.: what a Mac leaves beside each file)
}

}  // namespace easydaw::wav_names
