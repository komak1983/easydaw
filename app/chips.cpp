#include "chips.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.h>
#include <enaga/dsp.hpp>

#include "loops.h"
#include "master.hpp"

#ifdef __TMS320C6X__
#include "chips_code.inc"
#endif

namespace easydaw {
namespace {

constexpr uint32_t kSlots = chips::kSlots, kSlot = chips::kSlot, kLate = chips::kLate;
constexpr float kOne = 4194304.0f, kRate = 0.5f * float(ENAGA_SAMPLE_RATE);   // 1.0 in the chips' numbers; their rate
enum Client : int { kVerb, kDub, kBlur0, kClients = kBlur0 + 3 };

// ---- The sums, as the chips do them (tools/pru): 32-bit numbers, biased by 1 << 28 to be shifted down. ----

inline int32_t times(int32_t v, uint32_t c) {           // v c / 4096
    return int32_t(uint32_t((uint64_t(uint32_t(v) + (1u << 28)) * c) >> 12) - (c << 16));
}
inline int32_t times_quarter(int32_t v, uint32_t c) { return int32_t(uint32_t((uint64_t(uint32_t(v) + (1u << 28)) * c) >> 14) - (c << 14)); }
inline int32_t six(int32_t v) {                          // 0.6016 v
    const uint32_t u = uint32_t(v) + (1u << 28);
    return int32_t((u >> 1) + (u >> 4) + (u >> 5) + (u >> 7) - 0x09a00000u);
}
inline int32_t part(int32_t v) {                         // 0.6211 v
    const uint32_t u = uint32_t(v) + (1u << 28);
    return int32_t((u >> 1) + (u >> 3) - (u >> 8) - 0x09f00000u);
}

constexpr uint16_t kLength[kReverbLines] = {433, 487, 563, 619, 691, 757, 823, 887, 953, 1021, 1093, 1171, 1249, 1327, 1423, 1511};
constexpr uint16_t kDiffuse[2][4] = {{74, 105, 146, 198}, {67, 113, 137, 211}};
constexpr uint32_t kLines = 74 + 105 + 146 + 198 + 67 + 113 + 137 + 211 + 8;   // where the lines start in the ring
constexpr uint32_t kRing = 16384;
constexpr uint32_t kDubRing = 131072, kDubWords = 2 * (kDubRing + 1);   // frames: 5.4 s; its words, the first frame again at the end

inline uint32_t twelve(float x) {                        // 0 to 1 in 12 bits
    const int v = int(x * 4096.0f + 0.5f);
    return uint32_t(v > 4095 ? 4095 : v < 0 ? 0 : v);
}

#ifndef __TMS320C6X__
constexpr uint32_t kBlurRing = 16384;
struct BlurSums { int32_t low = 0; uint32_t head = 0; };
void blur_run(BlurSums &b, int32_t *ring, const int32_t *in, int32_t *out) {
    static constexpr uint32_t kSizes[4] = {563, 977, 1427, 2011};
    for (uint32_t i = 0; i < kSlot; i++) {
        const uint32_t h = b.head;
        uint32_t at = 0;
        b.low += times(ring[(h + 563 + 977 + 1427 + 2011 + 4 + 3001) % kBlurRing] - b.low, 901);
        int32_t v = in[i] + six(b.low);
        for (uint32_t size : kSizes) {
            const int32_t d = ring[(h + at + size) % kBlurRing], y = v + part(d);
            ring[(h + at) % kBlurRing] = y;
            v = d - part(y);
            at += size + 1;
        }
        ring[(h + at) % kBlurRing] = v;
        out[i] = v;
        b.head = (h - 1) % kBlurRing;
    }
}
struct DubSums { int32_t tape[2 * 513] = {}, y[4] = {}; uint32_t write = 0, params[kSlots][8] = {}; };
int32_t g_curve[257];
void dub_run(DubSums &s, int32_t *ring, const uint32_t *p, const int32_t *in, int32_t *out) {
    uint32_t delay = p[0], late = p[2];
    const uint32_t early = p[6] & 0xffff, turn = (p[6] >> 16) << 15;   // (65536 less the delay's base)
    const uint32_t feedback = p[4] & 0xffff, tone = p[4] >> 16, wet = p[5] & 0xffff, cut = p[5] >> 16;
    for (uint32_t i = 0; i < kSlot; i++) {
        const uint32_t back = 0u - delay, f = back >> 4 & 4095, at = (s.write + turn + (back >> 16)) % kDubRing, near = (at + early) % kDubRing;
        int32_t w[2];
        for (int c = 0; c < 2; c++) {
            const int32_t *const r = ring + c;
            const int32_t x = r[2 * at] + times(r[2 * at + 2] - r[2 * at], f);
            w[c] = r[2 * near] + times(r[2 * near + 2] - r[2 * near], f);
            s.y[c] += times(x - s.y[c], tone);
        }
        for (int c = 0; c < 2; c++) {
            const int32_t v = times(s.y[c], feedback) + in[2 * i + uint32_t(c)];
            ring[2 * s.write + uint32_t(c)] = v;
            if (s.write == 0) ring[2 * kDubRing + uint32_t(c)] = v;
            int64_t u = int64_t(times(w[c], wet)) + (1 << 23);
            u = u < 0 ? 0 : u > 0xffffff ? 0xffffff : u;
            const int32_t *const k = g_curve + (u >> 16);
            w[c] = k[0] + times(k[1] - k[0], uint32_t(u >> 4) & 4095);
            const uint32_t t = s.write & 511;
            s.tape[2 * t + uint32_t(c)] = w[c];
            if (t == 0) s.tape[2 * 512 + c] = w[c];
        }
        const uint32_t tape = 0u - late, tf = tape >> 4 & 4095, ta = (s.write + (tape >> 16)) & 511;
        for (int c = 0; c < 2; c++) {
            const int32_t *const r = s.tape + c, x = r[2 * ta] + times(r[2 * ta + 2] - r[2 * ta], tf);
            out[2 * i + uint32_t(c)] = s.y[2 + c] += times(x - s.y[2 + c], cut);
        }
        s.write = (s.write + 1) % kDubRing;
        delay += p[1], late += p[3];
    }
}
#endif

// ---- The queues. ----

ChipQueue *g_queue[chips::kSets][kClients] = {};         // (two songs in mode song, each its own: the one that left rings on)
chips::Report g_report = {false, false, 0, 0, 0, 0};
int32_t g_scratch[2 * 64];                              // (given up: written there, read from there)

constexpr uint32_t wide(int c) { return c < kBlur0 ? 2u : 1u; }
constexpr uint32_t late_slots(int c) { return (c < kBlur0 ? chips::kLate : chips::kBlurLate) / kSlot; }
inline bool alive(int c) { return c == kVerb ? g_report.reverb : g_report.second; }

// Memory on a cache line of its own (the chip writes it behind the cache's back), clear.
int32_t *room(uint32_t words) {
    int32_t *const raw = new int32_t[words + 64];
    if (!raw) return nullptr;
    int32_t *const at = reinterpret_cast<int32_t *>((reinterpret_cast<uintptr_t>(raw) + 127) & ~uintptr_t(127));
    for (uint32_t i = 0; i < words; i++) at[i] = 0;
    return at;
}

#ifdef __TMS320C6X__
struct Register {                                        // (its writes give no value back: chained by commas as the rest)
    volatile uint32_t &at;
    operator uint32_t() const { return at; }
    void operator=(uint32_t v) const { at = v; }
};
inline volatile uint16_t &half(uint32_t a) { return *reinterpret_cast<volatile uint16_t *>(a); }
inline Register reg(uint32_t a) { return {*reinterpret_cast<volatile uint32_t *>(a)}; }
constexpr uint32_t kPsc0 = 0x01C10000, kPsc1 = 0x01E27000, kData[2] = {0x01C30000, 0x01C32000}, kControl[2] = {0x01C37000, 0x01C37800}, kCode[2] = {0x01C38000, 0x01C3C000};
constexpr uint32_t kShared = 0x80000000, kVerbRing[2] = {kShared + 0x10000, kShared};   // (a reverb's ring each: all of it)
constexpr uint32_t kTapeWords = 2 * 513 + 126, kCurveWords = 288;   // (whole cache lines)
constexpr uint32_t kWriteBack = 0x01844010, kDrop = 0x01844018;
constexpr uint32_t kPatience = 3 * 372000;              // 3 ms (a slot of the reverb takes 1.1)

inline uint32_t clock_now() { uint32_t c; __asm__ __volatile__("mvc .s2 TSCL, %0" : "=b"(c)); return c; }
inline uint32_t box(int set, int c) {                    // (tools/pru: where each program keeps its own)
    const uint32_t s = uint32_t(set);
    return c == kVerb ? kData[0] + 0xC4 * s : c == kDub ? kData[1] + 0x30 * s : kData[1] + 0x60 + 28 * (3 * s + uint32_t(c - kBlur0));
}
inline uint32_t box(const ChipQueue &q) { return box(q.set, q.client); }
int32_t *g_tape = nullptr;                               // the curve's 257 words (a cache line of its own more), then each DUB's tape

// The L2 cache's lines of a block written back (and let go), or dropped: what the chip reads, what it wrote. (The registers
// are Enaga's too: an operation begun is waited for, and nothing comes between its two writes.)
void cache(uint32_t op, const void *p, uint32_t bytes) {
    __asm__ __volatile__("dint" ::: "memory");
    while (reg(op + 4)) {}
    reg(op) = uint32_t(p), reg(op + 4) = bytes / 4;
    while (reg(op + 4)) {}
    __asm__ __volatile__("rint" ::: "memory");
}
void write_back(const int32_t *p, uint32_t words) {      // (65535 words at most at a time)
    for (uint32_t at = 0; at < words; at += 16384) cache(kWriteBack, p + at, 4 * (words - at < 16384 ? words - at : 16384));
}
// Its place in the memory told to its chip.
void known(const ChipQueue &q) {
    const uint32_t words = kSlots * kSlot * wide(q.client), at = box(q);
    write_back(q.in, words), write_back(q.out, words);
    if (q.ring) write_back(q.ring, q.client == kDub ? kDubWords : 16384);
    reg(at + 4) = uint32_t(q.in), reg(at + 8) = uint32_t(q.out);
    reg(at + 12) = q.ring ? uint32_t(q.ring) : kVerbRing[q.set];
}
// Chip k stopped: told to go no further, waited for until its last access to the memory is over (RUNSTATE), and only then
// reset. Reset in the middle of one, it could leave the bus waiting for good. One that never stops isn't reset at all.
bool hold(int k) {
    reg(kControl[k]) = 1;                                // (bit 0: not in reset, bit 1 clear: no next instruction)
    for (uint32_t from = clock_now(); reg(kControl[k]) & 0x8000;) if (clock_now() - from > kPatience) return false;
    reg(kControl[k]) = 0;
    return true;
}
void submit(ChipQueue &q) {
    const int c = q.client;
    const uint32_t words = kSlot * wide(c);
    cache(kWriteBack, q.in + q.asked % kSlots * words, 4 * words);
    q.asked = q.asked + 1;
    if (alive(c)) reg(box(q)) = q.asked;
}
// Slot number `n` (since the start) done? Waited for 3 ms at most, then the chip is given up.
bool finished(const ChipQueue &q, uint32_t n) {
    const int c = q.client;
    if (!alive(c)) return false;
    const uint32_t done = box(q) + 16;
    if (int32_t(reg(done) - n) > 0) return true;
    const uint32_t from = clock_now();
    uint32_t waited = 0;
    while (int32_t(reg(done) - n) <= 0)
        if ((waited = clock_now() - from) > kPatience) {
            (c == kVerb ? g_report.reverb : g_report.second) = false, g_report.silent = c + 1;
            hold(c == kVerb ? 0 : 1);
            return false;
        }
    g_report.waits = g_report.waits + 1;
    if (waited > g_report.longest) g_report.longest = waited;
    return true;
}
#else
void submit(ChipQueue &q) {
    const int c = q.client;
    const uint32_t slot = q.asked++ % kSlots, words = kSlot * wide(c);
    const int32_t *const in = q.in + slot * words;
    int32_t *const out = q.out + slot * words;
    if (c == kVerb) static_cast<ReverbSums *>(q.sums)->run(in, out, kSlot);
    else if (c == kDub) dub_run(*static_cast<DubSums *>(q.sums), q.ring, static_cast<DubSums *>(q.sums)->params[slot], in, out);
    else blur_run(*static_cast<BlurSums *>(q.sums), q.ring, in, out);
}
bool finished(const ChipQueue &, uint32_t) { return true; }
#endif

// The samples at `at` in a queue: where to write them, and those that come out with them (late_slots before).
inline int32_t *going_in(ChipQueue &q, uint32_t at) { return q.in + (at / kSlot % kSlots * kSlot + at % kSlot) * wide(q.client); }
const int32_t *coming_out(const ChipQueue &q, uint32_t at) {
    const int c = q.client;
    const uint32_t slot = at / kSlot;
    if (slot < q.from + late_slots(c) || !finished(q, slot - late_slots(c))) {
        for (int32_t &x : g_scratch) x = 0;
        return g_scratch;
    }
    const uint32_t words = kSlot * wide(c);
    const int32_t *const out = q.out + (slot - late_slots(c)) % kSlots * words;
#ifdef __TMS320C6X__
    if (at % kSlot == 0) cache(kDrop, out, 4 * words);
#endif
    return out + at % kSlot * wide(c);
}
float curve(int i) {                                     // DUB's tape: 8 dB of drive, -2 to 2
    const float drive = enaga_db_to_gain(8.0f);
    float x = drive * float(i - 128) * (1.0f / 64.0f);
    x = x > 3.6f ? 3.6f : x < -3.6f ? -3.6f : x;
    return enaga_tanh(x) / enaga_tanh(drive);
}

}  // namespace

bool ChipQueue::init(int which) {
    client = which;
    set = g_queue[0][which] ? 1 : 0;                      // (the first song's, then the other's; a PC: as many as asked)
    const uint32_t words = kSlots * kSlot * wide(client);
    in = room(words), out = room(words), ring = client == kDub ? room(kDubWords) : client >= kBlur0 ? room(16384) : nullptr;
    g_queue[set][client] = this;
#ifdef __TMS320C6X__
    if (!g_tape) g_tape = room(kCurveWords + chips::kSets * kTapeWords);
    if (!g_tape) return false;
#endif
#ifndef __TMS320C6X__
    if (client == kVerb) {
        ReverbSums *const s = new ReverbSums;
        s->ring = room(kRing), sums = s;
    } else if (client == kDub) {
        sums = new DubSums;
    } else {
        sums = new BlurSums;
    }
    for (int i = 0; i <= 256; i++) g_curve[i] = int32_t(curve(i) * kOne);
#endif
    const bool ok = in && out && (ring || client == kVerb);
#ifdef __TMS320C6X__
    if (ok && chips::awake()) known(*this);
#endif
    return ok;
}

// The next slots asked for are the first: nothing of what came out before is heard, `at` the client's own place moved there.
// True: the chip has done all it was asked, its memory may be written.
bool ChipQueue::again(uint32_t *at) {
    const bool still = !chips::awake() || asked == 0 || finished(*this, asked - 1);
    from = asked, *at = asked * kSlot;
    return still;
}

// ---- The reverb. ----

void ReverbSums::set(float decay_s, float damping) {
    decay_s = enaga::dsp::clamp(decay_s, 0.2f, 30.0f);
    for (int j = 0; j < kReverbLines; j++) gain[j] = twelve(enaga::dsp::exp2(-9.96578428f * float(kLength[j]) / (decay_s * kRate)));
    damp = twelve(enaga_one_pole_coefficient(14000.0f - 12500.0f * enaga::dsp::clamp(damping, 0.0f, 1.0f), kRate));
}

void ReverbSums::run(const int32_t *in, int32_t *out, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t h = head;
        uint32_t at = 0, d[2];
        int32_t x[2], v[kReverbLines], o[2] = {0, 0};
        for (uint32_t k = 0; k < 2; k++) {
            x[k] = in[2 * i + k];
            for (uint32_t len : kDiffuse[k]) {
                const int32_t t = ring[(h + at + len) % kRing], u = x[k] + six(t);
                ring[(h + at) % kRing] = u;
                x[k] = t - six(u);
                at += len + 1;
            }
            lfo[k] += k ? 104000u : 129000u;             // 0.58 and 0.72 Hz, a triangle: 0 to 20 samples, in 4096ths
            d[k] = lfo[k] >> 16;
            if (d[k] & 0x8000u) d[k] ^= 0xffffu;
            d[k] = 2 * d[k] + (d[k] >> 1);
        }
        for (uint32_t j = 0; j < uint32_t(kReverbLines); j++) {
            uint32_t p = (h + at + kLength[j]) % kRing;
            int32_t s;
            if (j & 1) {
                uint32_t w = d[j >> 1 & 1];
                if (j & 4) w = 81920u - w;
                p = (p - (w >> 12)) % kRing;
                s = ring[p];
                s += times(ring[(p - 1) % kRing] - s, w & 4095);
            } else {
                s = ring[p];
            }
            y[j] += times(s - y[j], damp);
            v[j] = times_quarter(y[j], gain[j]);
            if (j & 2) o[j & 1] -= v[j];
            else o[j & 1] += v[j];
            at += kLength[j] + 1u;
        }
        for (uint32_t k = 1; k < uint32_t(kReverbLines); k *= 2)
            for (uint32_t j = 0; j < uint32_t(kReverbLines); j++)
                if (!(j & k)) {
                    const int32_t a = v[j], b = v[j + k];
                    v[j] = a + b, v[j + k] = a - b;
                }
        at = kLines;
        for (uint32_t j = 0; j < uint32_t(kReverbLines); j++) ring[(h + at) % kRing] = v[j] + x[j & 1], at += kLength[j] + 1u;
        head = (h - 1) % kRing;
        out[2 * i] = o[0], out[2 * i + 1] = o[1];
    }
}

