#include "stems.hpp"

#include <new>

#include <enaga/wav.hpp>

#include "storage.hpp"

namespace easydaw {

bool StemTracks::read_info(const char *folder, BounceInfo &info) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    export_file(folder, "LOOPER.BIN", path, sizeof path);
    if (enaga::files::read_all(path, &info, sizeof info) != int32_t(sizeof info)) return false;
    for (char (&n)[16] : info.names) n[15] = 0;
    return info.magic == kBounceMagic && info.version == kBounceVersion && info.frames > 0 && info.length >= info.frames &&
           [&]() { for (int t = 0; t < kTrackCount; t++) if ((info.tracks >> t & 1u) && (info.ends[t] < info.frames || info.ends[t] > info.length)) return false; return true; }() &&
           info.length <= Bounce::kMostFrames + Bounce::kTailMost && info.bars > 0;
}

uint32_t StemTracks::bytes_of(const BounceInfo &info, uint32_t rows) {
    uint64_t all = 0;
    for (int r = 0; r < kRows; r++) {
        const int t = track_of(info, r);
        if (!(rows >> r & 1u) || t < 0) continue;
        const uint64_t need = uint64_t(info.ends[t]) * (mono(info, t) ? 2u : 4u);
        all += need > kPadBytes ? need - kPadBytes : 0;
    }
    return all > 0xFFFFFFFFu ? 0xFFFFFFFFu : uint32_t(all);
}

void StemTracks::lay(Groove &g, const BounceInfo &info) {
    for (int p = 0; p < kMasterAll; p++) g.set_master(p, info.masters[p]);
    g.set_volume(info.volume), g.set_swing(info.swing);
    // As many bars as go a whole number of times into the song (3 blocks of 2 bars: 2), its notes' step then falls on its end.
    int bars = kBars;
    while (info.bars % uint32_t(bars)) bars--;
    g.set_length(kVoice3, bars * kSteps);
    for (int r = 0; r < kRows; r++) if (track_of(info, r) >= 0) g.set_step(kVoice3, r, 0, true);
}

bool StemTracks::open(Groove &g, const char *folder, uint32_t rows) {
    g_ = &g;
    close();
    if (!rows || !folder[0]) return false;
    ref_.magic = kStemMagic, ref_.rows = rows & 0xFFu;
    uint32_t n = 0;
    for (; folder[n] && n + 1 < sizeof ref_.folder; n++) ref_.folder[n] = folder[n];
    ref_.folder[n] = 0;
    if (!read_info(ref_.folder, info_)) { info_ = BounceInfo(); state_ = kMissing; return false; }   // (its folder deleted: the pads stay, the card may come back)
    const uint32_t there = rows_of(info_) & ref_.rows;
    if (bytes_of(info_, there) > kMostBytes) { state_ = kTooLong; return false; }
    if (!piece_) piece_ = new (std::nothrow) uint8_t[kPiece];
    bool ok = piece_ != nullptr;
    for (int r = 0; r < kRows && ok; r++) {
        if (!(there >> r & 1u)) continue;
        const int t = track_of(info_, r);
        const uint32_t ends = info_.ends[t], first = split(t);
        g.set_loop_length(r, 0);
        if (ends > first) more_[r] = new (std::nothrow) int16_t[(ends - first) * (mono(info_, t) ? 1u : 2u)], ok = more_[r] != nullptr;
        all_ += ends;
    }
    if (!ok) {
        for (int16_t *&d : more_) { delete[] d; d = nullptr; }
        all_ = 0;
        state_ = kTooLong;
        return false;
    }
    there_ = there;
    state_ = kLoading;
    row_ = -1;
    return true;
}

void StemTracks::close() {
    if (busy_) stale_++, busy_ = false;
    file_.close();
    for (int r = 0; r < kRows; r++) {
        if (g_ && (there_ >> r & 1u)) g_->clear_stem(r);
        delete[] more_[r];
        more_[r] = nullptr;
    }
    __builtin_memset(wave_, 0, sizeof wave_);
    ref_ = StemRef(), info_ = BounceInfo();
    all_ = done_ = there_ = 0, row_ = -1;
    state_ = kNone;
}

