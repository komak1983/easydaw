#include "master.hpp"
#include "block.hpp"
#include "loops.h"
#include "temp.hpp"
#include "lift.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
constexpr float kRate = float(ENAGA_SAMPLE_RATE);
}

// The last stage: never above kCeiling. A loud peak turns the sound down at once, which comes back up over about a
// quarter of a second. Below the ceiling, the sound is untouched.
void Limiter::process(float *left, float *right, uint32_t frames) {
    constexpr uint32_t mask = kLook - 1;
    static_assert((kLook & mask) == 0, "kLook: a power of two");
    const uint32_t at = at_;
    const float block_peak = easydaw_peak2(left, right, frames);   // the loudest of the block (loops.ti.c, as below)
    if (block_peak > 1.0f) overs_ = overs_ + 1;     // (over 0 dB: it would have clipped)
    if (watch_) {                                   // (GLOBAL's bar, left and right)
        const float l = easydaw_peak2(left, left, frames), r = easydaw_peak2(right, right, frames);
        if (l > peak_l_) peak_l_ = l;
        if (r > peak_r_) peak_r_ = r;
    }
    if (gain_ >= 1.0f && hold_ <= kCeiling && block_peak <= kCeiling) {   // nothing to do: only late
        easydaw_late2(left, right, frames, delay_l_, delay_r_, at, mask);
        at_ = (at + frames) & mask;
        hold_ = 0.0f, hold_left_ = 0;
        return;
    }
    float state[2] = {hold_, gain_};
    easydaw_limit(left, right, frames, delay_l_, delay_r_, at, mask, state, &hold_left_, kCeiling, kAttack, kRelease);
    hold_ = state[0], gain_ = state[1], at_ = (at + frames) & mask;
    if (hold_ <= kCeiling && gain_ > 0.9999f) gain_ = 1.0f;   // back up: the quick way again
}

void Color::process(float *left, float *right, uint32_t frames, int vowel, int radio, int vinyl, int ring, int ring_tone) {
    using namespace enaga::dsp;
    float *side[2] = {left, right};
    const float inv = 1.0f / float(frames ? frames : 1);
    // (Every amount glides from the last block's to this one's, sample by sample: an automation's or a knob's step
    // clicked; turned on or off, it fades in or out over a few blocks.)
    const float mix_was = vowel_mix_;
    vowel_mix_ += ((vowel > 0 ? 1.0f : 0.0f) - vowel_mix_) * eased(0.3f, frames);
    if (vowel == 0 && vowel_mix_ < 0.002f) vowel_mix_ = 0.0f;
    if (vowel_mix_ > 0.0f || mix_was > 0.0f) {
        // A E I O U (and back to A), their first two formants; between two, both glide.
        static const float kF1[6] = {730, 530, 270, 570, 300, 730}, kF2[6] = {1090, 1840, 2290, 840, 870, 1090};
        const float at = float((vowel > 0 ? vowel : 1) - 1) * (5.0f / 126.0f);
        int i = int(at);
        i = i > 4 ? 4 : i;
        const float t = at - float(i);
        float g1 = 6.2831853f * (kF1[i] + t * (kF1[i + 1] - kF1[i])) / kRate;
        float g2 = 6.2831853f * (kF2[i] + t * (kF2[i + 1] - kF2[i])) / kRate;
        if (vowel == 0) g1 = g1_, g2 = g2_;             // (fading out: where it was)
        const float g1_from = mix_was > 0.0f ? g1_ : g1, g2_from = mix_was > 0.0f ? g2_ : g2;
        g1_ = g1, g2_ = g2;
        // Resonant (damping 0.18): it talks (loops.ti.c).
        const float glide[6] = {g1_from, g2_from, 0.85f * mix_was, (g1 - g1_from) * inv, (g2 - g2_from) * inv,
                                (0.85f * vowel_mix_ - 0.85f * mix_was) * inv};
        for (int s = 0; s < 2; s++) {
            float st[4] = {f1_[s][0], f1_[s][1], f2_[s][0], f2_[s][1]};
            easydaw_talk(side[s], frames, st, glide);
            f1_[s][0] = st[0], f1_[s][1] = st[1], f2_[s][0] = st[2], f2_[s][1] = st[3];
        }
    } else {
        f1_[0][0] = f1_[0][1] = f1_[1][0] = f1_[1][1] = f2_[0][0] = f2_[0][1] = f2_[1][0] = f2_[1][1] = 0.0f;
    }
    const float radio_was = radio_;
    radio_ = float(radio) * (1.0f / 127.0f);
    if (radio_ > 0.0f || radio_was > 0.0f) {            // 400 Hz to 2.5 kHz, a little more pinched as it turns
        for (int s = 0; s < 2; s++) {                   // the highs gone, then the lows (loops.ti.c)
            float st[2] = {rlow_[s], rhigh_[s]};
            easydaw_radio(side[s], frames, st, radio_was, (radio_ - radio_was) * inv);
            rlow_[s] = st[0], rhigh_[s] = st[1];
        }
    }
    const float vinyl_was = vinyl_;
    vinyl_ = float(vinyl) * (1.0f / 127.0f);
    if (vinyl_ > 0.0f || vinyl_was > 0.0f) {            // a quiet hiss and rare crackles, the same on both sides
        float st[2] = {vlow_[0], crackle_};             // crackles: about 6 a second at full (loops.ti.c)
        easydaw_vinyl(left, right, frames, st, &seed_, vinyl_was, (vinyl_ - vinyl_was) * inv, 0.00012f * vinyl_);
        vlow_[0] = st[0], crackle_ = st[1];
    }
    if (ring > 0) {                                     // ROBOT: the mix times a sine, 30 to 600 Hz
        const float a = float(ring) * (1.0f / 127.0f);
        const float w = 6.2831853f * 30.0f * exp2(4.3f * a + float(ring_tone) * (1.5f / 64.0f)) / kRate, c = 1.0f - 0.5f * w * w, sn = w;
        const float wet = 0.4f + 0.6f * a, dry = 1.0f - wet;
        float st[2] = {re_, im_};
        easydaw_ring(left, right, frames, st, c, sn, dry, wet);   // (loops.ti.c)
        const float re = st[0], im = st[1];
        const float m = re * re + im * im;              // kept on the circle
        const float k = 1.5f - 0.5f * m;
        re_ = re * k, im_ = im * k;
    }
}

