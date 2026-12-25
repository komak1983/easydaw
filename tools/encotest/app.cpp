// ENCOTEST: the encoders' contacts as they are, read about every microsecond while one knob after another is turned, kept in SIGNALS.BIN.
// Build: python3 $SDK/tools/build_app.py tools/encotest; copy the APP.ENA to ENAGA/APPS/ENCOTEST/ on the card; read the file with read.py.
// It only reads two input registers (Enaga's hal/encoders.c: the same pins). Nothing runs until OK is pressed.
#include <enaga/app.hpp>
#include <enaga/files.hpp>

#include <cstdint>

namespace {
#ifdef __TMS320C6X__
uint64_t cycles() {
    uint32_t lo, hi;
    __asm__ __volatile__("dint\n\tmvc .s2 TSCL, %0\n\tmvc .s2 TSCH, %1\n\trint" : "=b"(lo), "=b"(hi));
    return uint64_t(hi) << 32 | lo;
}
// Two bits a knob, A to VALUE: 3 at rest.
uint32_t contacts() {
    const uint32_t g3 = *reinterpret_cast<const volatile uint32_t *>(0x01E26048u) >> 16, g5 = *reinterpret_cast<const volatile uint32_t *>(0x01E26070u) >> 16;
    return (g3 >> 10 & 1u) << 3 | (g3 >> 12 & 1u) << 2 | (g3 >> 14 & 3u) | (g5 & 1u) << 5 | (g5 >> 2 & 1u) << 4 | (g5 >> 4 & 1u) << 7 |
           (g5 >> 5 & 1u) << 6 | (g5 >> 7 & 3u) << 8;
}
#else
uint64_t cycles() { return 0; }
uint32_t contacts() { return 0x3FF; }
#endif
constexpr uint32_t kRoom = 60000, kMs = 372000, kStepMs = 7000, kSteps = 8;
struct Mark { uint32_t at, what; };                  // at: cycles / 32; what: the contacts, | the step << 16, | 1 << 24 read again after a pause
struct Kept { uint32_t magic, count, most, reads; Mark marks[kRoom]; };

class EncoTest : public enaga::App {
public:
    bool init() override {
        kept_ = new Kept;
        return kept_ != nullptr;
    }
    void on_key(int key, bool down) override {
        if (!down || key != ENAGA_KEY_OK || (state_ != kWaiting && state_ != kDone && state_ != kFailed)) return;
        kept_->magic = 0x4F434E45, kept_->count = 0, kept_->most = kRoom, kept_->reads = 0;
        step_ = 0, state_ = kReady;
    }
    void update(uint32_t ms) override {
        if (state_ == kReady) {                      // 2 s to read which knob comes next
            if (!ready_at_) ready_at_ = ms | 1;
            if (ms - ready_at_ > 2000) ready_at_ = 0, state_ = kReading, from_ = cycles();
            return;
        }
        if (state_ == kSaving && drawn_ - saving_ > 2) {
            const uint32_t bytes = 16 + 8 * kept_->count;
            const char *const folder = enaga::files::data_folder();
            char path[96];
            int n = 0;
            for (; folder[n] && n < 80; n++) path[n] = folder[n];
            for (const char *s = "/SIGNALS.BIN"; *s; s++) path[n++] = *s;
            path[n] = 0;
            state_ = enaga::files::save(path, kept_, bytes) >= 0 ? kDone : kFailed;
            return;
        }
        if (state_ != kReading) return;
        const uint64_t began = cycles();
        uint32_t last = 0xFFFF, extra = 1u << 24, reads = 0;
        while (cycles() - began < 150u * kMs) {       // (then a frame, the keys)
            for (int i = 0; i < 16; i++) {
                const uint32_t now = contacts();
                if (now == last) continue;
                last = now;
                if (kept_->count < kRoom) kept_->marks[kept_->count++] = {uint32_t(cycles() >> 5), now | uint32_t(step_) << 16 | extra};
                extra = 0;
            }
            reads += 16;
        }
        kept_->reads += reads;
        if (cycles() - from_ < uint64_t(kStepMs) * kMs) return;
        state_ = ++step_ == int(kSteps) ? kSaving : kReady;
        saving_ = drawn_;
    }
    void audio(const float *, float *out, uint32_t frames) override {
        for (uint32_t i = 0; i < 2 * frames; i++) out[i] = 0.0f;
    }
    void draw(enaga::Canvas &canvas) override {
        canvas.clear();
        canvas.text(0, 0, "ENCODER TEST");
        if (state_ == kWaiting) {
            canvas.text(0, 24, "PRESS OK");
            canvas.text(0, 48, "THEN TURN THE KNOB", 10);
            canvas.text(0, 60, "SHOWN, WITH YOUR", 10);
            canvas.text(0, 72, "USUAL GESTURES", 10);
        } else if (state_ == kReady || state_ == kReading) {
            char name[] = "KNOB A";
            name[5] = char('A' + step_ / 2);
            canvas.text(0, 24, name);
            canvas.text(0, 40, step_ & 1 ? "TO THE LEFT" : "TO THE RIGHT");
            canvas.text(0, 64, state_ == kReady ? "GET READY" : "TURN!", state_ == kReady ? 8 : 15);
            const uint32_t done = state_ == kReading ? uint32_t((cycles() - from_) / kMs) * 128 / kStepMs : 0;
            canvas.rect(0, 90, int(done > 128 ? 128 : done), 8, 15);
        } else {
            canvas.text(0, 24, state_ == kSaving ? "SAVING..." : state_ == kDone ? "DONE, THANK YOU" : "FAILED: CARD?");
            if (state_ != kSaving) canvas.text(0, 48, "OK: AGAIN", 10);
        }
        drawn_ = drawn_ + 1;
    }

private:
    enum { kWaiting, kReady, kReading, kSaving, kDone, kFailed };
    Kept *kept_ = nullptr;
    int state_ = kWaiting, step_ = 0;
    uint32_t ready_at_ = 0, drawn_ = 0, saving_ = 0;
    uint64_t from_ = 0;
};
}  // namespace

ENAGA_APP(EncoTest)
