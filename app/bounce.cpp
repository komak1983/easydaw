#include "bounce.hpp"

#include <new>

#include <enaga/wav.hpp>

#include "loops.h"

namespace easydaw {

// ---- the engine's side ----

bool Stems::init(uint32_t tracks) {
    for (int t = 0; t < kTrackCount; t++) {
        if ((tracks >> t & 1u) && !echo[t].init()) return false;
        verb[t].init();
        if (chips::reverb_ok() && (tracks >> t & 1u)) rich[t].init();    // (no memory for it: the plain one, verb)
    }
    return true;
}

bool Groove::has_notes(int track, int block) const {
    const Pattern *const p = pattern_of(block);
    for (int r = 0; r < kRows; r++) {
        for (int b = 0; b < kBars; b++) if (p->rows_[track][r][b]) return true;
        if (track == kDrums) for (int k = 0; k < kExtPages; k++) if (p->ext_rows_[r][k]) return true;
    }
    return false;
}

int Groove::bars_of(int block) const {
    const Pattern *const p = pattern_of(block);
    int bars = 1;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            if (r != settings_row(t, r)) continue;
            const int per = p->per_bar_[t][r] ? p->per_bar_[t][r] : 1, b = (p->length_[t][r] + per - 1) / per;
            if (b > bars) bars = b;
        }
    return bars > kBars ? kBars : bars;
}

int Groove::Bars::bars() const {                       // (as bars_of)
    static_assert(__builtin_offsetof(Pattern, length_) == kAt && __builtin_offsetof(Pattern, per_bar_) == kAt + sizeof length);
    int all = 1;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            if (r != settings_row(t, r)) continue;
            const int per = per_bar[t][r] ? per_bar[t][r] : 1, b = (length[t][r] + per - 1) / per;
            all = b > all ? b : all;
        }
    return all > kBars ? kBars : all;
}

// A job as render() makes it, but that each track's place in the ring is taken after it, given its own delay and reverb
// (the settings of render_sends), and put back with the others for the mix.
void Groove::render_stems(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right, Stems &s) {
    constexpr uint32_t n = kJobFrames;
    brief_ = false;
    render_part(0, ticks, tick_count, left, right, n);
    const uint32_t at = ring(playing_);
    float *const bus[6] = {bus_l_ + at, bus_r_ + at, send_l_ + at, send_r_ + at, verb_l_ + at, verb_r_ + at};
    float sum[6][kJobFrames] = {};
    const float beat = 60.0f / enaga::dsp::clamp(enaga::clock::tempo(), 40.0f, 300.0f);
    const float echo_s = enaga::dsp::clamp(0.25f * echo_steps(echo_time_) * beat, 0.03f, 2.7f);
    const int vs = master_value(kMasterVerbSize), vt = master_value(kMasterVerbTone);
    const float decay = 2.2f * enaga::dsp::exp2(float(vs - 64) * 0.025f);
    if (s.verb_set != vs * 256 + vt) {
        s.verb_set = vs * 256 + vt;
        const float damping = 0.9f - 0.85f * float(vt) / 127.0f;
        for (HalfReverb &v : s.verb) v.set(decay, damping);
        for (SlowReverb &v : s.rich) v.set(decay, damping);
    }
    for (int k = 0; k < kTrackCount; k++) {
        const int t = mix_order_[k], part = k == 0 ? kDrumPart : k + 2;
        for (float *b : bus) enaga_clear(b, int(n));
        render_part(part, ticks, tick_count, left, right, n);
        float *const l = s.left[t], *const r = s.right[t];
        __builtin_memcpy(l, bus[0], sizeof(float) * n);
        __builtin_memcpy(r, bus[1], sizeof(float) * n);
        if (s.echo[t].ready() && easydaw_energy2(bus[2], bus[3], n) > 0.0f)
            s.echo_tail[t] = uint32_t((1.0f + echo_s * (-9.2f / enaga::dsp::log(WideEcho::kLasts))) * float(ENAGA_SAMPLE_RATE));
        if (s.echo_tail[t] > 0) {
            s.echo[t].set(echo_s);
            s.echo[t].process(bus[2], bus[3], l, r, n);
            s.echo_tail[t] -= s.echo_tail[t] > n ? n : s.echo_tail[t];
        }
        if (easydaw_energy2(bus[4], bus[5], n) > 0.0f) s.verb_tail[t] = uint32_t((1.5f + decay) * float(ENAGA_SAMPLE_RATE));
        if (s.verb_tail[t] > 0) {
            if (s.rich[t].ready()) s.rich[t].process(bus[4], bus[5], l, r, n, 0.6f);
            else s.verb[t].process(bus[4], bus[5], l, r, n, 0.6f);
            s.verb_tail[t] -= s.verb_tail[t] > n ? n : s.verb_tail[t];
        }
        for (int k = 0; k < 6; k++) enaga_add(sum[k], bus[k], int(n));
    }
    for (int k = 0; k < 6; k++) __builtin_memcpy(bus[k], sum[k], sizeof sum[k]);
    render_part(kSendsPart, ticks, tick_count, left, right, n);
    render_part(kMasterPart, ticks, tick_count, left, right, n);
}

