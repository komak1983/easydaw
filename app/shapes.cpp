#include "shapes.hpp"

#include <enaga/app.hpp>

#include <new>

namespace easydaw {

const char *Shapes::file(int i) {
    static const char *const kNames[kSounds] = {
        "FORME00.WAV", "FORME01.WAV", "FORME02.WAV", "FORME03.WAV", "FORME04.WAV", "FORME05.WAV", "FORME06.WAV",
        "FORME07.WAV", "FORME08.WAV", "FORME09.WAV", "FORME10.WAV", "FORME11.WAV", "FORME12.WAV", "FORME13.WAV",
        "FORME14.WAV", "FORME15.WAV", "FORME16.WAV", "FORME17.WAV", "FORME18.WAV"};
    return kNames[i];
}

bool Shapes::init(Groove &g, SoundKeeper &keeper) {
    g_ = &g, keeper_ = &keeper;
    for (int i = 0; i < kSounds; i++) kept_.set[i] = first(i);
    kept_.magic = kMagic;
    return work_.init();
}

int Shapes::longest(int i) const {
    const uint32_t n = g_->made_length(i), most = n > 1 ? uint32_t(uint64_t(kMost) * 100u / n) : uint32_t(kLongMax);
    return most > uint32_t(kLongMax) ? kLongMax : int(most);
}

uint32_t Shapes::length(int i) const {
    const uint32_t n = g_->made_length(i), frames = plain(at(i)) ? n : Reshaper::length(n, shape(at(i), n));
    return frames > kMost ? kMost : frames;
}

// ---- the memory of the results ----

bool Shapes::take(Made &m, uint32_t frames, bool pitch) {
    const uint32_t more = frames * 4u;
    if (bytes_ + more > kBytes) return false;
    m.x = new (std::nothrow) float[frames];
    m.pitch = pitch ? new (std::nothrow) uint16_t[Groove::wear_pitches(frames)] : nullptr;
    m.frames = frames;
    bytes_ += more;
    if (m.x && (m.pitch || !pitch)) return true;
    give_back(m);
    return false;
}
void Shapes::give_back(Made &m) {
    if (m.frames) bytes_ -= m.frames * 4u;
    delete[] m.x;
    delete[] m.pitch;
    m = {};
}
void Shapes::sweep() {
    for (Made &m : old_) if (m.x && !g_->plays(m.x)) give_back(m);
}
// Not wanted any more, but a note may still be playing it.
void Shapes::put_aside(Made &m) {
    if (!m.x) return;
    sweep();
    for (Made &o : old_) if (!o.x) { o = m, m = {}; return; }
    m = {};                                            // (never: step() starts nothing without room here)
}

// ---- the settings ----

void Shapes::drop_now() {
    if (now_ < 0) return;
    if (given_ && next_.x) put_aside(next_); else give_back(next_);
    now_ = -1, given_ = false;
}

void Shapes::set(int i, int percent, int high, int way, uint32_t fit, float tempo) {
    Set &s = kept_.set[i];
    const uint32_t n = g_->made_length(i);
    if (fit && fit == n) percent = 100;                // (it is that long as it was made)
    if (fit == n || !fits(n, fit)) fit = 0;
    if (fit) percent = int(100.0f * float(fit) / float(n) + 0.5f);
    const int most = longest(i);
    percent = percent < kLongMin ? kLongMin : percent > most ? most : percent;
    high = high < -kHighMax ? -kHighMax : high > kHighMax ? kHighMax : high;
    way = way < 0 ? 0 : way >= kWays ? kWays - 1 : way;
    if (s.percent == percent && s.high == high && s.way == way && s.fit == fit) {
        if (s.tempo < tempo || s.tempo > tempo) s.tempo = tempo, serial_++;
        return;
    }
    const bool same = plain(s) && percent == 100 && high == 0 && fit == 0;   // (the way alone, with nothing to do)
    s.percent = uint16_t(percent), s.high = int8_t(high), s.way = uint8_t(way), s.fit = fit, s.tempo = tempo, s.frames = 0, s.sum = 0;
    serial_++;
    if (same || n < 2) return;
    if (now_ == i) drop_now();
    want_ |= 1u << i;
}

void Shapes::reset(int i) {
    const bool was = !plain(at(i)), fitted = at(i).tempo > 0.0f;
    if (now_ == i) drop_now();
    want_ &= ~(1u << i);
    put_aside(worn_[i]);                               // (the recording plays again: Groove::set_..._length)
    const Set s = first(i);
    if (was || fitted || at(i).way != s.way) kept_.set[i] = s, serial_++;
    if (was) keeper_->mark(file(i), nullptr, 0);
}

void Shapes::again(int i) {
    if (plain(at(i))) return;
    if (now_ == i) drop_now();
    want_ |= 1u << i;
}

void Shapes::close() {
    drop_now();
    want_ = 0, took_ = false;
    for (Made &m : worn_) put_aside(m);
    sweep();
    for (int i = 0; i < kSounds; i++) kept_.set[i] = first(i);
}

void Shapes::open(uint8_t *scratch) {
    for (int i = 0; i < kSounds; i++) g_->bared(i);
    Kept k;
    if (!load_bytes(kFile, &k, sizeof k) || k.magic != kMagic) return;
    for (int i = 0; i < kSounds; i++) {
        Set s = k.set[i];
        if (s.way >= kWays || s.high < -kHighMax || s.high > kHighMax || s.percent < kLongMin || s.percent > kLongMax) continue;
        kept_.set[i] = s;
        const uint32_t n = g_->made_length(i);
        if (plain(s) || n < 2) continue;
        if (!s.fit && s.percent > longest(i)) kept_.set[i].percent = uint16_t(longest(i));
        // Its result from the card, if it is the one these settings gave; else worked out again.
        const Shape shape = Shapes::shape(kept_.set[i], n);
        uint32_t frames = Reshaper::length(n, shape);
        frames = frames > kMost ? kMost : frames;
        Made &m = worn_[i];
        if (s.frames == frames && take(m, frames, i >= kRows)) {
            if (load_wav(file(i), m.x, frames, scratch) == frames && sum(m.x, 0, frames, 0, 32768.0f) == s.sum) {
                g_->wear(i, m.x, frames, float(s.high), m.pitch);
                continue;
            }
            give_back(m);
        }
        want_ |= 1u << i;
    }
}

// ---- the work ----

// The result as the card keeps it (16 bits), summed.
uint32_t Shapes::sum(const float *x, uint32_t from, uint32_t to, uint32_t was, float scale) {
    for (uint32_t i = from; i < to; i++) {
        float v = x[i] * scale;
        v = v > 32767.0f ? 32767.0f : v < -32768.0f ? -32768.0f : v;
        was = was * 31u + uint32_t(int32_t(v));
    }
    return was;
}

void Shapes::hand_over() {
    const int i = now_;
    g_->wear(i, next_.x, next_.frames, float(at(i).high), next_.pitch);
    given_ = took_ = true;
}

bool Shapes::took() {
    const bool t = took_ && (now_ < 0 || given_) && !g_->wearing(last_);
    if (t) took_ = false;
    return t;
}

// A recording changed under its settings (a layer more on a loop, one taken back): its result made again.
void Shapes::look_bared() {
    for (int i = 0; i < kSounds; i++) {
        if (!g_->bared(i) || plain(at(i))) continue;
        if (now_ == i) drop_now();
        put_aside(worn_[i]);
        if (g_->made_length(i) > 1) want_ |= 1u << i;
    }
}

void Shapes::step(uint32_t ms, bool early, uint32_t from) {
    look_bared();
    int old = 0;
    for (const Made &m : old_) old += m.x != nullptr;
    if (now_ < 0 && old > 0) sweep();
    if (now_ < 0 && (want_ == 0 || old > kOld / 2)) return;
    const uint32_t began = enaga::ms();
    if (now_ < 0) {
        int i = 0;
        while (!(want_ >> i & 1u)) i++;
        if (g_->wearing(i)) return;                    // (the one before not taken yet)
        const Set &s = at(i);
        const uint32_t n = g_->made_length(i);
        want_ &= ~(1u << i);
        last_ = i;
        if (plain(s) || n < 2) {                       // the recording itself again
            if (g_->heard_frames(i) == g_->made_frames(i)) return;
            g_->wear(i, nullptr, 0, 0.0f, nullptr);
            put_aside(worn_[i]);
            keeper_->mark(file(i), nullptr, 0);
            took_ = true;
            return;
        }
        const Shape shape = Shapes::shape(s, n);
        uint32_t frames = Reshaper::length(n, shape);
        frames = frames > kMost ? kMost : frames;
        if (!take(next_, frames, i >= kRows)) {
            if (worn_[i].x) {                          // room for one of them only: the recording is heard meanwhile
                g_->wear(i, nullptr, 0, 0.0f, nullptr);
                put_aside(worn_[i]);
                keeper_->mark(file(i), nullptr, 0);
                want_ |= 1u << i;
                return;
            }
            for (const Made &m : old_) if (m.x) { want_ |= 1u << i; return; }   // (some comes back in a moment)
            refused_ = true;
            keeper_->mark(file(i), nullptr, 0);
            const uint8_t way = s.way;
            kept_.set[i] = first(i), kept_.set[i].way = way, serial_++;
            return;
        }
        now_ = i, given_ = false, summed_ = 0, sum_ = 0;
        work_.begin(g_->made_frames(i), n, shape, next_.x, frames, g_->made_pitch(i));
        return;
    }
    const int i = now_;
    do {
        if (work_.working()) { work_.step(); continue; }
        if (summed_ < next_.frames) {
            const uint32_t to = summed_ + 8192 < next_.frames ? summed_ + 8192 : next_.frames;
            sum_ = sum(next_.x, summed_, to, sum_), summed_ = to;
            continue;
        }
        // All there: heard (unless its start already is), and to the card once the music is stopped.
        if (!given_) hand_over();
        put_aside(worn_[i]);
        worn_[i] = next_, next_ = {};
        now_ = -1;
        Set &s = kept_.set[i];
        if (s.frames != worn_[i].frames || s.sum != sum_) s.frames = worn_[i].frames, s.sum = sum_, serial_++;
        keeper_->mark(file(i), worn_[i].x, worn_[i].frames);
        return;
    } while (enaga::ms() - began < ms);
    if (early && !given_ && work_.ready() > from + 12000) hand_over();
}

}  // namespace easydaw
