#include "stems.hpp"

#include <new>

#include "loops.h"
#include "storage.hpp"

namespace easydaw {

namespace {
char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; }
bool digit(char c) { return c >= '0' && c <= '9'; }
void copy_text(char *out, const char *from) {
    uint32_t n = 0;
    for (; from[n] && n + 1 < kStemText; n++) out[n] = from[n];
    out[n] = 0;
}
bool same_text(const char *a, const char *b) {
    while (*a && upper(*a) == upper(*b)) a++, b++;
    return upper(*a) == upper(*b);
}
// By name, a number inside as a number: 2-BASS before 10-KEYS.
bool before(const char *a, const char *b) {
    while (*a && *b) {
        if (digit(*a) && digit(*b)) {
            uint32_t x = 0, y = 0;
            while (digit(*a)) x = x * 10 + uint32_t(*a++ - '0');
            while (digit(*b)) y = y * 10 + uint32_t(*b++ - '0');
            if (x != y) return x < y;
        } else {
            if (upper(*a) != upper(*b)) return upper(*a) < upper(*b);
            a++, b++;
        }
    }
    return !*a && *b;
}
bool is_wav(const char *name) {
    uint32_t n = 0;
    while (name[n]) n++;
    return n > 4 && n < kStemText && name[0] != '.' && same_text(name + n - 4, ".WAV");   // (.: what a Mac leaves beside each file)
}
// The track of a bounce whose file that is, -1: another file.
int track_of(const BounceInfo &info, const char *name) {
    for (int t = 0; t < kTrackCount; t++) {
        if (!(info.tracks >> t & 1u)) continue;
        const char *a = info.names[t], *b = name;
        while (*a && upper(*a) == upper(*b)) a++, b++;
        if (!*a && same_text(b, ".WAV")) return t;
    }
    return -1;
}
uint32_t common(uint32_t a, uint32_t b) { while (b) { const uint32_t c = a % b; a = b, b = c; } return a; }
uint32_t at_48k(uint32_t frames, uint32_t rate) { return uint32_t(uint64_t(frames) * 48000u / rate); }
}  // namespace

bool stem_source(const uint8_t *head, uint32_t got, uint32_t file_bytes, const BounceInfo *info, const char *name, StemSource &out) {
    enaga::wav::Format format;
    out = StemSource();
    if (!enaga::wav::parse(head, got, format) || format.channels > 32 || format.data_offset >= file_bytes) return false;
    if (format.rate < 8000 || format.rate > 192000) return false;
    const uint32_t left = file_bytes - format.data_offset, all = format.data_bytes && format.data_bytes < left ? format.data_bytes : left;
    out.offset = format.data_offset, out.rate = format.rate;
    out.channels = uint8_t(format.channels), out.format = uint8_t(enaga_pcm_format(format.encoding, format.bits));
    out.mono = format.channels == 1;
    out.frames = all / out.bytes();
    out.round = out.ends = at_48k(out.frames, out.rate);
    if (out.ends < 480) return false;                  // (10 ms: nothing to hear)
    // One of ours, not changed since: its own loudest, where it goes round, its echoes after that.
    const int t = info ? track_of(*info, name) : -1;
    if (t >= 0 && out.rate == 48000 && out.format == ENAGA_PCM_FLOAT && out.channels == 2 && out.frames == info->length) {
        const float *const sides = info->sides[t];
        out.round = info->frames, out.ends = info->ends[t], out.frames = info->ends[t];
        out.peak = info->peaks[t] > 1e-6f ? info->peaks[t] : 1.0f;
        if (sides[0] > 0.0f || sides[1] > 0.0f) out.mono = true, out.side = sides[1] > sides[0] ? 1 : 0, out.l = sides[0], out.r = sides[1];   // (one side kept: the louder)
    }
    return true;
}

// ---- a folder ----

void StemFolder::open(const char *folder) {
    close();
    copy_text(folder_, folder);
    bounced_ = StemTracks::read_info(folder_, info_);
    if (bounced_) tempo_ = info_.tempo;
    for (const char *p = folder_; *p && tempo_ == 0.0f; p++) {   // "... 120BPM", "120 bpm"
        if (!digit(*p) || (p > folder_ && digit(p[-1]))) continue;
        uint32_t v = 0;
        const char *q = p;
        while (digit(*q) && v < 1000) v = v * 10 + uint32_t(*q++ - '0');
        if (*q == ' ' || *q == '_') q++;
        if (upper(q[0]) == 'B' && upper(q[1]) == 'P' && upper(q[2]) == 'M' && v >= 20 && v <= 300) tempo_ = float(v);
    }
    state_ = kListing;
    again_ = true;                                     // (the list of before may still be coming: asked in step())
}