// ---- the export ----

namespace {
constexpr uint32_t kBarTicks = uint32_t(enaga::clock::sixteenth_ticks) * kSteps;
constexpr float kSilence = 1e-3f;                      // -60 dB
uint32_t add_text(char *out, uint32_t n, uint32_t max, const char *text) {
    while (*text && n + 1 < max) out[n++] = *text++;
    out[n] = 0;
    return n;
}
}  // namespace

Bounce::Plan Bounce::plan(const Groove &g, float tempo) {
    Plan p;
    for (int b = 0; b < Groove::kBlocks; b++) {
        if (!g.block_enabled(b)) continue;
        p.bars += uint32_t(g.bars_of(b));
        for (int t = 0; t < kTrackCount; t++) if (!g.silent(t) && g.has_notes(t, b)) p.tracks |= 1u << t;
    }
    const float bpm = enaga::dsp::clamp(tempo, 20.0f, 300.0f);
    const auto frames = [&](uint32_t bars) { return uint32_t(double(bars) * 240.0 / double(bpm) * double(ENAGA_SAMPLE_RATE) + 0.5); };
    p.frames = frames(p.bars);
    // The automations on loops of their own, GLOBAL's and the tracks': round again until all end together, 16 bars at most (else:
    // until the longest's end).
    uint32_t loops[Groove::kAutoHalves], count = 0, longest = 0;
    for (uint32_t heard = g.loops_heard(p.tracks), n = 0; n < Groove::kAutoHalves; n++) if (heard >> n & 1u) loops[count++] = n + 1;
    for (uint32_t i = 0; i < count; i++) if (loops[i] > longest) longest = loops[i];
    if (const uint32_t once = p.bars; once && longest) {
        const auto together = [&](uint32_t bars) { for (uint32_t i = 0; i < count; i++) if (2u * bars % loops[i] != 0) return false; return true; };
        uint32_t both = once;
        while (both <= 16u && !together(both)) both += once;
        if (both > 16u) for (both = once; 2u * both < longest;) both += once;
        while (p.bars < both && frames(p.bars + once) <= kMostFrames) p.bars += once, p.frames = frames(p.bars);
    }
    // A long sound on the LOOPER (stems.hpp) goes on past the blocks: round again until its end.
    if (p.bars && (p.tracks >> kVoice3 & 1u)) {
        const uint32_t most = g.longest_stem(bpm), once = p.bars;
        while (p.frames + 4800u < most && frames(p.bars + once) <= kMostFrames) p.bars += once, p.frames = frames(p.bars);
    }
    return p;
}

void Bounce::path_of(int i, char *out, uint32_t max) const {
    uint32_t n = add_text(out, 0, max, folder_);
    n = add_text(out, n, max, "/");
    n = add_text(out, n, max, names_[i]);
    add_text(out, n, max, ".WAV");
}

