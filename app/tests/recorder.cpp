// The recorder and the trimming on a PC: python3 -B <sdk>/tools/host_test.py app recorder
#include <enaga/testing.hpp>

#include <cmath>
#include <vector>

#include "../groove.hpp"
#include "../recorder.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

// Feeds a mono signal to the recorder as audio() would, in blocks of 64 stereo frames.
void feed(Recorder &r, const Buffer &mono) {
    float block[2 * 64];
    for (size_t at = 0; at < mono.size(); at += 64) {
        const size_t n = mono.size() - at < 64 ? mono.size() - at : 64;
        for (size_t i = 0; i < n; i++) block[2 * i] = block[2 * i + 1] = mono[at + i];
        r.process(block, uint32_t(n));
    }
}

}  // namespace

int main() {
    Checks t;
    Recorder r;
    r.init();

    // Silence, then a 0.3 s tone, then silence: it waits, records the tone, and stops by itself.
    Buffer in = silence(frames(0.5));
    const Buffer tone = sine(440, frames(0.3), 0.3);
    in.insert(in.end(), tone.begin(), tone.end());
    const Buffer after = silence(frames(1.0));
    in.insert(in.end(), after.begin(), after.end());

    r.arm();
    feed(r, silence(64));
    t.check("armed: waits for a sound", r.state() == Recorder::kWaiting);
    feed(r, in);
    t.check("stops by itself after the sound", r.state() == Recorder::kDone);
    t.near("records the tone and the quiet after it (frames)", double(r.length()), 480 + 14400 + 24000, 200);

    // Trimming: the tone alone, a little either side, at a 0.9 peak.
    std::vector<float> out(kRecordMaxFrames);
    const uint32_t n = trim(r.data(), r.length(), out.data(), kRecordMaxFrames);
    t.near("trimmed to the tone (frames)", double(n), 14400 + 96 + 1440, 500);
    float peak_out = 0.0f;
    for (uint32_t i = 0; i < n; i++) peak_out = std::max(peak_out, std::abs(out[i]));
    t.near("at a 0.9 peak", peak_out, 0.9, 0.01);
    t.check("starting and ending at silence", std::abs(out[0]) < 1e-3f && std::abs(out[n - 1]) < 1e-3f);
    {   // The record key's click (3 ms, loud, 50 ms in), half a second of nothing, then a soft voice: the voice is kept.
        std::vector<float> take(48000 * 2, 0.0f);
        for (int i = 0; i < 144; i++) take[2400 + i] = (i % 2 ? 0.8f : -0.8f);
        for (int i = 0; i < 24000; i++) take[28800 + i] = 0.2f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        std::vector<float> kept(kVoiceMaxFrames);
        const uint32_t m = trim(take.data(), uint32_t(take.size()), kept.data(), kVoiceMaxFrames);
        t.check("the key's click is left out: the sound starts with the voice", m > 24000 && m < 24000 + 2400);
        float top = 0.0f;
        for (uint32_t i = 0; i < m; i++) top = std::fabs(kept[i]) > top ? std::fabs(kept[i]) : top;
        t.check("the voice is evened, not the click", top > 0.85f && top < 0.95f);
        // The same voice, then a second of nothing and the click of the key that stops it: neither is kept.
        std::vector<float> stopped(48000 * 2, 0.0f);
        for (int i = 0; i < 24000; i++) stopped[9600 + i] = 0.2f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        for (int i = 0; i < 144; i++) stopped[94000 + i] = (i % 2 ? 0.8f : -0.8f);
        const uint32_t e = trim(stopped.data(), uint32_t(stopped.size()), kept.data(), kVoiceMaxFrames);
        t.check("the last key's click is left out, and the silence before it", e > 24000 && e < 24000 + 2400);
        // A voice still going as the key is pressed: to its end.
        for (int i = 33600; i < 96000; i++) stopped[i] = 0.2f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        t.check("a voice cut by the key is kept to the end", trim(stopped.data(), uint32_t(stopped.size()), kept.data(), kVoiceMaxFrames) > 85000);
        // A tap alone, recorded on purpose: it is the sound.
        std::vector<float> tap(48000, 0.0f);
        for (int i = 0; i < 144; i++) tap[2400 + i] = (i % 2 ? 0.8f : -0.8f);
        t.check("a tap alone is kept", trim(tap.data(), uint32_t(tap.size()), kept.data(), kVoiceMaxFrames) > 100);
    }
    {   // A noise from the very start, dying away (the input settling, a hand on the keys), a short quiet, then the voice.
        const uint32_t second = 48000;
        std::vector<float> take(2 * second, 0.0f), kept(kVoiceMaxFrames);
        uint32_t seed = 1;
        auto noise = [&](float level) { seed = seed * 1664525u + 1013904223u; return level * (float(seed >> 16) / 32768.0f - 1.0f); };
        auto voice = [&](uint32_t from, uint32_t count, float level) {
            for (uint32_t i = 0; i < count; i++) take[from + i] = level * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        };
        auto length = [&] { return trim(take.data(), uint32_t(take.size()), kept.data(), kVoiceMaxFrames); };
        for (uint32_t i = 0; i < 14400; i++) take[i] = noise(0.12f * (1.0f - float(i) / 14400.0f));
        voice(23040, 48000, 0.6f);
        const uint32_t n = length();
        t.check("the noise before the voice is left out", n > 48000 && n < 48000 + 2400 + 1440);
        voice(0, 14400, 0.5f);                         // a word as strong, from the start: kept
        t.check("a first word at once is kept", length() > 23040 + 48000 - 200);
        voice(0, 14400, 0.1f);                         // a soft one that runs into the next: kept
        voice(14400, 8640, 0.1f);
        t.check("a soft beginning that runs on is kept", length() > 23040 + 48000 - 200);
        // Getting ready: a noise, nothing for a second, a knock, nothing, then the voice: it starts there.
        std::vector<float> long_wait(4 * second, 0.0f);
        for (uint32_t i = 0; i < 12000; i++) long_wait[i] = noise(0.1f);
        for (uint32_t i = 0; i < 480; i++) long_wait[60000 + i] = noise(0.06f);
        const uint32_t there = 86400;
        for (uint32_t i = 0; i < 72000; i++) long_wait[there + i] = 0.6f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        auto start = [&](bool easy) { return double(sound_start(long_wait.data(), uint32_t(long_wait.size()), easy)); };
        t.near("the sound begins after the time taken to begin", start(false), there - 240, 20);
        // A soft word (a quarter as strong), 0.3 s of quiet, then the voice: cut nowhere; KEY's DEBUT goes to the voice.
        for (uint32_t i = 0; i < there; i++) long_wait[i] = i >= 48000 && i < 72000 ? 0.15f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f) : 0.0f;
        t.near("a soft first word is kept", start(false), 48000 - 240, 60);
        t.near("DEBUT on what follows it", start(true), there - 240, 20);
        // A knock at the end, five times as strong as the voice: the voice still counts.
        for (uint32_t i = 0; i < 960; i++) long_wait[184000 + i] = noise(3.0f);
        t.check("a loud knock at the end moves nothing", start(true) <= there);
        // The end: a voice dying away, the room, a knock, the hand on its way to REC.
        const uint32_t whole = 4 * second, ends = 96000;
        std::vector<float> late(whole);
        for (uint32_t i = 0; i < whole; i++) late[i] = noise(0.002f);
        for (uint32_t i = 0; i < ends; i++) {
            const float g = i < 48000 ? 0.6f : 0.6f * std::exp(-float(i - 48000) / 9000.0f);   // (0.8 s to the room's noise)
            late[i] += g * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        }
        auto last = [&](bool easy) { return sound_end(late.data(), whole, easy); };
        const uint32_t quiet_after = last(false);
        t.check("the end: down to the room's noise", quiet_after > 48000 + 30000 && quiet_after < ends);
        for (uint32_t i = 0; i < 480; i++) late[130000 + i] += noise(0.06f);
        for (uint32_t i = whole - 9600; i < whole; i++) late[i] += noise(0.05f);
        t.near("the end: a knock and a hand after it are left out", last(false), quiet_after, 960);
        for (uint32_t i = 0; i < 4800; i++) late[150000 + i] += noise(0.7f);
        t.check("a strong one long after is kept", last(false) > 154800);
        t.near("FIN is put before it", last(true), quiet_after, 960);
        for (uint32_t i = 150000; i < 170000; i++) late[i] += 0.15f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
        t.check("a soft last word is kept", last(false) >= 170000 && last(true) >= 170000);
        int notch = 0;
        const uint32_t n0 = 150000, s0 = 40321, off = onto_notch(s0, n0, 254, &notch);
        t.check("DEBUT's notch falls on the sound's start", notch > 0 && off < n0 / 254 + 2 &&
                std::fabs(double(notch) * double(n0 - off - 1) / 254.0 - double(s0 - off)) < 2.0);
    }
    {   // The built-in microphone: the rumble goes, the voice stays, INPUT R is as it comes.
        auto through = [&](float hz, bool cut) {
            Recorder m;
            m.init();
            m.set_no_rumble(cut);
            Buffer x(96000);
            for (uint32_t i = 0; i < 96000; i++) x[i] = 0.5f * std::sin(6.2831853f * hz * float(i) / 48000.0f);
            m.arm(kVoiceMaxFrames, 72000, true);
            feed(m, x);
            float top = 0.0f;
            for (uint32_t i = 48000; i < m.length(); i++) top = std::max(top, std::abs(m.data()[i]));
            return top * 2.0f;
        };
        t.check("a rumble at 15 Hz is left out", through(15.0f, true) < 0.06f);
        t.near("a low voice (110 Hz) stays", through(110.0f, true), 0.93, 0.03);
        t.near("a voice (230 Hz) is as it was", through(230.0f, true), 1.0, 0.01);
        t.near("INPUT R: the lowest too", through(30.0f, false), 1.0, 0.01);
    }
    {   // Ticks in the quiet after the sound: it ends by itself all the same; a soft voice goes on.
        for (int soft = 0; soft < 2; soft++) {
            Recorder m;
            m.init();
            m.arm(kVoiceMaxFrames, 72000, true);
            Buffer x(5 * 48000, 0.0f);
            for (uint32_t i = 0; i < 48000; i++) x[i] = 0.4f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
            for (uint32_t i = 48000; i < x.size(); i++)
                x[i] = soft ? 0.012f * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f) : i % 14400 < 8 ? 0.015f : 0.0f;
            feed(m, x);
            if (soft) t.check("a soft voice doesn't end it", m.state() == Recorder::kRecording);
            else t.check("ticks don't keep it going", m.state() == Recorder::kDone && m.length() < 48000 + 72000 + 14400);
        }
    }
    {   // The gate: hiss, two tones, the second dying away: the hiss between them lowered, the tones as they were.
        uint32_t seed = 7;
        auto noise = [&](float level) { seed = seed * 1664525u + 1013904223u; return level * (float(seed >> 16) / 32768.0f - 1.0f); };
        for (int soft = 0; soft < 2; soft++) {
            Recorder m;
            m.init();
            Buffer quiet(48000), x(4 * 48000);
            for (float &v : quiet) v = noise(0.002f);
            feed(m, quiet);
            t.near("the room is heard before a take (dB)", 10.0 * std::log10(m.room() / (0.002 * 0.002 / 3.0)), 0.0, 1.0);
            const float level = soft ? 0.03f : 0.3f;
            for (uint32_t i = 0; i < x.size(); i++) {
                const float g = i >= 24000 && i < 48000 ? 1.0f : i >= 120000 ? std::exp(-float(i - 120000) / 6000.0f) : 0.0f;
                x[i] = noise(0.002f) + level * g * std::sin(6.2831853f * 220.0f * float(i) / 48000.0f);
            }
            m.arm(kLoopMaxFrames, 480000, true);
            feed(m, x);
            m.stop();
            feed(m, silence(64));
            const uint32_t n = m.length();
            m.hush();
            const float *y = m.data();
            auto power = [&](const float *s, uint32_t from, uint32_t to) { double e = 0.0; for (uint32_t i = from; i < to; i++) e += double(s[i]) * s[i]; return 10.0 * std::log10(e / (to - from)); };
            t.check("the gate keeps the length", m.length() == n);
            t.near("the hiss between two sounds (dB)", power(y, 80000, 110000) - power(x.data(), 80000, 110000), soft ? 0.0 : -14.0, 0.2);
            bool same = true;
            for (uint32_t i = 24000; i < 24000 + 24000; i++) same = same && y[i] == x[i];
            for (uint32_t i = 120000; i < 120000 + 24000; i++) same = same && y[i] == x[i];
            t.check("the sounds, from their first wave to 35 dB down, are untouched", same);
        }
    }
    {   // the longest voice, worked out after the take: in steps, the sound computed every 0.1 s of it, the same as in one go
        std::vector<float> take(kVoiceMaxFrames, 0.0f), whole(kVoiceMaxFrames), kept(kVoiceMaxFrames);
        for (uint32_t i = 9000; i < 250000; i++) take[i] = 0.4f * float(int(i * 7919u % 2001u) - 1000) * 0.001f;
        static int breaths;
        breaths = 0;
        set_breath([](void *) { breaths++; }, nullptr);
        const uint32_t n = trim(take.data(), kVoiceMaxFrames, whole.data(), kVoiceMaxFrames);
        const int all = breaths;
        Trim steps(take.data(), kVoiceMaxFrames, kept.data(), kVoiceMaxFrames, false);
        int count = 1, most = 0, was = breaths;
        while (steps.step()) count++, most = breaths - was > most ? breaths - was : most, was = breaths;
        set_breath(nullptr, nullptr);
        t.check("a long take is worked out in 4 steps, as in one go", count == 4 && n > 0 && steps.kept() == n && kept == whole);
        t.check("and the sound is computed all along", all >= 180 && most <= 61);
    }
    t.check("silence trims to nothing", trim(silence(1000).data(), 1000, out.data(), kRecordMaxFrames) == 0);

    // Stop while waiting gives up; stop while recording ends it there.
    r.arm();
    feed(r, silence(640));
    r.stop();
    feed(r, silence(64));
    t.check("stop while waiting: idle", r.state() == Recorder::kIdle);
    r.arm();
    feed(r, sine(300, frames(0.2), 0.5));
    r.stop();
    feed(r, silence(64));
    t.check("stop while recording: done", r.state() == Recorder::kDone);
    t.near("with what came so far (frames)", double(r.length()), 480 + frames(0.2), 200);

    // At once (a pad touched): recording from the start, the quiet before the sound kept, ending after it.
    r.arm(kRecordMaxFrames, 24000, true);
    feed(r, silence(64));
    t.check("at once: records straight away", r.state() == Recorder::kRecording);
    feed(r, in);
    t.check("at once: stops after the sound", r.state() == Recorder::kDone);
    t.near("at once: from the touch (frames)", double(r.length()), 64 + 24000 + 14400 + 24000, 200);

    // Armed again after a recording: until audio has seen it, not the last one's kDone (its sound must not come
    // back as the new one).
    t.check("the last recording is done", r.state() == Recorder::kDone && r.heard());
    r.arm(kRecordMaxFrames, 24000, true);
    t.check("armed again: not done, nothing heard yet", r.state() != Recorder::kDone && !r.heard());
    feed(r, silence(64));
    t.check("then recording afresh", r.state() == Recorder::kRecording && r.length() == 64);
    r.cancel();
    feed(r, silence(64));

    // A long sound stops at the most.
    r.arm();
    feed(r, sine(200, frames(4.0), 0.5));
    t.check("a long sound stops at 2.5 s", r.state() == Recorder::kDone && r.length() == kRecordMaxFrames);

    // A recorded sound on a drum pad plays instead of the drum, at its pitch.
    Groove g;
    g.init();
    const Buffer voice = sine(500, frames(0.4), 0.8);
    for (size_t i = 0; i < voice.size(); i++) g.sample_frames(kKick)[i] = voice[i];
    g.set_sample_length(kKick, uint32_t(voice.size()));
    g.hit(kDrums, kKick, 127);
    Buffer played = channel(render(frames(0.6), [&](float *l, float *rt, int k) {
        g.render(nullptr, 0, l, rt, uint32_t(k));
    }), 0);
    t.near("the pad plays the recording (Hz)", frequency(slice(played, 1000, 15000)), 500, 3);
    t.below("and stops at its end", peak(slice(played, frames(0.45), frames(0.6))), 1e-4);
    g.set_param(kDrums, kKick, kPitch, 12);
    g.hit(kDrums, kKick, 127);
    played = channel(render(frames(0.3), [&](float *l, float *rt, int k) {
        g.render(nullptr, 0, l, rt, uint32_t(k));
    }), 0);
    t.near("an octave up (Hz)", frequency(slice(played, 1000, 8000)), 1000, 6);
    g.set_sample_length(kKick, 0);
    g.set_param(kDrums, kKick, kPitch, 0);
    g.hit(kDrums, kKick, 127);
    played = channel(render(frames(0.3), [&](float *l, float *rt, int k) {
        g.render(nullptr, 0, l, rt, uint32_t(k));
    }), 0);
    t.below("length 0: the drum again (a low kick)", frequency(slice(played, 2000, 12000)), 120);

    // The LOOPER's loops: from where the sound starts, a whole number of beats, the nearest.
    {
        const uint32_t beat = 24000;                          // 120 BPM
        std::vector<float> in(60000, 0.0f), out(kVoiceMaxFrames, 1.0f);
        for (uint32_t i = 6000; i < 60000; i++) in[i] = 0.5f * float(std::sin(2.0 * M_PI * 440.0 * i / 48000.0));
        const uint32_t n = fit_loop(in.data(), 60000, out.data(), kVoiceMaxFrames, beat);
        t.check("a loop of 54000 frames from its start: 2 beats", n == 2 * beat);
        t.above("it starts at once", peak(Buffer(out.begin() + 200, out.begin() + 2000)), 0.3);
        std::vector<float> shortin(30000, 0.0f);
        for (uint32_t i = 0; i < 8000; i++) shortin[i] = 0.5f;
        t.check("shorter than a beat: one beat, the rest silent",
                fit_loop(shortin.data(), 30000, out.data(), kVoiceMaxFrames, beat) == beat && out[20000] == 0.0f);
        std::vector<float> quiet(30000, 0.0f);
        t.check("silence: no loop", fit_loop(quiet.data(), 30000, out.data(), kVoiceMaxFrames, beat) == 0);
    }

    {   // A LOOPER loop kept in time: its silence first kept, shifted as asked, its quiet end cut.
        static float in[48000], out[48000];
        for (int i = 0; i < 48000; i++) in[i] = i >= 1000 && i < 2000 ? 0.5f : 0.0f;
        uint32_t n = keep_in_time(in, 48000, out, 48000, 0);
        t.check("in time: the silence before the sound kept", n > 2000 && n < 4000 && out[500] == 0.0f && out[1500] > 0.8f);
        n = keep_in_time(in, 48000, out, 48000, 300);
        t.check("in time: late, silence put first", out[1250] == 0.0f && out[1400] > 0.8f);
        n = keep_in_time(in, 48000, out, 48000, -500);
        t.check("in time: early, the start cut", out[400] == 0.0f && out[600] > 0.8f);
        (void)n;
    }
    return t.finish();
}