// As loud as HalfReverb on the same sound (its 8 lines are heard two at a time a side, these 8).
constexpr float kReverbLevel = 3.1f;

bool ChipReverb::init() { return queue_.init(kVerb); }
#ifdef __TMS320C6X__
void set_reverb(const ChipQueue &queue_, float decay_s, float damping) {
    ReverbSums s;
    s.set(decay_s, damping);
    const uint32_t at_box = box(queue_);
    reg(at_box + 20) = s.damp;
    for (uint32_t j = 0, at = kLines; j < uint32_t(kReverbLines); j++) {
        half(at_box + 0x24 + 6 * j) = uint16_t(4 * (at + kLength[j]));
        half(at_box + 0x26 + 6 * j) = uint16_t(4 * at);
        half(at_box + 0x28 + 6 * j) = uint16_t(s.gain[j]);
        at += kLength[j] + 1u;
    }
}
void ChipReverb::set(float decay_s, float damping) { set_reverb(queue_, decay_s, damping); }
#else
void ChipReverb::set(float decay_s, float damping) { static_cast<ReverbSums *>(queue_.sums)->set(decay_s, damping); }
#endif
void ChipReverb::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet) {
    for (uint32_t h = frames / 2; h > 0;) {
        const uint32_t room = kSlot - at_ % kSlot, n = h < room ? h : room;
        easydaw_chip_give(going_in(queue_, at_), in_l, in_r, n, kOne * 0.25f, 0.0f);
        easydaw_chip_take(out_l, out_r, coming_out(queue_, at_), n, wet * kReverbLevel / kOne, was_);
        at_ += n;
        if (at_ % kSlot == 0) submit(queue_);
        in_l += 2 * n, in_r += 2 * n, out_l += 2 * n, out_r += 2 * n, h -= n;
    }
}