bool Bounce::begin(Groove &g, float tempo, const Plan &plan, const char *folder, const char (*names)[16], const char *mix, Guest *guest) {
    if (working() || !plan.tracks || !plan.bars) return false;
    g_ = &g, guest_ = guest;
    tempo_ = enaga::dsp::clamp(tempo, 20.0f, 300.0f);
    per_tick_ = 60.0 * double(ENAGA_SAMPLE_RATE) / (double(tempo_) * double(ENAGA_CLOCK_PPQN));
    bars_ = plan.bars, tracks_ = plan.tracks;
    round_ticks_ = end_tick_ = plan.bars * kBarTicks;
    end_frame_ = plan.frames;
    next_tick_ = 0, seq_ = 0, made_ = 0, quiet_ = 0, guest_at_ = 0;
    in_hand_ = cancelled_ = false;
    busy_ = -1, files_ = 0;
    add_text(folder_, 0, sizeof folder_, folder);
    info_ = BounceInfo();
    for (int p = 0; p < kMasterAll; p++) info_.masters[p] = g.master_byte(p);
    info_.volume = uint8_t(g.volume()), info_.swing = uint8_t(g.swing());
    stems_ = new (std::nothrow) Stems;
    bool ok = stems_ && stems_->init(plan.tracks);
    // (1 MB a file, a quarter if there isn't that much left)
    uint8_t *const look = ok ? new (std::nothrow) uint8_t[uint32_t(plan.count() + 1) * (kRingMost + 64) + (1u << 20)] : nullptr;
    ring_ = look ? kRingMost : kRingLeast;
    delete[] look;
    for (int i = 0; i < kFiles; i++) {
        Out &o = outs_[i];
        o.in = o.out = 0, o.peak = 0.0f, o.headed = false;
        o.heard = 0, o.ll = o.rr = o.lr = 0.0;
        o.on = i == kMixFile || (plan.tracks >> i & 1u);
        if (!o.on) continue;
        add_text(names_[i], 0, sizeof names_[i], i == kMixFile ? mix : names[i]);
        o.ring = ok ? new (std::nothrow) uint8_t[ring_] : nullptr;
        char path[ENAGA_FILE_PATH_MAX + 1];
        path_of(i, path, sizeof path);
        ok = ok && o.ring && o.file.open(path, ENAGA_FILE_WRITE) >= 0;
        if (!ok) break;
        __builtin_memcpy(o.ring, head_, kHead);        // the header's place, written last
        o.in = kHead;
    }
    state_ = kQuiet;
    if (!ok) { fail(); return false; }
    g_->hold_midi(true);
    return true;
}

bool Bounce::room() const {
    for (const Out &o : outs_) if (o.on && ring_ - (o.in - o.out) < 8u * kJobFrames) return false;
    return true;
}

// n frames into a file's memory: the mix as 24-bit, a track as float.
void Bounce::put(int i, const float *left, const float *right, uint32_t n, float gain, float gain_step) {
    Out &o = outs_[i];
    if (!o.on) return;
    float both[2 * kJobFrames];
    uint8_t bytes[8 * kJobFrames];
    float peak = o.peak;
    for (uint32_t k = 0; k < n; k++, gain += gain_step) {
        const float l = left[k] * gain, r = right[k] * gain;
        both[2 * k] = l, both[2 * k + 1] = r;
        const float m = (l < 0.0f ? -l : l) > (r < 0.0f ? -r : r) ? (l < 0.0f ? -l : l) : (r < 0.0f ? -r : r);
        if (m > peak) peak = m;
    }
    o.peak = peak;
    if (i != kMixFile) {
        float ll = 0.0f, rr = 0.0f, lr = 0.0f, most = 0.0f;
        for (uint32_t k = 0; k < n; k++) {
            const float l = both[2 * k], r = both[2 * k + 1], a = l < 0.0f ? -l : l, b = r < 0.0f ? -r : r;
            ll += l * l, rr += r * r, lr += l * r;
            most = a > most ? a : most, most = b > most ? b : most;
        }
        o.ll += double(ll), o.rr += double(rr), o.lr += double(lr);
        if (most > 1e-4f) o.heard = made_ + n;
    }
    uint32_t size = 0;
    if (i == kMixFile) {
        for (uint32_t k = 0; k < 2 * n; k++) {
            const float x = enaga::dsp::clamp(both[k], -1.0f, 1.0f) * 8388607.0f;
            const int32_t v = int32_t(x);
            bytes[size++] = uint8_t(v), bytes[size++] = uint8_t(v >> 8), bytes[size++] = uint8_t(v >> 16);
        }
    } else {
        size = 8 * n;
        __builtin_memcpy(bytes, both, size);
    }
    const uint32_t at = o.in & (ring_ - 1), first = ring_ - at < size ? ring_ - at : size;
    __builtin_memcpy(o.ring + at, bytes, first);
    __builtin_memcpy(o.ring, bytes + first, size - first);
    o.in += size;
}

