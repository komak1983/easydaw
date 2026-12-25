// The effects with a second way of working on the knob's left (simon, 25 Dec), 0 in the middle, on a PC:
// python3 -B <sdk>/tools/host_test.py app mirror
#include <enaga/testing.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
// How much of a frequency there is in a sound, from a frame on.
double tone_at(const std::vector<float> &x, double hz, size_t from) {
    double c = 0, s = 0;
    for (size_t i = from; i < x.size(); i++) c += x[i] * std::cos(6.283185307 * hz * double(i) / 48000.0), s += x[i] * std::sin(6.283185307 * hz * double(i) / 48000.0);
    return 2.0 * std::sqrt(c * c + s * s) / double(x.size() - from);
}
// The hardest corner of a sound: a jump shows there, whatever the sound's level.
double corner(const std::vector<float> &x, size_t from) {
    double most = 0;
    for (size_t i = from + 3; i < x.size(); i++) most = std::fmax(most, std::fabs(double(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
    return most;
}

void comb(Checks &t) {
    auto through = [](double hz, auto amount) {        // (a sine, PEIGNE's note 440 Hz)
        Comb c;
        std::vector<float> out;
        for (int b = 0; b < 600; b++) {
            float l[64], r[64];
            for (int i = 0; i < 64; i++) l[i] = r[i] = 0.2f * float(std::sin(6.283185307 * hz * double(b * 64 + i) / 48000.0));
            c.process(l, r, 64, amount(b), 440.0f);
            out.insert(out.end(), l, l + 64);
        }
        return out;
    };
    auto level = [&](double hz, int amount) { return tone_at(through(hz, [=](int) { return amount; }), hz, 19200) / 0.2; };
    const double r1 = level(440, 110), r2 = level(880, 110);
    std::printf("  PEIGNE at 440 Hz: x%.2f x%.2f\n", r1, r2);
    t.check("PEIGNE: every harmonic rings", r1 > 1.5 && r2 > 1.5);
    t.check("PEIGNE: nothing on the left (simon took it out)", through(500, [](int) { return -110; }) == through(500, [](int) { return 0; }));
}

std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    return g;
}
// A song or an automation kept with PEIGNE on its left (a day's test version): at 0 once read, never on the right.
void comb_kept(Checks &t) {
    static Song song;
    auto g = made();
    g->set_master(kMasterStutter, 90);
    g->record_master_movement(kMasterStutter, 3, 70);
    g->save_to(song, 120);
    song.master[kMasterStutter] = -90, song.master_movements[kMasterStutter][3] = -70;
    static Groove::Autos autos;
    __builtin_memset(&autos.mv[0][0], kNoMovement, sizeof autos.mv);
    autos.mark = 'B', autos.halves = 2, autos.mv[5][kMasterStutter] = -127;
    auto h = made();
    int tempo = 0;
    t.check("PEIGNE kept on the left: the song read", h->load_from(song, &tempo));
    t.check("PEIGNE kept on the left: 0", h->master(kMasterStutter) == 0 && h->master_movement(kMasterStutter, 3) == 0);
    h->adopt_autos(&autos);
    t.check("PEIGNE's automation on the left: 0", h->master_movement(kMasterStutter, 5) == 0);
    h->set_master(kMasterStutter, -50), h->record_master_movement(kMasterStutter, 6, -50);
    t.check("PEIGNE turned to the left: 0", h->master(kMasterStutter) == 0 && h->master_movement(kMasterStutter, 6) == 0);
}
// The song's left side for so many seconds at 120; `each` is called before every job (2.7 ms).
template <class F> std::vector<float> played(Groove &g, double seconds, F each) {
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    std::vector<float> out;
    for (int i = 0; i < int(seconds * 48000.0 / kJobFrames); i++) {
        each(i);
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t k = count; k < count + more; k++) ticks[k].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(ticks, count, l, r, kJobFrames);
        out.insert(out.end(), l, l + kJobFrames);
    }
    enaga::clock::stop();
    return out;
}
double rms(const std::vector<float> &x, double from, double to) {   // (seconds)
    double e = 0;
    const size_t a = size_t(from * 48000), b = std::min(x.size(), size_t(to * 48000));
    for (size_t i = a; i < b; i++) e += double(x[i]) * x[i];
    return std::sqrt(e / double(b - a));
}
double apart(const std::vector<float> &a, const std::vector<float> &b) {   // how different, against the first's own level
    double e = 0, d = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); i++) e += double(a[i]) * a[i], d += (double(a[i]) - b[i]) * (double(a[i]) - b[i]);
    return std::sqrt(d / e);
}
void held(Groove &g) {                                 // a pad's long chord
    for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.set_param(kPad, r, kLength, 16);
}

