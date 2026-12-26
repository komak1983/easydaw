#include "kits.hpp"

#include <initializer_list>
#include <new>

#include "recorder.hpp"
#include "storage.hpp"

namespace easydaw {

using namespace wav_names;

namespace {
constexpr float kSoftest = 1e-4f;                      // (-80 dB: nothing in that file)
float size_of(float v) { return v < 0.0f ? -v : v; }
}  // namespace

void Kits::path(int folder, const char *file, char *out, uint32_t max) const {
    kits_root(out, max);
    uint32_t n = 0;
    while (out[n]) n++;
    for (const char *part : {folder >= 0 ? folders_[folder].name : "", file}) {
        if (!part[0]) continue;
        if (n + 1 < max) out[n++] = '/';
        while (*part && n + 1 < max) out[n++] = *part++;
    }
    out[n] = 0;
}

void Kits::open() {
    drop();
    char root[ENAGA_FILE_PATH_MAX + 1];
    kits_root(root, sizeof root);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::make_folder(root);                   // (there already: nothing)
    folder_count_ = file_count_ = 0, chosen_ = counting_ = -1, counted_ = 0;
    state_ = kRoot, asked_ = true;
}
void Kits::open(int folder) {
    if (folder < 0 || folder >= folder_count_) return;
    drop();
    file_count_ = head_ = 0, chosen_ = folder;
    state_ = kFolder, asked_ = true;
}
void Kits::close() {
    drop();
    state_ = kNothing, asked_ = false;
    folder_count_ = file_count_ = 0, chosen_ = -1, counted_ = 0;
}
void Kits::drop() {
    if (busy_) stale_++, busy_ = false;
    file_.close();
    load_ = kIdle;
    for (float *&s : sounds_) delete[] s, s = nullptr;
    delete[] wide_;
    wide_ = nullptr;
    full_ = false;
}

bool Kits::list(const char *path) {
    listing_ = enaga::files::list<&Kits::entry, &Kits::listed>(path, this) >= 0;
    return listing_;
}
void Kits::entry(const enaga::files::Info &e) {
    if (asked_) return;                                // (another list is wanted: this one is no longer)
    if (counting_ >= 0) { if (!(e.flags & ENAGA_FILE_FOLDER) && is_wav(e.name)) counted_++; return; }
    uint32_t size = 0;
    while (e.name[size]) size++;
    if (size >= kText) return;
    // In their place, by name; the last ones gone when there are too many.
    if (state_ == kRoot && (e.flags & ENAGA_FILE_FOLDER) && e.name[0] != '.') {
        int to = folder_count_ < kFolders ? folder_count_++ : kFolders;
        for (; to > 0 && before(e.name, folders_[to - 1].name); to--) if (to < kFolders) folders_[to] = folders_[to - 1];
        if (to < kFolders) copy_text(folders_[to].name, e.name), folders_[to].files = -1;
    } else if (state_ == kFolder && !(e.flags & ENAGA_FILE_FOLDER) && is_wav(e.name)) {
        int to = file_count_ < kFiles ? file_count_++ : kFiles;
        for (; to > 0 && before(e.name, files_[to - 1].name); to--) if (to < kFiles) files_[to] = files_[to - 1];
        if (to < kFiles) copy_text(files_[to].name, e.name), files_[to].frames = 0;
    }
}
void Kits::listed(int32_t) {
    listing_ = false;
    if (asked_) { counting_ = -1; return; }
    if (counting_ >= 0) { if (counting_ < folder_count_) folders_[counting_].files = counted_; counting_ = -1; }
    else if (state_ == kRoot) state_ = kThere;
    else if (state_ == kFolder) state_ = kHeads, head_ = 0;
}

void Kits::step() {
    if (listing_ || busy_ || stale_ > 0) return;
    if (state_ == kNothing) { delete[] raw_; raw_ = nullptr, raw_room_ = 0; return; }
    char at[ENAGA_FILE_PATH_MAX + 1];
    if (asked_) {
        asked_ = false;
        path(state_ == kFolder ? chosen_ : -1, "", at, sizeof at);
        if (!list(at)) listed(0);
        return;
    }
    if (load_ != kIdle) {
        if (load_ == kOpen) begin();
        else if (load_ == kTurning) turn();
        return;
    }
    if (state_ == kHeads) { next_head(); return; }
    if (state_ != kThere || chosen_ >= 0) return;
    for (int i = 0; i < folder_count_; i++) {          // the folders known: how many files in each
        if (folders_[i].files >= 0) continue;
        counting_ = i, counted_ = 0;
        path(i, "", at, sizeof at);
        if (!list(at)) folders_[i].files = 0, counting_ = -1;
        return;
    }
}

// The next file's first bytes: its length.
void Kits::next_head() {
    if (raw_room_ < kHead) {
        delete[] raw_;
        raw_ = new (std::nothrow) uint8_t[kHead], raw_room_ = raw_ ? kHead : 0;
    }
    char at[ENAGA_FILE_PATH_MAX + 1];
    for (; head_ < file_count_ && raw_; head_++) {
        path(chosen_, files_[head_].name, at, sizeof at);
        if (file_.open(at, ENAGA_FILE_READ) < 0) continue;
        busy_ = true;
        if (file_.read<&Kits::got>(raw_, kHead, this) >= 0) return;
        busy_ = false;
        file_.close();
    }
    state_ = kThere;
}

void Kits::load(int first, int count) {
    if (state_ != kThere || chosen_ < 0 || first < 0 || count < 1 || count > kRows || first + count > file_count_) return;
    drop();
    load_first_ = first, load_count_ = count, at_ = 0;
    load_ = kOpen;
}
// The next one: its head again, then as much of it as a pad keeps.
void Kits::begin() {
    if (at_ >= load_count_) { load_ = kReady; return; }
    lengths_[at_] = 0, peaks_[at_] = 0.0f;
    char at[ENAGA_FILE_PATH_MAX + 1];
    path(chosen_, files_[load_first_ + at_].name, at, sizeof at);
    if (files_[load_first_ + at_].frames == 0 || !raw_ || file_.open(at, ENAGA_FILE_READ) < 0) { next(); return; }
    format_ = enaga::wav::Format();
    raw_got_ = 0, raw_want_ = 0;
    busy_ = true;
    if (file_.read<&Kits::got>(raw_, kHead, this) < 0) { busy_ = false; next(); return; }
    load_ = kReading;
}
void Kits::next() {
    file_.close();
    delete[] wide_;
    wide_ = nullptr;
    at_++, load_ = kOpen;
}

void Kits::got(int32_t result) {
    if (stale_ > 0) { stale_--; return; }
    if (!busy_) return;
    busy_ = false;
    const int32_t size = file_.size();
    enaga::wav::Format head;
    if (load_ == kIdle || raw_want_ == 0) {            // a head
        const bool good = result > 0 && size > 0 && enaga::wav::parse(raw_, uint32_t(result), head) && head.channels <= 32 && head.rate >= 4000 &&
                          head.rate <= 192000 && head.data_offset < uint32_t(size);
        const uint32_t left = good ? uint32_t(size) - head.data_offset : 0, bytes = head.data_bytes && head.data_bytes < left ? head.data_bytes : left;
        const uint32_t frames = good ? bytes / head.frame_bytes() : 0;
        if (load_ == kIdle) {
            files_[head_++].frames = uint32_t(uint64_t(frames) * 48000u / (good ? head.rate : 48000u));
            file_.close();
            return;
        }
        if (frames == 0) { next(); return; }
        format_ = head;
        const uint32_t most = uint32_t(uint64_t(kRecordMaxFrames + kQuiet) * head.rate / 48000u) + ENAGA_RESAMPLE_TAPS;
        in_all_ = frames < most ? frames : most, more_ = frames > in_all_;
        raw_want_ = in_all_ * head.frame_bytes();
        if (raw_room_ < raw_want_) {
            delete[] raw_;
            raw_ = new (std::nothrow) uint8_t[raw_want_], raw_room_ = raw_ ? raw_want_ : 0;
        }
        if (!raw_ || file_.seek(head.data_offset) < 0) {
            full_ = full_ || !raw_;
            if (!raw_) raw_ = new (std::nothrow) uint8_t[kHead], raw_room_ = raw_ ? kHead : 0;
            if (raw_) next(); else at_ = load_count_, load_ = kOpen;
            return;
        }
    } else {
        if (result <= 0) { next(); return; }
        raw_got_ += uint32_t(result);
    }
    if (raw_got_ < raw_want_) {                        // the rest, piece by piece
        const uint32_t n = raw_want_ - raw_got_ < kPiece ? raw_want_ - raw_got_ : kPiece;
        busy_ = true;
        if (file_.read<&Kits::got>(raw_ + raw_got_, n, this) < 0) busy_ = false, next();
        return;
    }
    file_.close();
    made_room_ = uint32_t(uint64_t(in_all_) * 48000u / format_.rate) + 2;
    wide_ = new (std::nothrow) float[made_room_ + 2 * kSlice];      // (and a slice of each side, after it)
    if (format_.rate != 48000 && table_rate_ != format_.rate) {
        if (!table_) table_ = new (std::nothrow) float[enaga_resample_table_size()];
        if (table_) enaga_resample_table(table_, format_.rate, 48000), table_rate_ = format_.rate;
    }
    if (!wide_ || (format_.rate != 48000 && !table_)) { full_ = true; next(); return; }
    if (format_.rate != 48000) enaga_resampler_init(&bend_, table_, format_.rate, 48000);
    in_ = made_ = 0;
    load_ = kTurning;
}

// A slice of it: its first two channels into one, at 48 kHz.
void Kits::turn() {
    const uint32_t tail = format_.rate == 48000 ? 0 : ENAGA_RESAMPLE_TAPS / 2;   // (the resampler's last ones wait for as many after them)
    const uint32_t wide = format_.frame_bytes(), bytes = format_.bits / 8u;
    const int kind = enaga_pcm_format(format_.encoding, format_.bits);
    for (int k = 0; k < 4 && in_ < in_all_ + tail; k++) {
        float *const one = wide_ + made_room_, *const two = one + kSlice;
        const uint32_t there = in_ < in_all_ ? in_all_ - in_ : 0, n = there ? (there < kSlice ? there : kSlice) : in_all_ + tail - in_;
        if (there) {
            enaga_pcm_to_float(raw_ + in_ * wide, kind, int(format_.channels), one, int(n));
            if (format_.channels > 1) {
                enaga_pcm_to_float(raw_ + in_ * wide + bytes, kind, int(format_.channels), two, int(n));
                for (uint32_t i = 0; i < n; i++) one[i] = 0.5f * (one[i] + two[i]);
            }
        } else for (uint32_t i = 0; i < n; i++) one[i] = 0.0f;
        in_ += n;
        if (format_.rate == 48000) {
            for (uint32_t i = 0; i < n && made_ < made_room_; i++) wide_[made_++] = one[i];
        } else {
            for (int fed = 0; made_ < made_room_;) {
                int took = 0;
                const int made = enaga_resample(&bend_, one + fed, int(n) - fed, wide_ + made_, int(made_room_ - made_), &took);
                made_ += uint32_t(made), fed += took;
                if (made == 0 && took == 0) break;
            }
        }
        breathe_now();
    }
    if (in_ >= in_all_ + tail) settle();
}

// From where it begins (what comes before moves the hit late, and DEBUT is there for more) to where it is over, or the most a
// pad keeps, faded out.
void Kits::settle() {
    float peak = 0.0f;
    for (uint32_t i = 0; i < made_; i++) { const float a = size_of(wide_[i]); peak = a > peak ? a : peak; }
    if (peak < kSoftest) { next(); return; }
    breathe_now();
    uint32_t from = 0, to = made_;
    while (size_of(wide_[from]) < 0.02f * peak) from++;
    from = from > 96 ? from - 48 : 0;                  // (a ms before; 2 ms or less: as it is)
    while (size_of(wide_[to - 1]) < 0.001f * peak) to--;
    to = to + 480 < made_ ? to + 480 : made_;
    const bool ends = !more_ || to < made_;
    uint32_t n = to - from;
    const bool shut = n > kRecordMaxFrames || !ends;
    if (n > kRecordMaxFrames) n = kRecordMaxFrames;
    float *const out = new (std::nothrow) float[n];
    if (!out) { full_ = true; next(); return; }
    breathe_now();
    for (uint32_t i = 0; i < n; i++) out[i] = wide_[from + i];
    for (uint32_t i = 0; i < 48 && i < n && from > 0; i++) out[i] *= float(i) * (1.0f / 48.0f);
    const uint32_t fade = shut ? 2400 : 96;            // (cut: 50 ms)
    for (uint32_t i = 0; i < fade && i < n; i++) out[n - 1 - i] *= float(i) / float(fade);
    sounds_[at_] = out, lengths_[at_] = n, peaks_[at_] = peak;
    next();
}

float Kits::gain() const {
    float most = 0.0f;
    for (int k = 0; k < load_count_; k++) if (sounds_[k] && peaks_[k] > most) most = peaks_[k];
    return most > 0.0f ? 0.9f / most : 1.0f;
}

}  // namespace easydaw