void ChipReverb::rinse() {
    if (!queue_.again(&at_)) return;
    was_[0] = was_[1] = 0.0f;
#ifdef __TMS320C6X__
    if (!chips::reverb_ok()) return;
    for (uint32_t i = 0; i < 65536; i += 4) reg(kVerbRing[queue_.set] + i) = 0;
    for (uint32_t j = 0; j < 4 * uint32_t(kReverbLines); j += 4) reg(box(queue_) + 0x84 + j) = 0;
#else
    ReverbSums &s = *static_cast<ReverbSums *>(queue_.sums);
    __builtin_memset(s.ring, 0, 4 * kRing), __builtin_memset(s.y, 0, sizeof s.y);
#endif
}

bool SlowReverb::init() {
    sums_.ring = new int32_t[kRing];
    if (!sums_.ring) return false;
    for (uint32_t i = 0; i < kRing; i++) sums_.ring[i] = 0;
    return true;
}
SlowReverb::~SlowReverb() { delete[] sums_.ring; }
void SlowReverb::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet) {
    for (uint32_t h = frames / 2; h > 0;) {
        const uint32_t n = h < kSlot ? h : kSlot;
        int32_t in[2 * kSlot], out[2 * kSlot];
        easydaw_chip_give(in, in_l, in_r, n, kOne * 0.25f, 0.0f);
        sums_.run(in, out, n);
        int32_t heard[2 * kSlot];
        for (uint32_t i = 0; i < 2 * n; i++) heard[i] = late_[i];
        for (uint32_t i = 0; i + 2 * n < 2 * kLate; i++) late_[i] = late_[i + 2 * n];
        for (uint32_t i = 0; i < 2 * n; i++) late_[2 * (kLate - n) + i] = out[i];
        easydaw_chip_take(out_l, out_r, heard, n, wet * kReverbLevel / kOne, was_);
        in_l += 2 * n, in_r += 2 * n, out_l += 2 * n, out_r += 2 * n, h -= n;
    }
}