void StemFolder::close() {
    if (busy_) stale_++, busy_ = false;
    file_.close();
    state_ = kNothing, again_ = false;
    folder_[0] = 0;
    for (char (&n)[kStemText] : names_) n[0] = 0;
    info_ = BounceInfo();
    bounced_ = together_ = false;
    mix_[0] = 0;
    count_ = kept_ = at_ = bad_ = 0;
    frames_ = 0, tempo_ = 0.0f;
}

void StemFolder::entry(const enaga::files::Info &e) {
    if (again_ || state_ != kListing || (e.flags & ENAGA_FILE_FOLDER) || !is_wav(e.name)) return;
    char head[6] = {};
    for (int i = 0; i < 5 && e.name[i]; i++) head[i] = e.name[i];
    if (same_text(head, "0-MIX") && (e.name[5] == '.' || e.name[5] == ' ')) { copy_text(mix_, e.name); return; }
    count_++;
    int to = kept_ < kMost ? kept_++ : kMost;
    for (; to > 0 && before(e.name, found_[to - 1]); to--) if (to < kMost) copy_text(found_[to], found_[to - 1]);
    if (to < kMost) copy_text(found_[to], e.name);
}

void StemFolder::listed(int32_t) {
    listing_ = false;
    if (again_ || state_ != kListing) return;
    state_ = kHeads, at_ = 0;
}

void StemFolder::step() {
    if (again_ && !listing_) {
        char path[ENAGA_FILE_PATH_MAX + 1];
        export_file(folder_, "", path, sizeof path);
        uint32_t n = 0;
        while (path[n]) n++;
        if (n && path[n - 1] == '/') path[n - 1] = 0;
        again_ = false;
        listing_ = enaga::files::list<&StemFolder::entry, &StemFolder::listed>(path, this) >= 0;
        if (!listing_) state_ = kThere;
    }
    if (state_ == kHeads && !busy_) next();
}

// The next file's first bytes; once a pad has one, or all were read, the end.
void StemFolder::next() {
    while (at_ < kept_ && pads() < kStemPads) {
        char path[ENAGA_FILE_PATH_MAX + 1];
        export_file(folder_, found_[at_], path, sizeof path);
        if (!buffer_) buffer_ = new (std::nothrow) uint8_t[kHead];
        if (buffer_ && file_.open(path, ENAGA_FILE_READ) >= 0) {
            busy_ = true;
            if (file_.read<&StemFolder::head>(buffer_, kHead, this) >= 0) return;
            busy_ = false;
        }
        file_.close();
        bad_++, at_++;
    }
    settle();
}

void StemFolder::head(int32_t result) {
    if (stale_ > 0) { stale_--; return; }
    if (!busy_) return;
    busy_ = false;
    StemSource source;
    const int32_t size = file_.size();
    if (result > 0 && size > 0 && stem_source(buffer_, uint32_t(result), uint32_t(size), bounced_ ? &info_ : nullptr, found_[at_], source)) {
        // One of a bounce: the pad of its number; the others: the first free one, those numbers left.
        int row = bounced_ && track_of(info_, found_[at_]) >= 0 ? found_[at_][0] - '1' : -1;
        for (int r = 0; r < kStemPads && row < 0; r++) {
            bool taken = names_[r][0] != 0;
            for (int t = 0; t < kTrackCount && bounced_; t++) taken = taken || ((info_.tracks >> t & 1u) && info_.names[t][0] == char('1' + r));
            if (!taken) row = r;
        }
        if (row >= 0 && row < kStemPads) {
            copy_text(names_[row], found_[at_]);
            rounds_[row] = source.round;
            if (source.round > frames_) frames_ = source.round;
        }
    } else bad_++;
    file_.close();
    at_++;
}