void flanger(Checks &t) {
    auto pad = [](auto v) {
        auto g = made();
        held(*g);
        return played(*g, 4.0, [&](int i) { g->set_strip(kPad, Groove::kFlanger, v(i)); });
    };
    const auto dry = pad([](int) { return 0; }), right = pad([](int) { return 80; }), left = pad([](int) { return -80; });
    const double d = rms(dry, 0.5, 4), r = rms(right, 0.5, 4), l = rms(left, 0.5, 4);
    std::printf("  FLANGER: right %+.1f dB, left %+.1f dB; left from right %.2f\n", 20 * std::log10(r / d), 20 * std::log10(l / d), apart(right, left));
    t.check("FLANGER left: another sound than right", apart(right, left) > 0.2 && apart(dry, left) > 0.2);
    t.check("FLANGER left: about as loud", std::fabs(20 * std::log10(l / d)) < 4.0);
    const auto across = pad([](int i) { return i / 94 % 2 ? 127 : -127; });
    std::printf("  FLANGER thrown from one end to the other: corner %.4f (without %.4f)\n", corner(across, 24000), corner(dry, 24000));
    t.below("FLANGER from one side to the other: no jump", corner(across, 24000), 0.06);
    auto drums = [](int own, int kit) {                // each drum's own, and the kit's over it
        auto g = made();
        for (int s = 0; s < 16; s += 4) g->set_step(kDrums, 1, s, true);
        g->set_strip(kDrums, Groove::kDrumFlange + 2, own), g->set_strip(kDrums, Groove::kKitFlange, kit);
        return played(*g, 2.0, [](int) {});
    };
    const auto none = drums(0, 0), minus = drums(-90, 0), plus = drums(90, 0);
    t.check("a drum's FLANGER to the left too", apart(none, minus) > 0.1 && apart(plus, minus) > 0.1);
    t.check("the kit's over it: the same as its own", apart(minus, drums(0, -90)) < 0.05);
    auto g = made();
    g->set_strip(kPad, Groove::kFlanger, -200), g->record_strip(kPad, Groove::kFlanger, 3, -100), g->set_strip(kPad, Groove::kWidth, -20);
    t.check("FLANGER's range, kept and recorded; the others' as before", g->strip_get(kPad, Groove::kFlanger) == -127 && g->strip_movement(kPad, Groove::kFlanger, 3) == -100 && g->strip_get(kPad, Groove::kWidth) == 0);
}

void pump(Checks &t) {
    auto take = [](auto v, bool kicks, float loud = 1.0f) {               // (a held chord on the left, the drums on the right)
        auto g = made();
        held(*g);
        g->set_track_pan(kDrums, kPanMax), g->set_track_pan(kPad, -kPanMax);
        if (loud < 1.0f) g->set_mix(kDrums, kMixVolume, int(80 * loud));
        if (kicks) for (int s = 0; s < 16; s += 4) g->set_step(kDrums, 0, s, true);
        return played(*g, 4.0, [&](int i) { g->set_strip(kPad, Groove::kDuck, v(i)); });
    };
    auto still = [](int v) { return [v](int) { return v; }; };
    const auto dry = take(still(0), true), left = take(still(-127), true), right = take(still(127), true);
    // Beats of half a second: just after the kick, and just before the next one.
    auto part = [](const std::vector<float> &x, double from, double to) {
        double e = 0;
        for (int b = 2; b < 8; b++) { const double v = rms(x, b * 0.5 + from, b * 0.5 + to); e += v * v; }
        return std::sqrt(e / 6);
    };
    const double on = part(left, 0.03, 0.08) / part(dry, 0.03, 0.08), off = part(left, 0.4, 0.48) / part(dry, 0.4, 0.48);
    const double on_r = part(right, 0.03, 0.08) / part(dry, 0.03, 0.08), off_r = part(right, 0.4, 0.48) / part(dry, 0.4, 0.48);
    std::printf("  POMPE left: %.2f under the kick, %.3f before the next; right: %.2f, %.2f\n", on, off, on_r, off_r);
    t.check("POMPE left: open under the kick only", on > 0.65 && off < 0.12);
    t.check("POMPE right: shut under the kick, back before the next (simon, 25 Dec)", on_r < 0.1 && off_r > 0.9);
    const auto half = take(still(64), true), soft = take(still(127), true, 0.4f);
    const double on_h = part(half, 0.03, 0.08) / part(dry, 0.03, 0.08), off_h = part(half, 0.4, 0.48) / part(dry, 0.4, 0.48), on_s = part(soft, 0.03, 0.08) / part(dry, 0.03, 0.08);
    std::printf("  POMPE half way: %.2f under the kick, %.2f before the next; all the way, a soft kick: %.2f\n", on_h, off_h, on_s);
    t.check("POMPE half way: the kick's own shape, as it was all the way", on_h < 0.6 && on_h > 0.2 && off_h > 0.9);
    t.check("POMPE all the way: a soft kick as a loud one", on_s < 0.1);
    double most = 0;                                   // (turned slowly from one half to the other: no step)
    { const auto slow = take([](int i) { return i / 6; }, true); most = corner(slow, 24000); }
    t.below("POMPE turned from 0 to its end: no jump", most, 0.01);
    t.below("POMPE all the way left, no drums: silent", rms(take(still(-127), false), 1, 4) / rms(dry, 1, 4), 0.001);
    const auto across = take([](int i) { return i / 47 % 2 ? 127 : -127; }, true);
    std::printf("  POMPE thrown from one end to the other: corner %.5f (without %.5f)\n", corner(across, 24000), corner(dry, 24000));
    t.below("POMPE from one side to the other: no jump", corner(across, 24000), 0.01);
    auto g = made();
    g->set_strip(kPad, Groove::kDuck, -127), g->set_strip(kDrums, Groove::kDuck, -127);
    t.check("POMPE -127 to 127, the drums' PUNCH -64 to 64", g->strip_get(kPad, Groove::kDuck) == -127 && g->strip_get(kDrums, Groove::kDuck) == -64);
}