constexpr float kSatLowG = 0.0321f;                    // 1 - e^(-2 pi 250 / 48000): under 250 Hz, SATURATION's clean lows

// SATURATION's knob turned: the block through the last one's curve, at its gain, fading out (this block's fades in: a throw
// clicked). Out of process(), which stays small in the cache: only while the knob moves. lows: room for the loop's.
__attribute__((noinline)) void Mastering::sat_before(const float *left, const float *right, float *lows, uint32_t m) {
    float unused[2] = {0.0f, 0.0f};
    for (int s = 0; s < 2; s++) {
        float st[2] = {sat_state_[s][0], sat_state_[s][1]};
        copy_sound(sat_old_[s], s ? right : left, m);
        easydaw_saturate_tube(sat_old_[s], lows, m, st, sat_set_, unused);
    }
    easydaw_ramp2(sat_old_[0], sat_old_[1], m, sat_gain_, -sat_gain_ / float(m));
}

void Mastering::process(float *left, float *right, uint32_t frames, int low, int high, int comp, int limit) {
    using namespace enaga::dsp;
    // SATURATION (the old LIMITEUR), first (simon: the compressor last, just before the limiter): a tube stage. The lows pass
    // clean, at their own level (simon: a distortion is for the highs, the basses less, and some of the clean sound through);
    // the rest is driven, then brought back to the level it came in at (the average heard, measured on both sides), never
    // above it: never louder (a child, with headphones). At 0, nothing.
    limit_now_ += (float(limit) - limit_now_) * eased(0.2f, frames);   // (glided over a few blocks: a recorded step never jumps)
    if (limit == 0 && limit_now_ < 0.05f) limit_now_ = 0.0f;
    if (limit_now_ > 0.0f && frames <= kRenderFrames) {
        // Heard from the first notches, evenly to the top (simon: nothing until half way, then it crushed): x3.5 at a
        // quarter, x7 half way, x32 at the top, of a sound without its lows.
        const float x = limit_now_ * (1.0f / 127.0f), first = x < 0.15f ? x * 6.667f : 1.0f, knee = 0.8f * first * (0.3f + 0.7f * x);
        const float set[6] = {exp2(0.7f * first + 4.3f * x), 0.2f * knee, knee, 0.25f * x, 1.0f - 0.45f * x, kSatLowG};
        if (sat_gain_ < 0.0f) {                        // (coming in: from the sound as it was)
            sat_gain_ = 1.0f, sat_set_[0] = 1.0f, sat_set_[1] = sat_set_[2] = sat_set_[3] = 0.0f, sat_set_[4] = 1.0f, sat_set_[5] = kSatLowG;
            sat_state_[0][0] = sat_state_[0][1] = sat_state_[1][0] = sat_state_[1][1] = 0.0f;
        }
        const bool moving = enaga_abs(set[0] - sat_set_[0]) > 0.001f * set[0];   // (the knob turned, or its step recorded)
        float lows[2][kRenderFrames];
        if (moving) sat_before(left, right, lows[0], frames);
        float sums[2] = {0.0f, 0.0f};
        for (int s = 0; s < 2; s++) {
            float *const st = sat_state_[s];
            easydaw_saturate_tube(s ? right : left, lows[s], frames, st, set, sums);   // (loops.ti.c)
            if (!(st[0] - st[0] == 0.0f) || !(st[1] - st[1] == 0.0f)) st[0] = st[1] = 0.0f;
        }
        const float in = sums[0], out = sums[1];
        const float off = limit_now_ - float(limit), quick = off > 2.0f || off < -2.0f ? 1.0f : eased(0.15f, frames);   // (still gliding: its level follows at once)
        sat_in_ += quick * (in - sat_in_);                    // about 20 ms, block by block
        sat_out_ += quick * (out - sat_out_);
        float want = sat_out_ > 1e-6f ? sat_in_ / sat_out_ : 1.0f / set[0];
        want = want > 1.0f ? 1.0f : want;
        // The same average, denser, sounds louder (simon: it boosted): a little under it at the top (-1 dB).
        want *= 1.0f / (1.0f + 0.12f * x * x);
        const float from = moving ? 0.0f : sat_gain_;
        easydaw_ramp2(left, right, frames, from, (want - from) / float(frames ? frames : 1));
        enaga_mix(left, lows[0], int(frames), 1.0f), enaga_mix(right, lows[1], int(frames), 1.0f);
        if (moving) enaga_mix(left, sat_old_[0], int(frames), 1.0f), enaga_mix(right, sat_old_[1], int(frames), 1.0f);
        sat_gain_ = want;
        for (int k = 0; k < 6; k++) sat_set_[k] = set[k];
    } else {
        sat_in_ = sat_out_ = 0.0f;
        sat_gain_ = -1.0f;
    }
    // Always: a gentle low cut (6 dB an octave, about 60 Hz), so the deepest lows don't swell the mix.
    for (int s = 0; s < 2; s++) {                      // (Enaga's one-pole, block by block, taken off the sound)
        float *x = s ? right : left;
        enaga_one_pole p = {cut_[s]};
        float lows[kRenderFrames];
        for (uint32_t done = 0; done < frames; done += kRenderFrames) {
            const int n = int(frames - done < kRenderFrames ? frames - done : kRenderFrames);
            easydaw_one_pole_to(x + done, lows, uint32_t(n), &p.y, kCutG);
            enaga_mix(x + done, lows, n, -1.0f);
        }
        cut_[s] = p.y;
    }
    const float gl = exp2(float(low) * (1.0f / 6.02f)) - 1.0f, gh = exp2(float(high) * (1.0f / 6.02f)) - 1.0f;
    if (low != 0 || high != 0 || gl_ != 0.0f || gh_ != 0.0f) {   // (GRAVE and AIGU glide across the block: a dB step clicked)
        constexpr float kLowG = 0.0322f, kHighG = 0.279f;   // 250 Hz and 2.5 kHz, as the tracks'
        float *side[2] = {left, right};
        const float inv = 1.0f / float(frames ? frames : 1), dl = (gl - gl_) * inv, dh = (gh - gh_) * inv;
        for (int s = 0; s < 2; s++) {
            float st[4] = {gl_, gh_, low_[s], high_[s]};
            easydaw_eq(side[s], frames, st, dl, dh, kLowG, kHighG);   // (loops.ti.c, as the tracks')
            low_[s] = st[2], high_[s] = st[3];
        }
        gl_ = gl, gh_ = gh;
    } else {
        low_[0] = low_[1] = high_[0] = high_[1] = 0.0f;
    }
    // COMPRESSEUR, last before the limiter (simon), after GRAVE and AIGU (they make room for it): Enaga's compressor
    // (feed-forward, soft knee, in dB). The amount glides to the knob (a block at a time), so the threshold and makeup
    // never step. Past half way it lets go faster (150 ms to 20 ms): it pumps.
    if (comp > 0 || comp_now_ > 0.0f) {
        const float want = float(comp);
        const float step = frames > kHalfFrames ? 2.0f : 1.0f;   // (a notch every 64 frames: the threshold and makeup in steps too small to hear)
        comp_now_ += want > comp_now_ ? (want - comp_now_ < step ? want - comp_now_ : step)
                                      : (comp_now_ - want < step ? want - comp_now_ : -step);
        const float a = comp_now_ * (1.0f / 127.0f);
        const float ratio = 1.0f + 5.0f * a, slope = 1.0f - 1.0f / ratio;
        const float rel = comp_now_ > 64.0f ? 0.00014f + (comp_now_ - 64.0f) * (0.00086f / 63.0f) : 0.00014f;
        comp_.set(-30.0f * a, ratio, 0.005f, 1.0f / (rel * 48000.0f), 6.0f, 0.0f);
        comp_.process(left, right, int(frames));
        {   // its makeup ramped across the block (set in the compressor, it stepped each block)
            const float makeup = exp2(8.0f * a * slope * (1.0f / 6.02f)),   // (+6.7 dB at most; was +15: simon, it boosted too much)
                         inv = 1.0f / float(frames ? frames : 1), dm = (makeup - makeup_) * inv;
            easydaw_ramp2(left, right, frames, makeup_, dm);
            makeup_ = makeup;
        }
        const float g = comp_now_ > 64.0f ? (comp_now_ - 64.0f) * (1.0f / 63.0f) : 0.0f;   // past half way, grain too: a tube's warm drive, up to x3.5
        const float drive = 1.0f + 2.5f * g, back = 1.0f / (1.0f + 1.2f * g);
        if (g > 0.0f || drive_ > 1.0f) {
            const float inv = 1.0f / float(frames ? frames : 1), dd = (drive - drive_) * inv, db = (back - back_) * inv;
            easydaw_drive(left, frames, drive_, dd, back_, db);
            easydaw_drive(right, frames, drive_, dd, back_, db);
        }
        drive_ = drive, back_ = back;
        if (comp == 0 && comp_now_ <= 0.0f) comp_.reset();
    }
}