void StemFolder::settle() {
    if (stale_ == 0) { delete[] buffer_; buffer_ = nullptr; }   // (Enaga's until its answer)
    int n = 0;
    bool same = true;
    for (int r = 0; r < kStemPads; r++) if (names_[r][0]) n++, same = same && frames_ - rounds_[r] < 480;
    together_ = same && (bounced_ || n > 1);
    state_ = kThere;
}

void StemFolder::refer(StemRef &ref, float song_tempo) const {
    ref.magic = kStemMagic;
    for (int r = 0; r < kStemPads; r++) {
        if (!names_[r][0]) continue;
        StemRef::Pad &p = ref.pads[r];
        copy_text(p.folder, folder_), copy_text(p.name, names_[r]);
        p.tempo = tempo_ > 0.0f ? tempo_ : together_ ? song_tempo : 0.0f;
        p.follows = together_ ? 1 : 0;
    }
}

// ---- the pads ----

bool StemTracks::read_info(const char *folder, BounceInfo &info) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    export_file(folder, "LOOPER.BIN", path, sizeof path);
    if (enaga::files::read_all(path, &info, sizeof info) != int32_t(sizeof info)) { info = BounceInfo(); return false; }
    for (char (&n)[16] : info.names) n[15] = 0;
    bool ok = info.magic == kBounceMagic && info.version == kBounceVersion && info.frames > 0 && info.length >= info.frames && info.bars > 0 &&
              info.tempo >= 20.0f && info.tempo <= 300.0f;
    for (int t = 0; t < kTrackCount && ok; t++) if (info.tracks >> t & 1u) ok = info.ends[t] >= info.frames && info.ends[t] <= info.length;
    if (!ok) info = BounceInfo();
    return ok;
}

void StemTracks::lay(Groove &g, const StemFolder &folder, float tempo) {
    const BounceInfo &info = folder.info();
    uint32_t song = 0;                                 // its bars, if it is one
    if (folder.bounced()) {
        for (int p = 0; p < kMasterAll; p++) g.set_master(p, info.masters[p]);
        g.set_volume(info.volume), g.set_swing(info.swing);
        song = info.bars;
    } else if (folder.together()) song = uint32_t(float(folder.frames()) * tempo * (1.0f / (240.0f * 48000.0f)) + 0.5f);
    // As many bars as go a whole number of times into it (3 blocks of 2 bars: 2), its notes' step then falls on its end.
    int bars = kBars;
    while (song > 0 && song % uint32_t(bars)) bars--;
    g.set_length(kVoice3, bars * kSteps);
    for (int r = 0; r < kStemPads; r++) if (folder.name(r)[0]) g.lay_stem(r);
}

uint32_t StemTracks::held() const {
    uint32_t all = 0;
    for (int r = 0; r < kRows; r++) if (more_[r]) all += bytes(r);
    return all;
}

void StemTracks::open(Groove &g, const StemRef &ref) {
    close();
    put(g, ref);
}

void StemTracks::put(Groove &g, const StemRef &ref) {
    g_ = &g;
    for (int r = 0; r < kRows; r++) {
        StemRef::Pad to = ref.pads[r];
        to.folder[kStemText - 1] = to.name[kStemText - 1] = 0;
        StemRef::Pad &p = ref_.pads[r];
        if (state_[r] != kFree && !missing(r) && same_text(p.name, to.name) && same_text(p.folder, to.folder)) continue;
        if (!to.name[0] && !holds(r)) { set_loop(g, r, to.tempo, to.follows != 0); continue; }
        drop(r);
        p = to;
        if (to.name[0]) state_[r] = kAsked, info_of_[0] = 0;
    }
    ref_.magic = kStemMagic;
}

void StemTracks::close() {
    for (int r = 0; r < kRows; r++) {
        stop_reading(r);
        free_pad(r);
        if (g_) g_->set_loop_base(r, 0.0f);
        state_[r] = kFree, leaving_[r] = false;
    }
    ref_ = StemRef();
    info_of_[0] = 0;
    row_ = -1;
}

void StemTracks::stop_reading(int r) {
    if (row_ == r) {
        if (busy_) stale_++, busy_ = false;
        row_ = -1, there_ = used_ = 0;
    }
    files_[r].close();
}