bool Bounce::render_job() {
    constexpr uint32_t n = kJobFrames;
    float *const l = mix_l_ + n, *const r = mix_r_ + n;
    if (!in_hand_) {
        enaga::clock::Tick ticks[16];
        uint32_t count = 0;
        const bool playing = state_ != kQuiet;
        while (playing && count < 16) {
            if (next_tick_ == end_tick_) {             // the song's end: again while CHANSON goes on
                if (!guest_ || !guest_->going() || frame_of(end_tick_ + round_ticks_) > kMostFrames) break;
                end_tick_ += round_ticks_;
                end_frame_ = uint32_t(double(end_tick_) * per_tick_ + 0.5);
            }
            const uint32_t at = frame_of(next_tick_);
            if (at >= seq_ + n) break;
            ticks[count].tick = next_tick_++;
            ticks[count++].frame = at > seq_ ? at - seq_ : 0;
        }
        enaga::clock::State clock = enaga::clock::state();
        // (STOP only once the last steps, sequenced ahead of what is heard, have started)
        clock.running = playing && seq_ < end_frame_ + Groove::kStepsLate;
        clock.tempo = tempo_;
        const double where = playing ? double(seq_) / per_tick_ : 0.0;
        clock.position = uint32_t(where);
        clock.fraction = float(where - double(clock.position));
        __builtin_memcpy(mix_l_, l, sizeof(float) * n);
        __builtin_memcpy(mix_r_, r, sizeof(float) * n);
        __builtin_memcpy(was_l_, stems_->left, sizeof was_l_);
        __builtin_memcpy(was_r_, stems_->right, sizeof was_r_);
        for (uint32_t i = 0; i < n; i++) l[i] = r[i] = 0.0f;
        g_->set_metronome(false);
        g_->set_lean(0);                               // (time doesn't count: nothing left out)
        g_->set_clock_view(&clock);
        g_->render_stems(ticks, count, l, r, *stems_);
        g_->set_clock_view(nullptr);
        if (guest_ && playing) guest_->job(end_tick_ == round_ticks_);
        guest_at_ = 0;
        in_hand_ = true;
    }
    if (guest_ && state_ != kQuiet && guest_->going()) {
        float gl[kJobFrames] = {}, gr[kJobFrames] = {};
        const uint32_t got = guest_->add(gl, gr, n - guest_at_);
        for (uint32_t i = 0; i < got && guest_at_ + i < n; i++) {
            const uint32_t k = guest_at_ + i;
            l[k] += gl[i], r[k] += gr[i];
            stems_->left[kVoice3][k] += gl[i], stems_->right[kVoice3][k] += gr[i];
        }
        guest_at_ += got;
        if (guest_at_ < n && guest_->going()) return false;
    }
    for (uint32_t i = 0; i < n; i++) l[i] = enaga::dsp::soft_clip(l[i]), r[i] = enaga::dsp::soft_clip(r[i]);
    in_hand_ = false;
    keep_job();
    return true;
}