void expander(Checks &t) {
    // Each instrument: about as loud as without it, its quiet parts lower.
    struct { const char *name; int track, row; } const kSounds[4] = {{"drums", kDrums, 1}, {"bass", kBass, 0}, {"pad", kPad, 2}, {"rhodes", kPiano, 2}};
    for (const auto &s : kSounds) {
        auto take = [&](auto v) {
            auto g = made();
            if (s.track == kPiano) g->set_instrument(kPiano, kPianoRhodes);   // (RHODES: the PIANO's wooden board rings after COMPRESSE)
            for (int at : {0, 6, 10}) g->set_step(s.track, s.row, at, true);
            return played(*g, 4.0, [&](int i) { g->set_tone(s.track, kToneComp, v(i)); });
        };
        const auto dry = take([](int) { return 0; }), half = take([](int) { return -64; }), full = take([](int) { return -127; });
        auto levels = [](const std::vector<float> &x) {   // (20 ms apiece, from the loudest down)
            std::vector<double> l;
            for (double at = 0.5; at < 3.9; at += 0.02) l.push_back(20 * std::log10(rms(x, at, at + 0.02) + 1e-6));
            std::sort(l.rbegin(), l.rend());
            return l;
        };
        const auto a = levels(dry), b = levels(half), c = levels(full);
        const size_t q = a.size() * 6 / 10;
        const double by = 20 * std::log10(rms(full, 0.5, 4) / rms(dry, 0.5, 4)), mid = 20 * std::log10(rms(half, 0.5, 4) / rms(dry, 0.5, 4));
        std::printf("  COMPRESSE left, %s: %+.1f dB at half, %+.1f dB at the end; its softer parts %+.1f, %+.1f dB\n", s.name, mid, by, b[q] - a[q], c[q] - a[q]);
        t.check("COMPRESSE left: about as loud", std::fabs(by) < 2.5 && std::fabs(mid) < 2.5);
        t.check("COMPRESSE left: the soft parts no louder than the loud ones", c[q] - a[q] < c[2] - a[2] + 0.1);
        const auto across = take([](int i) { return i / 47 % 2 ? 127 : -127; });
        std::printf("    thrown from one end to the other: corner %.4f (without %.4f, all the way left %.4f)\n", corner(across, 24000), corner(dry, 24000), corner(full, 24000));
        t.check("COMPRESSE from one side to the other: no jump", corner(across, 24000) < 4.0 * corner(dry, 24000) + 0.01);
    }
    auto g = made();
    g->set_tone(kPad, kToneComp, -100), g->set_tone(kPad, kToneDrive, -100), g->record_tone(kPad, kToneComp, 2, -50), g->record_tone(kPad, kToneCrush, 2, -50);
    auto song = std::make_unique<Song>();
    g->save_to(*song, 120);
    auto h = made();
    t.check("COMPRESSE under 0 is kept in the song, the others from 0", h->load_from(*song, nullptr) && h->tone(kPad, kToneComp) == -100 && h->tone(kPad, kToneDrive) == 0 &&
            h->tone_movement(kPad, kToneComp, 2) == -50 && h->tone_movement(kPad, kToneCrush, 2) == 0);
}