void StemTracks::free_pad(int r) {
    if (g_ && g_->stem(r)) g_->clear_stem(r);
    delete[] more_[r];
    delete bend_[r];
    more_[r] = nullptr, bend_[r] = nullptr;
    ring_[r] = false;
    in_at_[r] = out_at_[r] = skip_[r] = lo_[r] = 0;
    __builtin_memset(wave_[r], 0, sizeof wave_[r]);
}

// Free again: what plays fades first, its memory is given back when nothing reads it any more (step()).
void StemTracks::drop(int r) {
    ref_.pads[r] = StemRef::Pad();
    if (g_) g_->set_loop_base(r, 0.0f);
    if (state_[r] == kFree) return;
    stop_reading(r);
    state_[r] = kFree;
    if (g_ && g_->stem_sounds(r)) {
        g_->leave_stem(r);
        leaving_[r] = true, left_at_[r] = ms_;
    } else if (!leaving_[r]) free_pad(r);
}

void StemTracks::lost(int r, Pad how) {
    drop(r);                                           // (the pad keeps its name: the card, the folder may come back)
    state_[r] = how;
}

void StemTracks::set_follows(int r, bool on, float song_tempo) {
    StemRef::Pad &p = ref_.pads[r];
    if (!holds(r)) return;
    p.follows = on ? 1 : 0;
    if (on && p.tempo <= 0.0f) p.tempo = song_tempo;   // (laid where it fits: from this tempo on)
    if (g_) g_->set_stem_base(r, on ? p.tempo : 0.0f);
}

void StemTracks::set_loop(Groove &g, int r, float tempo, bool follows) {
    g_ = &g;
    ref_.magic = kStemMagic;
    ref_.pads[r] = StemRef::Pad();
    ref_.pads[r].tempo = tempo > 0.0f ? tempo : 0.0f, ref_.pads[r].follows = follows && tempo > 0.0f;
    g.set_loop_base(r, ref_.pads[r].follows ? tempo : 0.0f);
}

int StemTracks::percent() const {
    uint64_t all = 0, done = 0;
    for (int r = 0; r < kRows; r++) {
        if (state_[r] == kAsked || state_[r] == kRead) all += kPadFrames;
        if (state_[r] != kLoading && state_[r] != kPlays) continue;
        const uint32_t n = ring_[r] ? split(r) : sources_[r].ends, at = state_[r] == kPlays || out_at_[r] > n ? n : out_at_[r];
        all += n, done += at;
    }
    return all ? int(done * 100u / all) : 100;
}

void StemTracks::step(uint32_t ms) {
    ms_ = ms;
    if (!g_) return;
    for (int r = 0; r < kRows; r++)
        if (leaving_[r] && (!g_->stem_sounds(r) || ms - left_at_[r] > 300)) leaving_[r] = false, free_pad(r);
    go_on();
}

// What was read is converted, then the next piece asked for at once: the card waits for nobody.
void StemTracks::go_on() {
    if (used_ < there_) slice();
    if (busy_ || used_ < there_) return;
    row_ = -1;
    if (!any()) {
        if (stale_ > 0) return;                        // (Enaga's until its answer)
        delete[] piece_;
        delete[] work_;
        piece_ = nullptr, work_ = nullptr;
        return;
    }
    if (!piece_) piece_ = new (std::nothrow) uint8_t[kPiece];
    if (!work_) work_ = new (std::nothrow) float[4 * kSlice];
    if (!piece_ || !work_) return;
    uint32_t ahead = 0xFFFFFFFFu;
    const int due = next_from_card(&ahead);
    if (due >= 0 && ahead < 8u * 48000u) { read(due); return; }   // (what plays before what loads)
    if (ask_heads()) return;
    for (int r = 0; r < kRows; r++)
        if (state_[r] == kLoading) { read(r); return; }
    if (due >= 0) read(due);
}

// The files' first bytes, all of them, then who goes where. false: nothing to do.
bool StemTracks::ask_heads() {
    bool some = false;
    for (int r = 0; r < kRows; r++) {
        some = some || state_[r] == kRead;
        if (state_[r] != kAsked) continue;
        if (leaving_[r]) return true;                  // (the one before is still fading)
        const StemRef::Pad &p = ref_.pads[r];
        if (!same_text(info_of_, p.folder)) info_there_ = read_info(p.folder, info_), copy_text(info_of_, p.folder);
        char path[ENAGA_FILE_PATH_MAX + 1];
        export_file(p.folder, p.name, path, sizeof path);
        const StemRef::Pad keep = p;
        if (files_[r].open(path, ENAGA_FILE_READ) < 0) { lost(r, kMissing); ref_.pads[r] = keep; return true; }
        row_ = r, head_ = true, busy_ = true;
        if (files_[r].read<&StemTracks::got>(piece_, kPiece, this) < 0) { busy_ = false; lost(r, kMissing); ref_.pads[r] = keep; }
        return true;
    }
    if (some) plan();
    return some;
}