// TRITURE. At each sixteenth, perhaps, an event: a bit of what was just heard comes back in the mix's place, again and again,
// backwards, slowing down or an octave down, for one sixteenth or up to a beat; the song goes on under it, so it is always in
// time and picks up where it is. Low on the knob a hiccup now and then (the beats mostly kept: the groove holds), at the top
// all of it. Drawn at random: never twice the same (simon).
EASYDAW_STEP_CODE void Grinder::choose(int step, float c, float sixteenth) {
    const auto chance = [this]() { seed_ = seed_ * 1664525u + 1013904223u; return float(seed_ >> 8) * (1.0f / 16777216.0f); };
    float p = 0.1f + 0.85f * c;
    if ((step & 3) == 0 && c < 0.8f) p *= 0.35f;
    if (chance() >= p) return;
    const float how = chance(), many = chance(), cut = chance(), far = chance();
    const int kind = how < 0.25f * c ? kBack : how < 0.4f * c ? kSlow : how < 0.55f * c ? kHalf : kAgain;
    int steps = many < 0.6f - 0.2f * c ? 1 : many < 0.9f - 0.2f * c ? 2 : 4;
    if (kind == kSlow && steps < 2) steps = 2;
    const int room = 16 - (step & 15);                 // (never over the bar's first beat)
    steps = steps < room ? steps : room;
    while (steps > 1 && float(steps + 2) * sixteenth > float(kRing - 1024)) steps >>= 1;   // (a slow song: what the ring holds)
    if (float(steps + 2) * sixteenth > float(kRing - 1024)) return;   // (under 34 to the minute: never)
    const float odds[5] = {0.5f - 0.4f * c, 0.3f - 0.05f * c, 0.1f, 0.1f + 0.2f * c, 0.25f * c};   // a sixteenth, its half, third, quarter, eighth
    static const uint8_t kCut[5] = {1, 2, 3, 4, 8};
    int d = 0;
    for (float left = cut - odds[0]; left >= 0.0f && d < 4; left -= odds[d]) d++;
    const uint32_t len = uint32_t(sixteenth) / kCut[d], back = kind == kSlow ? 0u : uint32_t(sixteenth) * (far < 0.7f ? 1u : 2u);
    if (back + 256 > filled_) return;                  // (just turned up: nothing heard yet)
    way_ = kind == kBack ? -1 : 1, from_ = at_ - back + (kind == kBack ? len - 1 : 0u);
    total_ = float(steps) * sixteenth - 48.0f;         // (over just before the step that ends it)
    len_ = kind == kSlow ? 1e6f : float(len);
    io_[0] = io_[3] = io_[4] = io_[5] = 0.0f, io_[1] = kind == kHalf ? 0.5f : 1.0f, io_[2] = kind == kSlow ? -0.8f / total_ : 0.0f;
}