// TENSION on the drums (simon, 25 Dec): a kick's or a tom's body on another note, its attack to the bit; the others tight and short, or
// slack and long, no pitch moving.
void tension(Checks &t) {
    int order = 0, loud = 0;
    double worst = 0;
    for (int kit = 0; kit < kKitCount; kit++)
        for (int row = 0; row < kRows; row++) {
            const auto hits = [&](int v) {
                auto g = made();
                g->set_instrument(kDrums, kit), g->set_synth(kDrums, row, 5, v);
                return played(*g, 0.6, [&](int i) { if (i == 0 || i == 100) g->hit(kDrums, row, 110); });
            };
            const auto plain = hits(0), slack = hits(-64), tight = hits(64);
            const auto of = [&](const std::vector<float> &x) {   // (how high its power lies, how late)
                double a = 1e-12, b = 0, late = 0;
                for (size_t i = 1; i < 12000; i++) a += x[i] * x[i], b += (x[i] - x[i - 1]) * (x[i] - x[i - 1]), late += double(i) * x[i] * x[i];
                return std::pair<double, double>(std::sqrt(b / a), late / a);
            };
            const auto top = [](const std::vector<float> &x) { double m = 0; for (float v : x) m = std::fmax(m, std::fabs(double(v))); return m; };
            const auto a = of(slack), b = of(tight);
            const bool note = std::equal(slack.begin() + 100, slack.begin() + 600, tight.begin() + 100);   // (a kick, a tom: heard below)
            if (!note && !(b.first > 1.01 * a.first || b.second < 0.8 * a.second)) order++, std::printf("    kit %d pad %d: slack %.3f %.0f, tight %.3f %.0f\n", kit, row + 1, a.first, a.second, b.first, b.second);
            if (top(slack) > 1.6 * top(plain) || top(tight) > 1.6 * top(plain)) loud++, std::printf("    kit %d pad %d: louder (%.2f, %.2f, %.2f)\n", kit, row + 1, top(slack), top(plain), top(tight));
            worst = std::fmax(worst, corner(slack, 2400) / (corner(plain, 2400) + 0.01));
        }
    // TECHNO's kick (50 Hz): its first 12 ms to the bit, then its body right on the note asked.
    for (int n : {-12, -5, 7, 12}) {
        const auto kick = [&](int v) {
            auto g = made();
            g->set_instrument(kDrums, kKitTechno), g->set_synth(kDrums, 0, 5, v), g->set_param(kDrums, 0, kReverb, 0);
            return played(*g, 0.6, [&](int i) { if (i == 0) g->hit(kDrums, 0, 110); });
        };
        const auto a = kick(0), b = kick(Groove::tension_kept(n));
        size_t on = 0, same = 0;
        while (on < a.size() && std::fabs(a[on]) < 1e-5) on++;
        while (same < a.size() && a[same] == b[same]) same++;
        const auto pitch = [](const std::vector<float> &x) {
            double first = 0, last = 0; int count = 0;
            for (size_t i = 12000; i < 27000; i++) if (x[i - 1] < 0 && x[i] >= 0) { last = double(i) - x[i] / (x[i] - x[i - 1]); if (!count++) first = last; }
            return 48000.0 * (count - 1) / (last - first);
        };
        const double by = 12 * std::log2(pitch(b) / pitch(a));
        std::printf("  TENSION %+d: the kick's first %.1f ms as made, its body %+.2f semitones\n", n, double(same - on) / 48, by);
        t.check("TENSION: the attack to the bit, the body on its note", Groove::tension_notch(Groove::tension_kept(n)) == n && same - on > 480 && std::fabs(by - n) < 0.3);
    }
    std::printf("  TENSION all the way left: corner x%.2f at most\n", worst);
    t.check("TENSION: tight, every drum is higher or shorter than slack", order == 0);
    t.check("TENSION: about as loud", loud == 0);
    t.below("TENSION left: no jump", worst, 1.5);
}
}  // namespace

int main() {
    Checks t;
    comb(t);
    comb_kept(t);
    flanger(t);
    pump(t);
    expander(t);
    tension(t);
    return t.finish();
}