// All of it in memory if it fits, else the longest ones from the card, a ring each; pads still free keep room for one.
void StemTracks::plan() {
    for (;;) {
        uint32_t all = held();
        int longest = -1;
        for (int r = 0; r < kRows; r++) {
            if (r < kStemPads && !holds(r)) all += kRingFrames * 4u;
            if (state_[r] != kRead) continue;
            all += bytes(r);
            if (!ring_[r] && rest(r) > kRingFrames * wide(r) * 2u && (longest < 0 || rest(r) > rest(longest))) longest = r;
        }
        if (all <= most_ || longest < 0) break;
        ring_[longest] = true;
        // Another rate: converting it all along would take the main context's time, a third of it for seven at 44.1 kHz. Kept as
        // it is, the playhead goes at its speed (a cubic between four frames, as when it follows the tempo).
        StemSource &s = sources_[longest];
        if (s.rate != 48000) s.speed = float(s.rate) / 48000.0f, s.rate = 48000, s.round = s.ends = s.frames;
    }
    for (int r = 0; r < kRows; r++) {
        if (state_[r] != kRead) continue;
        const StemSource &s = sources_[r];
        const StemRef::Pad keep = ref_.pads[r];
        const uint32_t need = bytes(r);
        bool ok = held() + need <= most_;
        if (ok && need) more_[r] = new (std::nothrow) int16_t[need / 2], ok = more_[r] != nullptr;
        if (ok && s.rate != 48000) {
            bend_[r] = new (std::nothrow) Bend;
            ok = bend_[r] != nullptr;
            if (ok) enaga_resample_table(bend_[r]->table, s.rate, 48000);
        }
        if (!ok) { lost(r, kNoRoom); ref_.pads[r] = keep; continue; }
        g_->set_loop_length(r, 0);
        go_to(r, 0);
        state_[r] = kLoading;
    }
}

// The next frame read is that one, or just before (at another rate, where both fall together); the ring holds nothing yet.
void StemTracks::go_to(int r, uint32_t frame) {
    const StemSource &s = sources_[r];
    const uint32_t c = common(s.rate, 48000), in = s.rate / c, out = 48000 / c, k = frame / out;
    uint32_t from = k * in, early = 0;
    if (s.rate != 48000) {                             // (what the filter hears before it)
        early = (ENAGA_RESAMPLE_TAPS + in - 1) / in;
        if (early > k) early = k;
        for (enaga_resampler &side : bend_[r]->side) enaga_resampler_init(&side, bend_[r]->table, s.rate, 48000);
    }
    from -= early * in;
    skip_[r] = early * out;
    in_at_[r] = from, out_at_[r] = lo_[r] = k * out;
    if (files_[r].seek(s.offset + from * s.bytes()) < 0) in_at_[r] = s.frames, sources_[r].frames = 0;   // (read() finds it lost)
}

bool StemTracks::read(int r) {
    const StemSource &s = sources_[r];
    const StemRef::Pad keep = ref_.pads[r];
    const uint32_t most = kPiece / s.bytes(), left = s.frames - in_at_[r], n = left < most ? left : most;
    if (n == 0) { lost(r, kMissing); ref_.pads[r] = keep; return false; }
    row_ = r, head_ = false, busy_ = true;
    asked_ = n * s.bytes(), asked_at_ = enaga::ms();
    if (files_[r].read<&StemTracks::got>(piece_, asked_, this) >= 0) return true;
    busy_ = false;
    lost(r, kMissing);
    ref_.pads[r] = keep;
    return false;
}