void Grinder::process(float *left, float *right, uint32_t frames, int amount, float beat, float beat_step, int16_t *ring) {
    if (amount == 0 && wet_ == 0.0f) { filled_ = 0, total_ = 0.0f, last_ = -1; return; }   // (off: costs nothing)
    easydaw_ring_put(left, right, frames, ring, at_, kRing - 1);   // (loops.ti.c)
    if (total_ <= 0.0f) wet_ = amount ? 1.0f : 0.0f;   // (nothing in the mix's place: no glide needed)
    // Added (the knob to the left), it plays in the gaps (simon): it steps aside at once at the song's attacks, comes back in a
    // twentieth of a second or so; what is an attack goes by the song's own usual (about a second).
    float room_was = 1.0f, droom = 0.0f;
    if (amount < 0 || (added_ && total_ > 0.0f)) {
        const float now = easydaw_edges(left, right, frames) / float(frames ? frames : 1);
        edge_ = now > edge_ ? now : edge_ + (now - edge_) * eased(0.04f, frames);
        usual_ += (now - usual_) * eased(0.0015f, frames);
        const float room = usual_ / (usual_ + 1.5f * edge_ + 1e-12f), full = room * 1.4f < 1.0f ? room * 1.4f : 1.0f;
        room_was = room_, room_ = full * full, droom = (room_ - room_was) / float(frames ? frames : 1);
    }
    const float to = amount ? 1.0f : 0.0f, one = 1.0f / float(frames ? frames : 1), dwet = (to - wet_) * one;
    const float four = beat_step * 4.0f, place = beat * 4.0f + 0.002f;
    int step = int(place) & 255;
    const float in = place - float(int(place));
    if (last_ < 0) last_ = step;                       // (just turned up: from the next sixteenth)
    uint32_t done = 0;
    for (int go = 0; go < 2; go++) {                   // up to the sixteenth that starts in this block, if one does, then after it
        uint32_t end = frames;
        if (go == 0) {
            const float to_next = (1.0f - in) / four;
            if (step != last_ && !(in > 0.5f && ((step + 1) & 255) == last_)) end = 0;   // (starts right here; rounded just under it: seen)
            else if (to_next < float(frames)) end = uint32_t(to_next), step++;
        }
        if (total_ > 0.0f && end > done) {
            easydaw_ring_bit(left + done, right + done, end - done, ring, kRing - 1, from_, way_, io_, len_, total_, 1.0f / 120.0f,
                             wet_ + dwet * float(done), dwet, added_ ? 0.0f : 1.0f, loud_ * (room_was + droom * float(done)), loud_ * droom);
            if (io_[3] >= total_) total_ = 0.0f;
        }
        at_ += end - done, filled_ += end - done, done = end;
        if (end == frames && go == 0) break;
        if (go == 0) {
            last_ = step & 255;
            if (total_ <= 0.0f && amount) {
                const float c = float(amount < 0 ? -amount : amount) * (1.0f / 127.0f);
                added_ = amount < 0, loud_ = added_ ? 0.4f + 0.65f * c : 1.0f;
                choose(last_, c, 1.0f / four);
            }
        }
    }
    if (filled_ > kRing) filled_ = kRing;
    wet_ = to;
}

