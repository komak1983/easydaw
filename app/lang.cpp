#include "lang.hpp"

#include <stdint.h>

namespace easydaw {
namespace {

struct Pair { const char *fr, *en; };
const Pair kEnglish[] = {
#include "lang_en.inc"
};
constexpr int kCount = int(sizeof kEnglish / sizeof kEnglish[0]);

bool g_english = false;
uint16_t g_order[kCount];   // the table by its French, for a binary search (sorted the first time)
bool g_sorted = false;

constexpr int kBuffers = 6, kLength = 48;
char g_out[kBuffers][kLength];
int g_next = 0;

// French key k against n characters of s: <0, 0, >0 like strcmp.
int compare(const char *k, const char *s, int n) {
    for (int i = 0; i < n; i++) {
        if (k[i] != s[i]) return k[i] == 0 ? -1 : (unsigned char)k[i] - (unsigned char)s[i];
    }
    return k[n] == 0 ? 0 : 1;
}
int compare_keys(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}
void sort() {
    for (int i = 0; i < kCount; i++) g_order[i] = uint16_t(i);
    for (int gap = kCount / 2; gap > 0; gap /= 2)   // (shell sort, once: a few hundred texts)
        for (int i = gap; i < kCount; i++) {
            const uint16_t v = g_order[i];
            int j = i;
            for (; j >= gap && compare_keys(kEnglish[g_order[j - gap]].fr, kEnglish[v].fr) > 0; j -= gap)
                g_order[j] = g_order[j - gap];
            g_order[j] = v;
        }
    g_sorted = true;
}
const char *find(const char *s, int n) {
    int lo = 0, hi = kCount - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = compare(kEnglish[g_order[mid]].fr, s, n);
        if (c == 0) return kEnglish[g_order[mid]].en;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return nullptr;
}
bool word(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '#' || c == '\''; }

}  // namespace

void set_english(bool on) { g_english = on; }
bool english() { return g_english; }

const char *tr(const char *s) {
    if (!g_english || !s || !s[0]) return s;
    for (int b = 0; b < kBuffers; b++)
        if (s == g_out[b]) return s;
    if (!g_sorted) sort();
    char *out = g_out[g_next];
    g_next = (g_next + 1) % kBuffers;
    int len = 0;
    while (s[len]) len++;
    int o = 0, p = 0;
    while (p < len && o < kLength - 1) {
        // A piece starts here (at the start, or after a sign or a space): its longest known text, ending where a
        // word ends.
        const bool start = s[p] != ' ' && (p == 0 || !word(s[p - 1]) || !word(s[p]));
        const char *en = nullptr;
        int end = p;
        if (start)
            for (int e = len; e > p && !en; e--)
                if (e == len || !word(s[e]) || !word(s[e - 1])) {
                    en = find(s + p, e - p);
                    if (en) end = e;
                }
        if (en) {
            for (int i = 0; en[i] && o < kLength - 1; i++) out[o++] = en[i];
            p = end;
        } else if (word(s[p])) {
            while (p < len && word(s[p]) && o < kLength - 1) out[o++] = s[p++];   // a word not known: as it is
        } else {
            out[o++] = s[p++];
        }
    }
    out[o] = 0;
    return out;
}

int lang_count() { return kCount; }
const char *lang_fr(int i) { return kEnglish[i].fr; }
const char *lang_en(int i) { return kEnglish[i].en; }

}  // namespace easydaw