void StemTracks::got(int32_t result) {
    if (stale_ > 0) { stale_--; return; }
    if (!busy_) return;
    busy_ = false;
    if (enaga::ms() - asked_at_ > longest_ && !head_) longest_ = enaga::ms() - asked_at_;
    const int r = row_;
    const StemRef::Pad keep = ref_.pads[r];
    if (head_) {
        const int32_t size = files_[r].size();
        const bool ok = result > 0 && size > 0 && stem_source(piece_, uint32_t(result), uint32_t(size), info_there_ ? &info_ : nullptr, keep.name, sources_[r]);
        row_ = -1;
        if (ok) state_[r] = kRead;
        else lost(r, result > 0 ? kUnreadable : kMissing), ref_.pads[r] = keep;
        return;
    }
    if (result != int32_t(asked_)) { lost(r, kMissing); ref_.pads[r] = keep; return; }
    there_ = asked_ / sources_[r].bytes(), used_ = 0;
    go_on();
}

// The piece read, to 48 kHz and 16-bit: 3 ms of it at most, the sound's blocks computed between two (or by audio() meanwhile).
void StemTracks::slice() {
    const int r = row_;
    const StemSource &s = sources_[r];
    float *const in[2] = {work_, work_ + kSlice}, *const out[2] = {work_ + 2 * kSlice, work_ + 3 * kSlice};
    const int sides = s.mono ? 1 : 2, sample = enaga_pcm_bytes(s.format);
    const uint32_t from_ms = enaga::ms();
    while (used_ < there_ && enaga::ms() - from_ms < 3) {
        const uint32_t n = there_ - used_ < kSlice ? there_ - used_ : kSlice;
        const uint8_t *const from = piece_ + used_ * s.bytes();
        if (s.format == ENAGA_PCM_FLOAT && s.rate == 48000 && in_at_[r] + n < s.frames) {   // (the export's own: straight there)
            const float *const x = reinterpret_cast<const float *>(from);
            used_ += n, in_at_[r] += n;
            write(r, x + (s.mono ? s.side : 0), x + (s.mono ? s.side : 1), n, s.channels);
            continue;
        }
        for (int k = 0; k < sides; k++) enaga_pcm_to_float(from + (s.mono ? s.side : k) * sample, s.format, s.channels, in[k], int(n));
        used_ += n, in_at_[r] += n;
        const bool last = in_at_[r] >= s.frames;
        if (s.rate == 48000) write(r, in[0], in[sides - 1], n);
        else
            for (uint32_t feed = n, flush = last ? 1 : 0;; flush--) {
                for (int at = 0;;) {
                    int made = 0, took = 0;
                    for (int k = 0; k < sides; k++) made = enaga_resample(&bend_[r]->side[k], in[k] + at, int(feed) - at, out[k], int(kSlice), &took);
                    write(r, out[0], out[sides - 1], uint32_t(made));
                    at += took;
                    if (made < int(kSlice)) break;
                }
                if (!flush) break;
                feed = ENAGA_RESAMPLE_TAPS / 2 + 1;    // (the filter's last half)
                for (int k = 0; k < sides; k++) for (uint32_t i = 0; i < feed; i++) in[k][i] = 0.0f;
            }
        if (last && out_at_[r] < s.ends) {             // (a frame or two short: silence)
            for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < kSlice; i++) out[k][i] = 0.0f;
            skip_[r] = 0;
            while (out_at_[r] < s.ends) write(r, out[0], out[1], kSlice);
        }
    }
    if (state_[r] == kLoading && out_at_[r] >= (ring_[r] ? split(r) : s.ends)) hand_over(r);
    if (state_[r] == kPlays && ring_[r]) g_->stem_window(r, lo_[r], out_at_[r]);
    if (used_ >= there_) {
        there_ = used_ = 0, row_ = -1;
        if (state_[r] == kPlays && !ring_[r]) files_[r].close();
    }
}

void StemTracks::hand_over(int r) {
    const StemSource &s = sources_[r];
    const StemRef::Pad &p = ref_.pads[r];
    Groove::StemSound x;
    x.data = static_cast<int16_t *>(static_cast<void *>(g_->loop_frames(r))), x.more = more_[r];
    x.split = split(r), x.frames = s.round, x.length = s.ends;
    x.l = s.peak * s.l, x.r = s.peak * s.r, x.mono = s.mono;
    x.ring = ring_[r] ? kRingFrames : 0;
    x.speed = s.speed;
    x.base = p.follows ? p.tempo : 0.0f;
    lo_[r] = x.split;
    g_->set_stem(r, x);
    state_[r] = kPlays;
}