void MasterFx::process(float *left, float *right, uint32_t frames, float filter) {
    using namespace enaga::dsp;
    // FILTRE: below 0 a low-pass coming down to about 100 Hz, above 0 a high-pass going up to about 7 kHz.
    // Its coefficients glide from the last block's across this one (an automation's step in the cutoff clicked).
    filter_ += (filter - filter_) * eased(0.25f, frames);        // (a jump across the knob, low-pass to high-pass, glided over a few blocks)
    if (filter == 0.0f && filter_ < 0.05f && filter_ > -0.05f) filter_ = 0.0f;
    const bool fresh = a_[0] < 0.0f, leaving = filter_ == 0.0f && !fresh;   // (its first block and one after its last: faded from and to the mix)
    if (filter_ != 0.0f || leaving) {
        const bool low = leaving ? lp_ > 0.5f : filter_ < 0.0f;
        float dry[2][kRenderFrames];
        const bool fade = (fresh || leaving) && frames <= kRenderFrames;
        if (fade) copy_sound(dry[0], left, frames), copy_sound(dry[1], right, frames);
        const float amount = (low ? -filter_ : filter_) * (1.0f / 64.0f);
        const float hz = low ? 18000.0f * exp2(-7.5f * amount) : 30.0f * exp2(7.8f * amount);
        const float g = tan_pi(clamp(hz, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.35f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float *side[2] = {left, right};
        const float lp = low ? 1.0f : 0.0f;
        const float f1 = fresh ? a1 : a_[0], f2 = fresh ? a2 : a_[1], f3 = fresh ? a3 : a_[2], fl = fresh ? lp : lp_;
        const float inv = 1.0f / float(frames ? frames : 1), d1 = (a1 - f1) * inv, d2 = (a2 - f2) * inv, d3 = (a3 - f3) * inv, dl = (lp - fl) * inv;
        a_[0] = a1, a_[1] = a2, a_[2] = a3, lp_ = lp;
        const float glide[8] = {f1, f2, f3, fl, d1, d2, d3, dl};
        for (int s = 0; s < 2; s++) {
            float st[2] = {ic1_[s], ic2_[s]};
            easydaw_svf(side[s], frames, st, glide, k);   // (loops.ti.c)
            ic1_[s] = st[0], ic2_[s] = st[1];
            if (fade) cross_in(side[s], dry[s], frames, fresh);
        }
    }
    if (filter_ == 0.0f) {
        ic1_[0] = ic1_[1] = ic2_[0] = ic2_[1] = 0.0f;
        a_[0] = -1.0f;
    }
}

bool WideEcho::init() {
    for (int l = 0; l < kLines; l++) {
        line_[l] = new float[size(l)];
        if (!line_[l]) return false;
    }
    rinse();
    return true;
}

void WideEcho::rinse() {
    for (int l = 0; l < kLines; l++) __builtin_memset(line_[l], 0, size(l) * sizeof(float));
    __builtin_memset(tone_, 0, sizeof tone_);
    now_ = -1.0f, low_[0] = low_[1] = was_l_ = was_r_ = 0.0f;
}

void WideEcho::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames) {
    constexpr uint32_t kMost = 128;
    for (; frames > kMost; frames -= kMost, in_l += kMost, in_r += kMost, out_l += kMost, out_r += kMost) process(in_l, in_r, out_l, out_r, kMost);
    constexpr uint32_t kHalf = kMost / 2, kMask = kLine - 1;
    static_assert(kHalf < 113);                          // (the shortest diffuser, read before it is written)
    const uint32_t h = frames / 2;
    if (h == 0) return;
    if (now_ < 0.0f) now_ = want_;
    // A new time glides there over about a quarter second (a tape's pitch bend, no click).
    float to = now_ + (want_ - now_) * (float(h) * (1.0f / 6000.0f) < 1.0f ? float(h) * (1.0f / 6000.0f) : 1.0f);
    to = to < float(kHalf + 4) ? float(kHalf + 4) : to > float(kLine - 4) ? float(kLine - 4) : to;
    float dl[kHalf], dr[kHalf], in[kHalf], x[kLines][kHalf], melt[2][kHalf], wl[kHalf] = {}, wr[kHalf] = {};
    easydaw_halve(dl, in_l, h);
    easydaw_halve(dr, in_r, h);
    easydaw_echo_in(in, dl, dr, h, low_);
    for (int l = 0; l < kLines; l++) easydaw_echo_read(x[l], line_[l], kMask, at_, now_, (to - now_) / float(h), h);
    now_ = to;
    easydaw_echo_tone(x[0], x[1], wl, wr, h, tone_);
    easydaw_echo_tone(x[2], x[3], wl, wr, h, tone_ + 2);
    static constexpr uint32_t kLength[2][3] = {{113, 199, 337}, {131, 223, 307}};
    for (int c = 0; c < 2; c++) {
        __builtin_memcpy(melt[c], x[c], h * sizeof(float));
        for (int p = 0; p < 3; p++) easydaw_echo_diffuse(melt[c], ring(c, p), ring(c, p), kRing - 1, at_, kLength[c][p], h);
    }
    // 0.47 of a repeat comes back, the side x -1.75 (ping-pong, wider), seeded by 0.25 of the mid; at each one 0.96 stays clean, 0.28 melts (0.96^2 + 0.28^2: 1)
    static const float kClean[4] = {0.47f * 0.96f, 0.25f, -1.75f, 0.0f}, kMelted[4] = {0.47f, 0.25f, -1.75f, 0.47f * 0.28f};
    easydaw_echo_write(line_[0], line_[1], kMask, at_, in, x[0], x[1], melt[0], melt[1], h, kClean);
    enaga_clear(in, int(h));
    easydaw_echo_write(line_[2], line_[3], kMask, at_, in, x[2], x[3], melt[0], melt[1], h, kMelted);
    at_ = (at_ + h) & kMask;
    const float sum = tone_[0] + tone_[1] + tone_[2] + tone_[3];
    if (!(sum - sum == 0.0f)) {                          // (the safety: never stuck)
        rinse();
        return;
    }
    float was[2] = {was_l_, was_r_};                  // each new sample, and halfway from the one before
    easydaw_up2_add(out_l, out_r, wl, wr, h, was);
    was_l_ = was[0], was_r_ = was[1];
}

void SafetyCut::process(float *left, float *right, uint32_t frames) {
    if (!set_) {
        enaga_biquad_design(&c1_, ENAGA_BIQUAD_HIGH_PASS, 20.0f, 0.5412f, 0.0f, float(ENAGA_SAMPLE_RATE));
        enaga_biquad_design(&c2_, ENAGA_BIQUAD_HIGH_PASS, 20.0f, 1.3066f, 0.0f, float(ENAGA_SAMPLE_RATE));
        set_ = true;
    }
    enaga_biquad_cascade(&l1_, &c1_, &l2_, &c2_, left, left, int(frames));
    enaga_biquad_cascade(&r1_, &c1_, &r2_, &c2_, right, right, int(frames));
}

void Blur::rinse() {
    Side &s = side_;
    for (int k = 0; k < kStages; k++) __builtin_memset(s.line[k], 0, s.size[k] * sizeof(float));
    __builtin_memset(s.tail, 0, s.tail_size * sizeof(float));
    s.low = 0.0f;
}

bool Blur::init() {
    // (the lines as long in time as at 48 kHz: half as many samples)
    static constexpr uint32_t kSizes[kStages] = {563, 977, 1427, 2011};
    Side &s = side_;
    for (int k = 0; k < kStages; k++) {
        s.size[k] = kSizes[k];
        s.line[k] = new float[s.size[k]];
        if (!s.line[k]) return false;
        for (uint32_t i = 0; i < s.size[k]; i++) s.line[k][i] = 0.0f;
    }
    s.tail_size = 3001;
    s.tail = new float[s.tail_size];
    if (!s.tail) return false;
    for (uint32_t i = 0; i < s.tail_size; i++) s.tail[i] = 0.0f;
    return true;
}

// A block at a time: the tail read ahead (it is longer than a block, so nothing read is written before), the
// darkening in a first loop (its recurrence), then each all-pass over the block (a line is longer than a block, so the
// samples of one pass never meet), split only where the line wraps (loops.ti.c).

void Blur::process(Side &s, const float *in, float *out, uint32_t frames) {
    float v[kRenderFrames];
    const uint32_t ta = s.tail_at, first = s.tail_size - ta < frames ? s.tail_size - ta : frames;
    for (uint32_t i = 0; i < first; i++) v[i] = s.tail[ta + i];
    for (uint32_t i = first; i < frames; i++) v[i] = s.tail[i - first];
    s.low = easydaw_blur_dark(v, in, frames, s.low);
    for (int k = 0; k < kStages; k++) {
        const uint32_t at = s.at[k], size = s.size[k], part = size - at < frames ? size - at : frames;
        easydaw_blur_pass(s.line[k] + at, v, part);
        if (part < frames) easydaw_blur_pass(s.line[k], v + part, frames - part);
        s.at[k] = at + frames >= size ? at + frames - size : at + frames;
    }
    for (uint32_t i = 0; i < first; i++) s.tail[ta + i] = v[i];
    for (uint32_t i = first; i < frames; i++) s.tail[i - first] = v[i];
    s.tail_at = ta + frames >= s.tail_size ? ta + frames - s.tail_size : ta + frames;
    enaga_mix(out, v, int(frames), 0.7f);
}

void HalfReverb::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet) {
    for (; frames > kRenderFrames; frames -= kRenderFrames, in_l += kRenderFrames, in_r += kRenderFrames,
         out_l += kRenderFrames, out_r += kRenderFrames)
        process(in_l, in_r, out_l, out_r, kRenderFrames, wet);
    const uint32_t half = frames / 2;
    if (half == 0) return;
    float dl[kRenderFrames / 2], dr[kRenderFrames / 2], wl[kRenderFrames / 2] = {}, wr[kRenderFrames / 2] = {};
    easydaw_halve(dl, in_l, half);
    easydaw_halve(dr, in_r, half);
    reverb_.process(dl, dr, wl, wr, int(half), wet);
    float was[2] = {was_l_, was_r_};                  // each new sample, and halfway from the one before
    easydaw_up2_add(out_l, out_r, wl, wr, half, was);
    was_l_ = was[0], was_r_ = was[1];
}