// ---- DUB. ----

bool ChipDub::init() { return queue_.init(kDub); }

void ChipDub::process(float *left, float *right, uint32_t frames, int choice, float beat) {
    choice = choice < 0 ? 0 : choice > Dub::kMost ? Dub::kMost : choice;
    if (choice != choice_) {                             // (as Dub::process, master.cpp: when it wakes, what goes in, how long it rings)
        if (choice_ >= 0 && choice > 0) up_ = asleep() ? 0 : up_, since_ = 0, awake_ = true;
        if (choice > 0) steps_ = Dub::steps_of(choice);
        choice_ = choice;
    }
    const float t = float(since_) * (1.0f / float(ENAGA_SAMPLE_RATE)), b = beat > 0.05f ? beat : 0.05f;
    const Dub::Course now = Dub::course(steps_, t, b);
    const float send_to = choice_ == 0 ? 0.0f : now.send, feedback = now.feedback;
    if (awake_) {
        tail_ = Dub::tail_of(steps_, beat);
        since_ = since_ < 0x40000000u ? since_ + frames : since_;
        up_ = up_ < 0x40000000u ? up_ + frames : up_;
        awake_ = now.rings;
    } else if (tail_ == 0) {
        dub_ = 0.0f;
        return;
    } else {
        tail_ = tail_ > frames ? tail_ - frames : 0;
    }
    wet_ = true;
    beat_ = beat, feedback_ = awake_ ? feedback : 0.0f;
    float g = dub_;
    dub_ += (send_to - dub_) * eased(0.2f, frames);
    if (send_to == 0.0f && dub_ < 0.002f) dub_ = 0.0f;
    const float step = (dub_ - g) / float(frames ? frames : 1);
    float send_l[kRenderFrames], send_r[kRenderFrames];
    easydaw_low_cut(send_l, left, frames, low_[0], 0.0233f);
    easydaw_low_cut(send_r, right, frames, low_[1], 0.0233f);
    const float *in_l = send_l, *in_r = send_r;
    const float pole = enaga_one_pole_coefficient(Dub::kSparkle, kRate);
    for (uint32_t h = frames / 2; h > 0;) {
        const uint32_t room = kSlot - at_ % kSlot, n = h < room ? h : room;
        easydaw_chip_give(going_in(queue_, at_), in_l, in_r, n, g * kOne * 0.5f, step * kOne * 0.5f);
        float wet_l[kSlot], wet_r[kSlot];
        easydaw_chip_floats(wet_l, wet_r, coming_out(queue_, at_), n, 1.0f / kOne);
        easydaw_dub_colour(wet_l, wet_r, n, pole, Dub::kLevel, held_);
        easydaw_up2_add(left, right, wet_l, wet_r, n, was_);
        at_ += n, g += step * float(2 * n);
        if (at_ % kSlot == 0) ask();
        in_l += 2 * n, in_r += 2 * n, left += 2 * n, right += 2 * n, h -= n;
    }
}