// The job in hand: quiet before the song, or the one before it into the files (the mix is kLook late, from the two).
void Bounce::keep_job() {
    constexpr uint32_t n = kJobFrames;
    float peak = 0.0f;
    uint32_t ringing = 0;
    for (int t = 0; t < kTrackCount; t++) {
        const float *const l = stems_->left[t], *const r = stems_->right[t];
        for (uint32_t i = 0; i < n; i++) {
            const float a = l[i] < 0.0f ? -l[i] : l[i], b = r[i] < 0.0f ? -r[i] : r[i];
            peak = a > peak ? a : peak, peak = b > peak ? b : peak;
        }
        ringing |= stems_->echo_tail[t];
    }
    seq_ += n;
    if (state_ == kQuiet) {                            // what was still ringing when the export was asked for
        quiet_ = peak < 0.1f * kSilence ? quiet_ + n : 0;
        if (quiet_ < 3u * ENAGA_SAMPLE_RATE && seq_ < 12u * ENAGA_SAMPLE_RATE) return;
        g_->reset_playhead();
        seq_ = 0, quiet_ = 0;
        state_ = kSong;
        return;
    }
    if (seq_ < Groove::kStepsLate + 2 * n) return;     // (the steps are heard kStepsLate after they are sequenced; one job more in hand)
    float gain = 1.0f, step = 0.0f;
    if (made_ >= end_frame_) {
        const uint32_t tail = made_ - end_frame_, fade = ENAGA_SAMPLE_RATE;
        if (state_ == kSong) state_ = kTail, quiet_ = 0;
        if (tail + fade > kTailMost) step = -1.0f / float(fade), gain = tail < kTailMost ? float(kTailMost - tail) / float(fade) : 0.0f;
        if (gain + step * float(n) < 0.0f) step = -gain / float(n);
        quiet_ = peak < kSilence ? quiet_ + n : 0;
        // (a delay's next repeat may be 2.7 s away)
        if (quiet_ >= (ringing ? 3u * ENAGA_SAMPLE_RATE : ENAGA_SAMPLE_RATE / 2) || tail >= kTailMost) { state_ = kClosing; return; }
    }
    for (int t = 0; t < kTrackCount; t++) put(t, was_l_[t], was_r_[t], n, gain, step);
    put(kMixFile, mix_l_ + kLook, mix_r_ + kLook, n, gain, step);
    made_ += n;
}

// One write at a time, the file with the most waiting.
void Bounce::pump(bool all) {
    if (busy_ >= 0) return;
    int most = -1;
    for (int i = 0; i < kFiles; i++) {
        const uint32_t waiting = outs_[i].on ? outs_[i].in - outs_[i].out : 0;
        if (waiting >= (all ? 1u : kChunk) && (most < 0 || waiting > outs_[most].in - outs_[most].out)) most = i;
    }
    if (most < 0) return;
    Out &o = outs_[most];
    asked_ = o.in - o.out < kChunk ? o.in - o.out : kChunk;
    busy_ = most;
    if (o.file.write<&Bounce::written>(o.ring + (o.out & (ring_ - 1)), asked_, this) < 0) { busy_ = -1; fail(); }
}

void Bounce::written(int32_t result) {
    if (stale_ > 0 && result == ENAGA_FILE_CANCELLED) { stale_--; return; }   // (a file closed by fail)
    if (busy_ < 0) return;
    Out &o = outs_[busy_];
    busy_ = -1;
    if (result != int32_t(asked_)) { fail(); return; }
    if (state_ == kClosing && o.headed) return;
    o.out += asked_;
}