void Dub::rinse() {
    delay_.init(2.1f, kRate);                           // (as long as before: its memory again)
    tail_ = since_ = 0, choice_ = -1, awake_ = false, dub_ = 0.0f, held_[0] = held_[1] = 0.0f;
    for (auto &side : low_) side[0] = side[1] = 0.0f;
}

bool Dub::init() {
    delay_.init(2.1f, kRate);
    tape_.init(kRate);
    tape_.set(8.0f, 0.7f, 0.35f, 6000.0f);
    return true;
}

// Enaga's tape (enaga_tape_process, the same line, curve, high cut and hiss; its fields as Enaga 1.0.0 has them) for less:
// one side only on a mono track (Enaga's always does two: half its work, seven times a block), and the wander, a 0.6 Hz
// and a 6.3 Hz sine, worked out every 32 frames and straight in between (within a thousandth of a frame).
void play_tape(enaga_tape &t, const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n) {
    while (n > 64 && t.centre - t.wow - t.flutter < float(n) + 1.0f) {   // (it reads all, then writes: never past what is written)
        play_tape(t, in_l, in_r, out_l, out_r, 64);
        in_l += 64, out_l += 64, n -= 64;
        if (in_r) in_r += 64, out_r += 64;
    }
    const auto wander = [&t](uint32_t i) {
        return t.centre + t.wow * enaga::dsp::sin_turns(float(t.wow_phase + i * t.wow_step) * (1.0f / 4294967296.0f))
               + t.flutter * enaga::dsp::sin_turns(float(t.flutter_phase + i * t.flutter_step) * (1.0f / 4294967296.0f));
    };
    for (int side = 0; side < (in_r ? 2 : 1); side++) {
        enaga_delay_line &line = side ? t.right : t.left;
        float *const out = side ? out_r : out_l;
        float from = wander(0);
        for (uint32_t at = 0; at < n; at += 32) {
            const uint32_t m = n - at < 32 ? n - at : 32;
            const float to = wander(at + m);
            easydaw_tape_read(line.buffer, line.mask, line.write + at, out + at, m, from, (to - from) / float(m));
            from = to;
        }
        easydaw_tape_write(line.buffer, line.mask, line.write, side ? in_r : in_l, n, t.drive, t.makeup);
        line.write = (line.write + n) & line.mask;
        easydaw_one_pole(out, n, side ? &t.cut_r.y : &t.cut_l.y, t.tone);
    }
    if (t.hiss > 0.0f) t.noise = easydaw_tape_hiss(out_l, in_r ? out_r : nullptr, n, t.noise, t.hiss);
    t.wow_phase += n * t.wow_step, t.flutter_phase += n * t.flutter_step;
}