// What the chip needs for a slot: its delay's time and its tape's, each a straight line across it (the time glides to a new
// one by 0.0005 a frame, as Enaga's delay; the tape wanders by a 0.6 Hz and a 6.3 Hz sine, as Enaga's), and four amounts.
void ChipDub::ask() {
    using namespace enaga::dsp;
    constexpr float kFlat = 6.2831853f, kTurn = 1.0f / 4294967296.0f;
    const float want = Dub::reach_of(steps_, beat_, up_) * kRate, from = time_ < 0.0f ? want : time_;
    time_ = from + (want - from) * 0.0620178f;
    wow_ += 53687u * 128u, flutter_ += 563714u * 128u;
    const float now = 120.0f + 0.7f * 0.0116f * kRate / (kFlat * 0.6f) * sin_turns(float(wow_) * kTurn)
                      + 0.35f * 0.0087f * kRate / (kFlat * 6.3f) * sin_turns(float(flutter_) * kTurn);
    const float before = lateness_ > 0.0f ? lateness_ : now;
    lateness_ = now;
    // (the chip counts it on 16 bits: from a base under both ends of the line, 0 as long as it fits)
    const float far = from > time_ ? from : time_;
    const uint32_t base = far < 65500.0f ? 0u : far < 98000.0f ? 1u : 2u;
    const uint32_t p[7] = {uint32_t((from - 32768.0f * float(base) + 0.5f) * 65536.0f), uint32_t(int32_t((time_ - from) * 1024.0f)),
                           uint32_t((before + 0.5f) * 65536.0f), uint32_t(int32_t((now - before) * 1024.0f)),
                           twelve(feedback_) | twelve(0.72f) << 16, twelve(0.9f) | twelve(0.92f) << 16, kLate | (2u - base) << 16};
    const uint32_t slot = queue_.asked % kSlots;
    for (uint32_t i = 0; i < 7; i++)
#ifdef __TMS320C6X__
        reg(kData[1] + 0x108 + 112 * uint32_t(queue_.set) + 28 * (slot & 3) + 4 * i) = p[i];   // (never more than two waiting)
#else
        static_cast<DubSums *>(queue_.sums)->params[slot][i] = p[i];
#endif
    submit(queue_);
}