// All computed: what is left in memory written, each header over its place, the silent ones and the info file.
void Bounce::close_files() {
    if (busy_ >= 0) return;
    pump(true);
    if (busy_ >= 0 || state_ != kClosing) return;
    for (int i = 0; i < kFiles; i++) {
        Out &o = outs_[i];
        if (!o.on || !o.file.is_open()) continue;
        if (!o.headed && o.peak > 0.0f) {
            enaga::wav::Format format;
            format.encoding = i == kMixFile ? enaga::wav::pcm : enaga::wav::floating;
            format.bits = i == kMixFile ? 24 : 32;
            enaga::wav::header(head_, format, o.in - kHead);
            o.headed = true;
            asked_ = kHead, busy_ = i;
            if (o.file.seek(0) < 0 || o.file.write<&Bounce::written>(head_, kHead, this) < 0) { busy_ = -1; fail(); }
            return;
        }
        if (o.file.close() < 0) { fail(); return; }
        if (o.peak > 0.0f) { files_++; continue; }
        char path[ENAGA_FILE_PATH_MAX + 1];            // (its notes gave no sound: an empty pad, a volume at 0)
        path_of(i, path, sizeof path);
        enaga::files::remove(path);
        o.on = false;
        if (i < kTrackCount) tracks_ &= ~(1u << i);
    }
    BounceInfo &info = info_;
    info.magic = kBounceMagic, info.version = kBounceVersion, info.tempo = tempo_, info.frames = end_frame_, info.bars = bars_, info.length = made_, info.tracks = tracks_;
    for (int t = 0; t < kTrackCount; t++) if (tracks_ >> t & 1u) add_text(info.names[t], 0, sizeof info.names[t], names_[t]), keep_shape(t);
    char path[ENAGA_FILE_PATH_MAX + 1];
    add_text(path, add_text(path, 0, sizeof path, folder_), sizeof path, "/LOOPER.BIN");
    if (enaga::files::save(path, &info, sizeof info) < 0) { fail(); return; }
    release();
    state_ = kDone;
}

// What the LOOPER asks of a track's file: where it ends, whether it is one sound on both sides (then half the memory).
void Bounce::keep_shape(int t) {
    const Out &o = outs_[t];
    info_.peaks[t] = o.peak;
    info_.ends[t] = o.heard > end_frame_ ? o.heard : end_frame_;
    const double both = o.ll * o.rr, off = both - o.lr * o.lr;
    const bool same = (o.ll + o.rr > 0.0) && o.lr >= 0.0 && off <= 1e-7 * (o.ll + o.rr) * (o.ll + o.rr);   // (what differs 70 dB down)
    info_.sides[t][0] = info_.sides[t][1] = 0.0f;
    if (!same) return;
    const float k = enaga::dsp::sqrt(float(o.ll < o.rr ? o.ll / o.rr : o.rr / o.ll));
    info_.sides[t][0] = o.ll < o.rr ? k : 1.0f, info_.sides[t][1] = o.ll < o.rr ? 1.0f : k;
}

void Bounce::release() {
    for (Out &o : outs_) { delete[] o.ring; o.ring = nullptr; }
    delete stems_;
    stems_ = nullptr;
    if (g_) g_->hold_midi(false);
}

// The card refused, or it was cancelled: nothing half made is left behind.
void Bounce::fail() {
    const bool asked = cancelled_;
    state_ = kFailed;
    if (busy_ >= 0) stale_++;
    for (int i = 0; i < kFiles; i++) {
        if (!outs_[i].on) continue;
        outs_[i].file.close();
        char path[ENAGA_FILE_PATH_MAX + 1];
        path_of(i, path, sizeof path);
        enaga::files::remove(path);
        outs_[i].on = false;
    }
    busy_ = -1;
    enaga::files::remove(folder_);
    release();
    if (asked) state_ = kOff;
}

void Bounce::cancel() {
    if (!working()) return;
    cancelled_ = true;
    fail();
}

// A few ms: while the card has something to write a job at a time (Enaga writes 8 KB between two updates), else more.
void Bounce::step(uint32_t (*ms)()) {
    if (!working()) return;
    const uint32_t from = ms();
    while (state_ != kClosing && room()) {
        if (!g_->stems_ready()) break;                 // (one read from the card: it is waited for)
        if (!render_job()) break;
        pump(false);
        if (!working() || busy_ >= 0 || ms() - from >= 8) break;
    }
    if (state_ == kClosing) close_files();
    else if (working()) pump(false);
}

}  // namespace easydaw