void Dub::process(float *left, float *right, uint32_t frames, int choice, float beat) {
    choice = choice < 0 ? 0 : choice > 127 ? 127 : choice;
    if (choice != choice_) {                             // turned (or a recorded turn): awake, from now
        if (choice_ >= 0 && choice > 0) since_ = 0, awake_ = true;
        if (choice > 0) steps_ = steps_of(choice);
        choice_ = choice;
    }
    using namespace enaga::dsp;
    // Played: sent at half for a beat after the last turn, then less over a beat; the repeats nearly endless for that
    // beat, then shorter and shorter over a bar and a half until none (simon). Turned to 0: nothing more goes in.
    const float t = float(since_) * (1.0f / kRate), b = beat > 0.05f ? beat : 0.05f;
    const float send_to = choice_ == 0 ? 0.0f : t < b ? 0.5f : t < 2.0f * b ? 0.5f * (2.0f - t / b) : 0.0f;
    const float feedback = t < b ? 0.95f : t < 7.0f * b ? 0.95f * (1.0f - (t - b) / (6.0f * b)) : 0.0f;   // (a bar and a half: simon)
    if (awake_) {
        tail_ = 3u * uint32_t(kRate);                    // (after: the last repeats, through the tape)
        since_ = since_ < 0x40000000u ? since_ + frames : since_;
        awake_ = t < 7.0f * b;
    } else if (tail_ == 0) {
        dub_ = 0.0f;
        return;
    } else {
        tail_ = tail_ > frames ? tail_ - frames : 0;
    }
    const float from = dub_;
    dub_ += (send_to - dub_) * eased(0.2f, frames);                     // (the send glided: no step)
    if (send_to == 0.0f && dub_ < 0.002f) dub_ = 0.0f;
    // The time in steps at the tempo; the delay glides there by itself: that is the cassette.
    delay_.set(clamp(0.25f * steps_ * beat, 0.02f, 2.05f), awake_ ? feedback : 0.0f, 0.45f, false);
    // What goes into the echo without its lows (12 dB an octave under about 180 Hz, simon: a big echo on the bass is
    // only mud); every repeat comes from it, so none brings them back.
    float send_l[kRenderFrames], send_r[kRenderFrames];
    constexpr float kCut = 0.0233f;                      // (1 - e^(-2 pi 180 / 48000))
    const float *const in[2] = {left, right};
    float *const send[2] = {send_l, send_r};
    for (int c = 0; c < 2; c++) {
        const float *const x = in[c];
        float *const y = send[c];
        easydaw_low_cut(y, x, frames, low_[c], kCut);   // (loops.ti.c)
    }
    float wet_l[kRenderFrames] = {}, wet_r[kRenderFrames] = {};
    const float step = (dub_ - from) / float(frames ? frames : 1);
    for (int c = 0; c < 2; c++) {                        // (the send's amount, gliding across the block)
        float g = from, *const y = send[c];
        for (uint32_t i = 0; i < frames; i++) g += step, y[i] *= g;
    }
    delay_.process(send_l, send_r, wet_l, wet_r, int(frames), 0.9f);
    play_tape(*tape_.state(), wet_l, wet_r, send_l, send_r, frames);
    easydaw_dub_colour(send_l, send_r, frames, enaga_one_pole_coefficient(kSparkle, kRate), kLevel, held_);
    enaga_add(left, send_l, int(frames));
    enaga_add(right, send_r, int(frames));
}