void ChipDub::rinse(int part) {
    // (its ring, a megabyte: a piece at a time, and only if something went in since the last one)
    if (part > 0) {
        if (!rinsing_) return;
        constexpr uint32_t kPiece = kDubWords / uint32_t(kRinses - 1) + 1;
        const uint32_t at = uint32_t(part - 1) * kPiece, n = at + kPiece < kDubWords ? kPiece : kDubWords - at;
        __builtin_memset(queue_.ring + at, 0, 4 * n);
#ifdef __TMS320C6X__
        if (chips::second_ok()) write_back(queue_.ring + at, n);
#endif
        if (part == kRinses - 1) rinsing_ = wet_ = false;
        return;
    }
    rinsing_ = false;
    if (!queue_.again(&at_)) return;
    rinsing_ = wet_;
    tail_ = since_ = 0, choice_ = -1, awake_ = false, dub_ = 0.0f, time_ = -1.0f, lateness_ = 0.0f;
    for (int k = 0; k < 2; k++) low_[0][k] = low_[1][k] = was_[k] = held_[k] = 0.0f;
#ifdef __TMS320C6X__
    if (!chips::second_ok()) return;
    int32_t *const tape = g_tape + kCurveWords + uint32_t(queue_.set) * kTapeWords;
    __builtin_memset(tape, 0, 4 * kTapeWords), write_back(tape, kTapeWords);
    for (uint32_t i = 0; i < 16; i += 4) reg(box(queue_) + 0x20 + i) = 0;
#else
    DubSums &s = *static_cast<DubSums *>(queue_.sums);
    __builtin_memset(s.tape, 0, sizeof s.tape), __builtin_memset(s.y, 0, sizeof s.y);
#endif
}