void StemTracks::drop(int row) {
    if (!holds(row)) return;
    if (row_ == row) {
        if (busy_) stale_++, busy_ = false;
        file_.close();
        done_ -= at_, row_ = row - 1;
        all_ -= info_.ends[track_of(info_, row)];
    }
    ref_.rows &= ~(1u << row);
    there_ &= ~(1u << row);
    if (g_) g_->clear_stem(row);
    delete[] more_[row];
    more_[row] = nullptr;
    if (!ref_.rows) close();
}

// The next pad's file, its header read.
bool StemTracks::open_next() {
    int r = row_ + 1;
    while (r < kRows && !(there_ >> r & 1u)) r++;
    if (r == kRows) { row_ = -1; state_ = kReady; return false; }
    row_ = r, at_ = 0;
    char name[24], path[ENAGA_FILE_PATH_MAX + 1];
    const char *const from = info_.names[track_of(info_, r)], *const ext = ".WAV";
    uint32_t n = 0;
    for (; from[n]; n++) name[n] = from[n];
    for (int i = 0; i < 5; i++) name[n + uint32_t(i)] = ext[i];
    export_file(ref_.folder, name, path, sizeof path);
    // (as bounced: 44 bytes of header, 32-bit float pairs; a file changed since is another length)
    if (file_.open(path, ENAGA_FILE_READ) < 0 || file_.size() != int32_t(44 + 8 * info_.length) || file_.seek(44) < 0) { fail(); return false; }
    return true;
}

void StemTracks::fail() {
    if (busy_) stale_++, busy_ = false;
    file_.close();
    state_ = kMissing;
}

void StemTracks::step() {
    if (state_ != kLoading || busy_) return;
    if (!file_.is_open() && !open_next()) return;
    const uint32_t left = (info_.ends[track_of(info_, row_)] - at_) * 8;
    asked_ = left < kPiece ? left : kPiece;
    busy_ = true;
    if (file_.read<&StemTracks::got>(piece_, asked_, this) < 0) { busy_ = false; fail(); }
}

void StemTracks::got(int32_t result) {
    if (stale_ > 0 && result == ENAGA_FILE_CANCELLED) { stale_--; return; }
    if (!busy_) return;
    busy_ = false;
    if (result != int32_t(asked_)) { fail(); return; }
    const uint32_t n = asked_ / 8;
    const int t = track_of(info_, row_);
    const bool one = mono(info_, t);
    const float peak = info_.peaks[t] > 1e-6f ? info_.peaks[t] : 1.0f, k = 32767.0f / peak;
    const float *const in = reinterpret_cast<const float *>(piece_);
    int16_t *const loop = static_cast<int16_t *>(static_cast<void *>(g_->loop_frames(row_)));
    const uint32_t first = split(t), wide = one ? 1 : 2, side = info_.sides[t][1] > info_.sides[t][0] ? 1 : 0;   // (one side kept: the louder)
    int32_t top = 0;
    for (uint32_t from = 0; from < n;) {               // (the pad's loop, then the rest)
        const uint32_t at = at_ + from, most = at < first && first - at < n - from ? first - at : n - from;
        int16_t *const out = at < first ? loop + wide * at : more_[row_] + wide * (at - first);
        const float *const x = in + 2 * from + (one ? side : 0);
        for (uint32_t i = 0; i < wide * most; i++) {
            const float y = x[one ? 2 * i : i] * k;
            const int32_t v = int32_t(y + (y < 0.0f ? -0.5f : 0.5f)), a = v < 0 ? -v : v;
            out[i] = int16_t(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
            top = a > top ? a : top;
        }
        from += most;
    }
    // Its shape on the screen: a piece (0.17 s) counts for every column it touches.
    if (at_ < info_.frames)
        for (uint32_t c = uint32_t(uint64_t(at_) * kWave / info_.frames), e = uint32_t(uint64_t(at_ + n - 1) * kWave / info_.frames); c <= e && c < uint32_t(kWave); c++)
            if (uint32_t(top >> 7) > wave_[row_][c]) wave_[row_][c] = uint8_t(top >> 7 > 255 ? 255 : top >> 7);
    at_ += n, done_ += n;
    if (at_ < info_.ends[t]) return;
    file_.close();
    g_->set_stem(row_, loop, more_[row_], first, info_.frames, info_.ends[t], peak * (one ? info_.sides[t][0] : 1.0f), peak * (one ? info_.sides[t][1] : 1.0f), one);
}

}  // namespace easydaw