// PEIGNE (simon): full at 80 of 127 (it took the whole knob); past it, the lows (under about 250 Hz) of the mix
// as it was come back in, all of them at 127, so the comb rings over a bass that stays.
void Comb::process(float *left, float *right, uint32_t frames, int amount, float hz) {
    using namespace enaga::dsp;
    // The whole course for the comb (simon: it is far better from 300-400 Hz up): the lows under about 350 Hz (12 dB an
    // octave) always the mix's own, given back clean, so it can be turned up hard with the bass and drums still there.
    // The knob glided over ~15 ms (simon: it jumped from one value to the next, a small click each).
    const float knob = clamp(float(amount) * (1.0f / 127.0f), 0.0f, 1.0f);
    float target = wet_ + (knob - wet_) * eased(0.1f, frames);
    if (knob <= 0.0f && target < 0.002f) target = 0.0f;
    const float bass_target = 1.0f;
    if (target <= 0.0f && wet_ <= 0.0f) { bass_ = 0.0f, period_ = 0.0f; return; }
    const float aim = clamp(float(ENAGA_SAMPLE_RATE) / (hz > 1.0f ? hz : 130.8f), 16.0f, float(kLine - 4));
    const float period = period_ <= 0.0f ? aim : period_;
    period_ = aim;                                       // (another note: crossfaded across this block)
    const int whole = int(period), whole2 = int(aim);
    const float frac = period - float(whole), from = wet_, step = (target - from) / float(frames);
    const float bass_from = bass_, bass_step = (bass_target - bass_from) / float(frames);
    float *const side[2] = {left, right};
    constexpr int mask = kLine - 1;
    // The ring longer as it turns up, kept from running away (soft clip), the level about the same, the comb's lows
    // swapped for the mix's (loops.ti.c).
    for (int c = 0; c < 2; c++) {
        float st[7] = {from, bass_from, low_dry_[c][0], low_wet_[c][0], low_dry_[c][1], low_wet_[c][1], high_[c]};
        const uint32_t at = period == aim
            ? easydaw_comb(side[c], frames, line_[c], uint32_t(mask), uint32_t(at_), uint32_t(whole), frac, st, step, bass_step)
            : easydaw_comb_move(side[c], frames, line_[c], uint32_t(mask), uint32_t(at_), uint32_t(whole), frac, st, step,
                                bass_step, uint32_t(whole2), aim - float(whole2));
        low_dry_[c][0] = st[2], low_wet_[c][0] = st[3], low_dry_[c][1] = st[4], low_wet_[c][1] = st[5], high_[c] = st[6];
        if (c == 1) at_ = int(at), wet_ = st[0], bass_ = st[1];
    }
}

}  // namespace easydaw