// ---- FLOU. ----

bool ChipBlur::init(int slot) { return queue_.init(kBlur0 + slot); }
void ChipBlur::process(const float *in, float *out, uint32_t n) {
    while (n > 0) {
        const uint32_t room = kSlot - at_ % kSlot, m = n < room ? n : room;
        easydaw_chip_give_mono(going_in(queue_, at_), in, m, kOne);
        easydaw_chip_take_mono(out, coming_out(queue_, at_), m, 0.7f / kOne);
        at_ += m;
        if (at_ % kSlot == 0) submit(queue_);
        in += m, out += m, n -= m;
    }
}

bool ChipBlur::ready(uint32_t n) const {
#ifdef __TMS320C6X__
    if (!alive(queue_.client)) return true;
    const uint32_t last = (at_ + n - 1) / kSlot, late = late_slots(queue_.client);
    return last < queue_.from + late || int32_t(reg(box(queue_) + 16) - (last - late)) > 0;
#else
    (void)n;
    return true;
#endif
}

void ChipBlur::rinse() {
    if (!queue_.again(&at_)) return;
    __builtin_memset(queue_.ring, 0, 65536);
#ifdef __TMS320C6X__
    if (!chips::second_ok()) return;
    write_back(queue_.ring, 16384);
    reg(box(queue_) + 24) = 0;
#else
    static_cast<BlurSums *>(queue_.sums)->low = 0;
#endif
}

// ---- The chips. ----