// n frames more of it, where they go: the pad's loop, then the rest or the ring.
void StemTracks::write(int r, const float *left, const float *right, uint32_t n, uint32_t by) {
    const StemSource &s = sources_[r];
    const uint32_t skip = skip_[r] < n ? skip_[r] : n, first = split(r), two = wide(r);
    skip_[r] -= skip, left += by * skip, right += by * skip, n -= skip;
    if (n > s.ends - out_at_[r]) n = s.ends - out_at_[r];
    const float k = 32767.0f / s.peak;
    while (n > 0) {
        const uint32_t at = out_at_[r];
        uint32_t most = n;
        int16_t *out;
        if (at < first) out = static_cast<int16_t *>(static_cast<void *>(g_->loop_frames(r))) + two * at, most = first - at < n ? first - at : n;
        else {
            const uint32_t past = at - first, slot = ring_[r] ? past & (kRingFrames - 1) : past;
            out = more_[r] + two * slot;
            if (ring_[r] && kRingFrames - slot < n) most = kRingFrames - slot;
        }
        float loud = 0.0f;
        for (uint32_t side = 0; side < two; side++) {
            const float had = easydaw_shorts(side ? right : left, by, out + side, two, most, k);
            loud = had > loud ? had : loud;
        }
        const int32_t top = int32_t(loud);
        // Its shape on the screen: a piece (20 ms) counts for every column it touches.
        if (at < s.round)
            for (uint32_t c = uint32_t(uint64_t(at) * kWave / s.round), e = uint32_t(uint64_t(at + most - 1) * kWave / s.round); c <= e && c < uint32_t(kWave); c++)
                if (uint32_t(top >> 7) > wave_[r][c]) wave_[r][c] = uint8_t(top >> 7 > 255 ? 255 : top >> 7);
        out_at_[r] += most, left += by * most, right += by * most, n -= most;
    }
}

// Of the pads read from the card, the one with the least ahead of its playhead that has room for a piece; -1: none.
int StemTracks::next_from_card(uint32_t *ahead) {
    int best = -1;
    for (int r = 0; r < kRows; r++) {
        if (state_[r] != kPlays || !ring_[r]) continue;
        const StemSource &s = sources_[r];
        const Groove::StemWant want = g_->stem_want(r);
        const bool tail = want.keep != 0xFFFFFFFFu;
        const uint32_t first = split(r);
        uint32_t floor;
        if (want.at > first) {
            floor = want.keep < want.at ? want.keep : want.at;
            // The playhead elsewhere (it joined the others, or the card fell behind): from a little after it.
            if (!tail && (want.at > out_at_[r] || want.at + 48000u < lo_[r])) {
                if (want.at + 16000u >= s.ends) continue;
                g_->stem_window(r, 0, 0);
                go_to(r, want.at + 16000u);
                g_->stem_window(r, lo_[r], lo_[r]);
            }
            if (floor < lo_[r]) floor = lo_[r];
        } else if (tail) floor = want.keep;
        else {
            floor = first;
            if (lo_[r] != first) {                     // the next round: from the end of what is always there
                g_->stem_window(r, 0, 0);
                go_to(r, first);
                g_->stem_window(r, lo_[r], lo_[r]);
            }
        }
        if (floor > first + 8) floor -= 8;             // (the frame before is heard too, bent)
        const uint32_t hi = out_at_[r], more = at_48k(kPiece / s.bytes(), s.rate) + kSlice;
        if (hi >= s.ends) continue;
        const uint32_t now = hi > want.at ? hi - want.at : 0;
        if (want.at > 0 && now < least_) least_ = now;
        if (hi + more > floor + kRingFrames) continue;
        if (now >= *ahead) continue;
        *ahead = now, best = r;
    }
    if (best >= 0) {                                   // the place of what is about to be read is given up first
        const uint32_t end = out_at_[best] + at_48k(kPiece / sources_[best].bytes(), sources_[best].rate) + kSlice;
        if (end > lo_[best] + kRingFrames) lo_[best] = end - kRingFrames, g_->stem_window(best, lo_[best], out_at_[best]);
    }
    return best;
}

}  // namespace easydaw