namespace chips {

volatile bool g_awake = false;                           // (start() over: audio() may interrupt it, and must not use them before)
bool awake() { return g_awake; }
bool reverb_ok() { return g_awake && g_report.reverb; }
bool second_ok() { return g_awake && g_report.second; }
Report report() { return g_report; }
void give_up() { g_report.reverb = g_report.second = false; }

#ifdef __TMS320C6X__
void stop() {
    g_awake = false;                                     // (the groove's own effects from here)
    if ((reg(kPsc0 + 0x800 + 4 * 13) & 0x1F) != 3) return;
    hold(0), hold(1);
}
// Not usable, for a reason (Report::failed): both held, the groove keeps its own effects.
bool no(int why) {
    hold(0), hold(1);
    g_report.reverb = g_report.second = false, g_report.failed = why;
    return false;
}
// Nothing is taken for granted from before: another app, or this one, may have left the chips on, running, their memories full.
bool start() {
    g_awake = false;
    g_report = {false, false, 0, 0, 0, 0};
    // The chips' clock.
    reg(kPsc0 + 0xA00 + 4 * 13) = (reg(kPsc0 + 0xA00 + 4 * 13) & ~0x1Fu) | 3;
    reg(kPsc0 + 0x120) = 1;
    for (uint32_t from = clock_now(); reg(kPsc0 + 0x128) & 1;) if (clock_now() - from > 100 * kPatience) return g_report.failed = 1, false;   // (PTSTAT, as Enaga)
    for (uint32_t from = clock_now(); (reg(kPsc0 + 0x800 + 4 * 13) & 0x1F) != 3;) if (clock_now() - from > kPatience) return g_report.failed = 2, false;
    for (uint32_t from = clock_now(); clock_now() - from < 10 * 372000;) {}   // (10 ms before the first access)
    if (!hold(0) || !hold(1)) return no(3);               // (before the shared RAM is tried: one left running may write there)
    // The shared RAM: on since the reset (PSC1 31) and answering, or neither chip is used.
    if ((reg(kPsc1 + 0x800 + 4 * 31) & 0x3F) != 3) return no(4);
    for (uint32_t i = 0; i < 0x20000; i += 0x7FFC) reg(kShared + i) = ~i;
    for (uint32_t i = 0; i < 0x20000; i += 0x7FFC) if (reg(kShared + i) != ~i) return no(5);
    // Their programs, their own memory clear, the rings.
    for (uint32_t i = 0; i < sizeof chip_reverb_code / 4; i++) reg(kCode[0] + 4 * i) = chip_reverb_code[i];
    for (uint32_t i = 0; i < sizeof chip_dub_flou_code / 4; i++) reg(kCode[1] + 4 * i) = chip_dub_flou_code[i];
    for (uint32_t i = 0; i < 512; i += 4) reg(kData[0] + i) = 0, reg(kData[1] + i) = 0;
    for (uint32_t i = 0; i < 0x20000; i += 4) reg(kShared + i) = 0;
    __builtin_memset(g_tape, 0, 4 * (kCurveWords + kSets * kTapeWords));
    for (int i = 0; i <= 256; i++) g_tape[i] = int32_t(curve(i) * kOne);
    write_back(g_tape, kCurveWords + kSets * kTapeWords);
    for (uint32_t d = 0; d < kSets; d++) {
        for (ChipQueue *q : g_queue[d]) if (q) known(*q);    // (the second song's groove comes later: ChipQueue::init)
        reg(box(int(d), kDub) + 20) = uint32_t(g_tape), reg(box(int(d), kDub) + 24) = uint32_t(g_tape + kCurveWords + d * kTapeWords);
        if (g_queue[d][kVerb]) set_reverb(*g_queue[d][kVerb], 2.2f, 0.45f);
    }
    reg(kControl[0]) = 3, reg(kControl[1]) = 3;
    // Tried: a click through the reverb and the first FLOU, their answers against the sums done here.
    g_report.reverb = g_report.second = true;
    ReverbSums sums;
    sums.ring = new int32_t[kRing];
    if (!sums.ring) return no(6);
    for (uint32_t i = 0; i < kRing; i++) sums.ring[i] = 0;
    sums.set(2.2f, 0.45f);
    for (uint32_t k = 0; k < kSlots + 4 && g_report.reverb; k++) {
        int32_t in[2 * kSlot] = {}, heard[2 * kSlot] = {};
        if (k == 0) in[0] = in[1] = 1 << 21;
        sums.run(in, heard, kSlot);
        for (auto &set : g_queue) if (ChipQueue *const q = set[kVerb]) {
            __builtin_memcpy(q->in + k % kSlots * 2 * kSlot, in, sizeof in);
            submit(*q);
        }
        for (auto &set : g_queue) if (ChipQueue *const q = set[kVerb]) {
            const int32_t *const out = q->out + k % kSlots * 2 * kSlot;
            if (!finished(*q, k)) break;
            cache(kDrop, out, 8 * kSlot);
            for (uint32_t i = 0; i < 2 * kSlot; i++) if (out[i] != heard[i]) g_report.reverb = false;
        }
    }
    delete[] sums.ring;
    // (FLOU's first all-pass: a click comes straight through four of them, 0.62109375 to the 4th of it, and nothing after it yet)
    int32_t through = 1 << 21;
    for (int i = 0; i < 4; i++) through = 0 - part(through);
    for (auto &set : g_queue) if (ChipQueue *const q = set[kBlur0]) {
        q->in[0] = 1 << 21;
        submit(*q);
        if (!finished(*q, 0)) break;
        cache(kDrop, q->out, 4 * kSlot);
        if (q->out[0] != through) g_report.second = false;
        for (uint32_t i = 1; i < kSlot; i++) if (q->out[i] > 16 || q->out[i] < -16) g_report.second = false;
    }
    // The click taken out again: as if nothing had been played.
    if (!hold(0) || !hold(1)) return no(7);
    if (!g_report.reverb || !g_report.second) g_report.failed = 8 + (g_report.reverb ? 0 : 1) + (g_report.second ? 0 : 2);   // 9 the reverb's answer, 10 FLOU's, 11 both
    g_report.silent = 0;
    if (g_report.reverb) for (uint32_t i = 0; i < 0x20000; i += 4) reg(kShared + i) = 0;
    for (uint32_t d = 0; d < kSets; d++) {
        const uint32_t verb = box(int(d), kVerb);
        for (uint32_t j = 0; j < 4 * uint32_t(kReverbLines); j += 4) reg(verb + 0x84 + j) = 0;
        for (uint32_t i = 24; i < 36; i += 4) reg(verb + i) = 0;      // (its place in the ring, its slow movement)
        for (int c = 0; c < kClients; c++) {
            if (!g_queue[d][c]) continue;
            ChipQueue &q = *g_queue[d][c];
            q.asked = q.from = 0, reg(box(q)) = 0, reg(box(q) + 16) = 0;
            __builtin_memset(q.in, 0, 4 * kSlots * kSlot * wide(c));
            if (c != kBlur0) continue;
            cache(kDrop, q.ring, 65536);
            __builtin_memset(q.ring, 0, 65536);
            write_back(q.ring, 16384);
            reg(box(q) + 24) = 0;
        }
    }
    g_report.waits = g_report.longest = 0;
    if (g_report.reverb) reg(kControl[0]) = 3;
    if (g_report.second) reg(kControl[1]) = 3;
    g_awake = true;
    return g_report.reverb && g_report.second;
}
#else
void stop() { g_awake = false; }
bool start() { g_report = {true, true, 0, 0, 0, 0}; g_awake = true; return true; }
#endif

}  // namespace chips
}  // namespace easydaw
