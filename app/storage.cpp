#include "storage.hpp"

#include <new>

#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "recorder.hpp"
#include "reshape_loops.h"
#include "voice.hpp"

namespace easydaw {

namespace {

constexpr uint32_t kHeader = 44;
int g_slot = 0;

void add(char *out, uint32_t &n, uint32_t max, const char *text) { while (*text && n + 1 < max) out[n++] = *text++; out[n] = 0; }
// "/SONGS/SONG03", "/SONGS/SIMPLE1"
uint32_t song_folder(int which, char *out, uint32_t max) {
    uint32_t n = 0;
    const char *const folder = enaga::files::data_folder();
    add(out, n, max, folder ? folder : ""), add(out, n, max, "/SONGS/");
    if (which < kChains) {
        const char number[3] = {char('0' + (which + 1) / 10), char('0' + (which + 1) % 10), 0};
        add(out, n, max, "SONG"), add(out, n, max, number);
    } else {
        const char number[2] = {char('1' + which - kChains), 0};
        add(out, n, max, "SIMPLE"), add(out, n, max, number);
    }
    return n;
}
// data_folder(), then "/M02" to "/M16" for songs 2 to 16
uint32_t slot_folder(int slot, char *out, uint32_t max) {
    const char *folder = enaga::files::data_folder();
    uint32_t n = 0;
    while (folder && folder[n] && n + 1 < max) { out[n] = folder[n]; n++; }
    if (slot >= kChainFirst) n = song_folder((slot - kChainFirst) / kChainSlots, out, max);
    if (slot > 0 && n + 5 < max) {
        out[n++] = '/';
        const int number = slot_number(slot);
        out[n++] = slot >= kSlots && slot < kChainFirst ? 'J' : 'M';
        out[n++] = char('0' + number / 10);
        out[n++] = char('0' + number % 10);
    }
    out[n] = 0;
    return n;
}

constexpr const char *kSonsFile = "SONS.TXT";
bool is_wav(const char *name) {
    uint32_t n = 0;
    while (name[n]) n++;
    return n > 4 && name[n - 4] == '.' && name[n - 3] == 'W' && name[n - 2] == 'A' && name[n - 1] == 'V';
}
bool shared_wav(int slot, const char *name) { return slot >= kChainFirst && is_wav(name); }
int song_of(int slot) { return (slot - kChainFirst) / kChainSlots; }
// A song's sound: "SONS/VOIX2-3FA2C1D0.WAV" in its folder.
void son_path(int which, const char *name, uint32_t sum, char *out, uint32_t max) {
    uint32_t n = song_folder(which, out, max);
    add(out, n, max, "/SONS/");
    while (*name && *name != '.' && n + 1 < max) out[n++] = *name++;
    char text[] = "-00000000.WAV";
    for (int k = 0; k < 8; k++) text[8 - k] = "0123456789ABCDEF"[sum >> (4 * k) & 15];
    add(out, n, max, text);
}
uint32_t son_of(int slot, const char *name);           // that sound of a copy: the number its file is named by, 0 none

// The song's folder + "/" + name (a song's copy: its WAVs where they are)
void slot_path(int slot, const char *name, char *out, uint32_t max) {
    if (shared_wav(slot, name)) if (const uint32_t sum = son_of(slot, name)) { son_path(song_of(slot), name, sum, out, max); return; }
    uint32_t n = slot_folder(slot, out, max);
    if (n + 1 < max) out[n++] = '/';
    while (*name && n + 1 < max) out[n++] = *name++;
    out[n] = 0;
}
void data_path(const char *name, char *out, uint32_t max) { slot_path(g_slot, name, out, max); }

constexpr const char *kLastSlotFile = "MORCEAU.BIN", *kLastChainFile = "SONGS/DERNIER.BIN";
constexpr const char *kLanguageFile = "LANGUE.BIN";
constexpr const char *kWakingFile = "PUCES.BIN";   // 1: the chips are being woken; left so by a unit that froze; 2: so it was, said, never again
constexpr const char *kBandFile = "AIDE.BIN";   // the help band (F3): 1 on
constexpr const char *kClockFile = "HORLOGE.BIN";   // HORLOGE OUT, IN: a signed byte each, ms
constexpr const char *kTitlesFile = "TITRES.BIN";      // each song's name (MORCEAUX, VALUE pushed): 8 bytes each
constexpr const char *kFavouritesFile = "FAVORIS.BIN";   // each song's icon (MORCEAUX, VALUE): 0 none

// "SON<row + 1>.WAV"
struct SoundName {
    char text[9] = "SON0.WAV";
    explicit SoundName(int row) { text[3] = char('1' + row); }
};

// 16-bit, little-endian, byte by byte
void to_pcm(uint8_t *out, const float *frames, uint32_t count) { easydaw_to_pcm(frames, reinterpret_cast<int16_t *>(out), count); }   // (out: even)

// The file's path with an ending more: ".NEW" while it is written, ".TMP" what Enaga reads when the name is missing.
void ending_path(const char *name, const char *ending, char *out, uint32_t max) {
    data_path(name, out, max);
    uint32_t n = 0;
    while (out[n]) n++;
    while (*ending && n + 1 < max) out[n++] = *ending++;
    out[n] = 0;
}

// What is in a WAV, as one number: its samples four bytes at a time (the last piece alone may be shorter). 0 is never given.
uint32_t sum_more(uint32_t h, const uint8_t *data, uint32_t bytes) {
    for (uint32_t i = 0; i < bytes; i += 4) {
        uint32_t k = 0;
        __builtin_memcpy(&k, data + i, bytes - i < 4 ? bytes - i : 4);
        k *= 0xcc9e2d51u, k = k << 15 | k >> 17, k *= 0x1b873593u;
        h ^= k, h = h << 13 | h >> 19, h = h * 5u + 0xe6546b64u;
    }
    return h;
}
uint32_t sum_end(uint32_t h, uint32_t bytes) {
    h ^= bytes;
    h ^= h >> 16, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u, h ^= h >> 16;
    return h ? h : 1u;
}
uint32_t sum_of(const uint8_t *data, uint32_t bytes) { return sum_end(sum_more(0, data, bytes), bytes); }

// ---- the shelf (storage.hpp) ----
struct alignas(8) Block {                              // a file's bytes, after it; held by as many entries as `users`
    uint32_t bytes, sum;                               // (sum: a song's sound, else 0)
    int32_t users;
    uint32_t heard;                                    // (a voice's or a loop's: its pitches worked out so far; pitch_some)
    uint16_t *pitch;
    uint8_t *data() { return reinterpret_cast<uint8_t *>(this + 1); }
    const uint8_t *data() const { return reinterpret_cast<const uint8_t *>(this + 1); }
};
struct Shelved { Block *block; int16_t slot, next; char name[13]; bool waits; };   // (no block: the song has no such file any more; next: the slot's next one, + 1)
constexpr int kShelfFiles = 2816;                      // (64 copies, each with its files and its sounds)
Shelved g_shelf[kShelfFiles];
int16_t g_shelf_first[kAllSlots] = {}, g_shelf_free = 0;   // (+ 1; 0: none)
int g_shelf_count = 0, g_shelf_waits = 0;
uint32_t g_shelf_bytes = 0;
uint8_t g_shelf_songs[kAllSlots] = {};
bool g_shelf_holds = false;

bool same_text(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
Block *new_block(uint32_t bytes, uint32_t sum) {
    auto *const b = reinterpret_cast<Block *>(new (std::nothrow) uint8_t[sizeof(Block) + bytes]);
    if (b) b->bytes = bytes, b->sum = sum, b->users = 1, b->heard = 0, b->pitch = nullptr, g_shelf_bytes += bytes;
    return b;
}
void drop_block(Block *b) {
    if (!b || --b->users > 0) return;
    g_shelf_bytes -= b->bytes;
    delete[] b->pitch;
    delete[] reinterpret_cast<uint8_t *>(b);
}
Block *held(Block *b) { if (b) b->users++; return b; }
Block *block_with(uint32_t sum, uint32_t bytes) {      // a sound that is there already (bytes 0: whatever its length)
    for (int i = 0; i < g_shelf_count; i++) if (Block *const b = g_shelf[i].block; g_shelf[i].slot >= 0 && b && b->sum == sum && (!bytes || b->bytes == bytes)) return b;
    return nullptr;
}
void set_waits(Shelved &f, bool waits) { g_shelf_waits += int(waits) - int(f.waits), f.waits = waits; }
Shelved *find_shelved(int slot, const char *name) {
    if (slot < 0 || slot >= kAllSlots) return nullptr;
    for (int i = g_shelf_first[slot]; i > 0; i = g_shelf[i - 1].next) if (same_text(g_shelf[i - 1].name, name)) return &g_shelf[i - 1];
    return nullptr;
}
const Shelved *on_shelf(int slot, const char *name) {
    const Shelved *const f = find_shelved(slot, name);
    return f && f->block ? f : nullptr;
}
Shelved *new_shelved(int slot, const char *name, Block *block) {   // (nullptr: too many files; the block is not held then)
    int i = g_shelf_free;
    if (i > 0) g_shelf_free = g_shelf[i - 1].next;
    else if (g_shelf_count < kShelfFiles) i = ++g_shelf_count;
    else return nullptr;
    Shelved &f = g_shelf[i - 1];
    f = Shelved();
    f.block = block, f.slot = int16_t(slot);
    for (int k = 0; name[k] && k + 1 < int(sizeof f.name); k++) f.name[k] = name[k];
    f.next = g_shelf_first[slot], g_shelf_first[slot] = int16_t(i);
    return &f;
}
bool write_slot(int slot, const char *name, const void *data, uint32_t bytes);

// A file changed: on the shelf, if its song is there. false: no room for it.
bool put_on_shelf(int slot, const char *name, const void *data, uint32_t bytes, uint32_t sum, bool waits) {
    Shelved *f = find_shelved(slot, name);
    if (!f && !(f = new_shelved(slot, name, nullptr))) return false;
    Block *to = f->block;
    if (to && to->users == 1 && to->bytes == bytes && to->sum == sum && data != to->data()) __builtin_memcpy(to->data(), data, bytes), to->heard = 0;
    else {
        to = sum && bytes ? held(block_with(sum, bytes)) : nullptr;
        if (!to && bytes) {
            if (!(to = new_block(bytes, sum))) return false;
            __builtin_memcpy(to->data(), data, bytes);
        }
        drop_block(f->block);
        f->block = to;
    }
    set_waits(*f, waits);
    return true;
}

// ---- a copy's list of sounds (SONS.TXT) ----
struct Sons { int slot = -1; uint32_t bytes = 0; char text[1536]; };
Sons g_sons[2];                                        // (the last two read from the card: a copy's own, the one it is made from)
int g_sons_last = 0;
const char *sons_text(int slot, uint32_t *bytes) {
    if (shelved(slot)) {
        const Shelved *const f = on_shelf(slot, kSonsFile);
        *bytes = f ? f->block->bytes : 0;
        return f ? reinterpret_cast<const char *>(f->block->data()) : "";
    }
    for (Sons &s : g_sons) if (s.slot == slot) { *bytes = s.bytes; return s.text; }
    Sons &s = g_sons[g_sons_last ^= 1];
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, kSonsFile, path, sizeof path);
    const int32_t got = enaga::files::read_all(path, s.text, sizeof s.text);
    s.slot = slot, s.bytes = got > 0 && got <= int32_t(sizeof s.text) ? uint32_t(got) : 0;
    *bytes = s.bytes;
    return s.text;
}
void forget_sons(int slot) { for (Sons &s : g_sons) if (s.slot == slot || slot < 0) s.slot = -1; }
// A line of the list from `at` on: where the next one starts. sum: its file's number (0: not a line of ours); own: it is that sound's.
uint32_t sons_line(const char *text, uint32_t bytes, uint32_t at, const char *name, uint32_t *sum, bool *own) {
    uint32_t n = 0, end = at;
    while (end < bytes && text[end] != '\n') end++;
    while (name && name[n] && at + n < end && text[at + n] == name[n]) n++;
    *own = name && !name[n] && at + n < end && text[at + n] == '=';
    *sum = 0;
    uint32_t dash = at;
    while (dash < end && text[dash] != '-') dash++;
    if (dash + 9 <= end) for (uint32_t k = dash + 1; k < dash + 9; k++) {
        const char c = text[k];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) { *sum = 0; break; }
        *sum = *sum << 4 | uint32_t(v);
    }
    return end + 1;
}
uint32_t son_of(int slot, const char *name) {
    uint32_t bytes = 0, sum = 0;
    const char *const text = sons_text(slot, &bytes);
    for (uint32_t at = 0; at < bytes;) {
        bool own;
        at = sons_line(text, bytes, at, name, &sum, &own);
        if (own) return sum;
    }
    return 0;
}
bool set_son(int slot, const char *name, uint32_t sum) {   // (0: it has no such sound any more)
    if (son_of(slot, name) == sum) return true;
    static char made[sizeof(Sons::text)];
    uint32_t bytes = 0, n = 0;
    const char *const text = sons_text(slot, &bytes);
    for (uint32_t at = 0; at < bytes;) {
        uint32_t was;
        bool own;
        const uint32_t from = at;
        at = sons_line(text, bytes, at, name, &was, &own);
        if (!own && was) for (uint32_t k = from; k < at && k < bytes && n < sizeof made; k++) made[n++] = text[k];
    }
    if (sum) {
        char path[ENAGA_FILE_PATH_MAX + 1];
        son_path(song_of(slot), name, sum, path, sizeof path);
        uint32_t file = 0;
        for (uint32_t k = 0; path[k]; k++) if (path[k] == '/') file = k + 1;
        const auto put = [&](const char *part) { while (*part && n < sizeof made) made[n++] = *part++; };
        put(name), put("="), put(path + file), put("\r\n");
        if (n >= sizeof made) return false;            // (never: 38 sounds)
    }
    const bool done = save_slot_bytes(slot, kSonsFile, made, n);
    forget_sons(slot);
    return done;
}

}  // namespace

bool shelved(int slot) { return slot >= 0 && slot < kAllSlots && g_shelf_songs[slot]; }
uint32_t shelf_bytes() { return g_shelf_bytes; }
void unshelve(int slot) {
    if (slot < 0 || slot >= kAllSlots) return;
    for (int i = g_shelf_first[slot]; i > 0;) {
        Shelved &f = g_shelf[i - 1];
        const int next = f.next;
        set_waits(f, false), drop_block(f.block);
        f = Shelved(), f.slot = -1, f.next = g_shelf_free, g_shelf_free = int16_t(i);
        i = next;
    }
    g_shelf_first[slot] = 0, g_shelf_songs[slot] = 0;
}
void clear_shelf() { for (int i = 0; i < kAllSlots; i++) unshelve(i); }
bool shelve_file(int slot, const char *name) {
    if (slot < 0 || slot >= kAllSlots) return false;
    if (find_shelved(slot, name)) return true;
    uint32_t sum = 0;
    if (shared_wav(slot, name)) {
        if (!(sum = son_of(slot, name))) return true;  // (not on its list: no look at the card)
        if (Block *const b = block_with(sum, 0)) {
            if (!new_shelved(slot, name, b)) return false;
            b->users++;
            return true;
        }
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    enaga::files::Info info;
    if (enaga::files::info(path, info) < 0 || info.size == 0) return true;
    Block *const b = new_block(info.size, sum);
    if (!b) return false;
    if (enaga::files::read_all(path, b->data(), info.size) != int32_t(info.size) || !new_shelved(slot, name, b)) { drop_block(b); return false; }
    return true;
}
void SongReader::begin(int slot, const char *const *names, int count) {
    end();
    unshelve(slot);
    slot_ = slot, names_ = names, count_ = count < kMost ? count : kMost;
    now_ = 0, at_ = all_ = done_ = 0, asked_ = seen_ = full_ = lost_ = false;
    for (int i = 0; i < kMost; i++) state_[i] = kNone, size_[i] = sum_[i] = 0, cut_[i] = false;
}
void SongReader::end() {
    if (busy_) return;                                 // (never: step() said true first)
    file_.close();
    drop_block(static_cast<Block *>(block_));
    block_ = nullptr;
    if (slot_ >= 0) unshelve(slot_);
    slot_ = -1;
}
int SongReader::percent() const { return all_ ? int(uint64_t(done_ + at_) * 100u / all_) : 0; }
void SongReader::path(int i, char *out, uint32_t max) const {
    slot_path(slot_, names_[i], out, max);
    if (!cut_[i]) return;
    uint32_t n = 0;
    while (out[n]) n++;
    for (const char *t = ".TMP"; n + 1 < max; n++) { out[n] = *t; if (!*t++) return; }
    out[n] = 0;
}
// What the song's folder holds, in one go: far quicker than asking for each of its files, most of which it doesn't have.
void SongReader::entry(const enaga::files::Info &e) {
    if (e.size == 0) return;
    for (int i = 0; i < count_; i++) {
        const char *a = e.name, *b = names_[i];
        while (*b && (*a == *b || (*a >= 'a' && *a <= 'z' && *a - 32 == *b))) a++, b++;
        if (*b) continue;
        const bool cut = a[0] == '.' && (a[1] | 32) == 't' && (a[2] | 32) == 'm' && (a[3] | 32) == 'p' && a[4] == 0;
        if ((*a && !cut) || (cut && state_[i] == kWaits)) continue;   // (another name; or the file itself is there too)
        all_ += e.size - size_[i];
        size_[i] = e.size, cut_[i] = cut, state_[i] = kWaits;
        return;
    }
}
void SongReader::listed(int32_t result) {
    busy_ = false, seen_ = true;
    lost_ = result < 0 && result != ENAGA_FILE_NOT_FOUND;   // (no folder yet: a new song)
}
// A song's copy: its sounds are in the song's SONS folder, by its list.
bool SongReader::find_sounds() {
    if (slot_ < kChainFirst) return true;
    if (!shelve_file(slot_, kSonsFile)) return false;
    char text[ENAGA_FILE_PATH_MAX + 1];
    for (int i = 0; i < count_; i++) {
        if (!shared_wav(slot_, names_[i])) continue;
        all_ -= size_[i], size_[i] = 0, cut_[i] = false, state_[i] = kNone;   // (whatever its folder holds by that name)
        sum_[i] = son_of(slot_, names_[i]);
        if (!sum_[i]) continue;
        if (const Block *const b = block_with(sum_[i], 0)) size_[i] = b->bytes;
        else {
            path(i, text, sizeof text);
            enaga::files::Info info;
            const int32_t r = enaga::files::info(text, info);
            if (r < 0 || info.size == 0) { state_[i] = r == ENAGA_FILE_NOT_FOUND ? kNone : kBad; continue; }
            size_[i] = info.size;
        }
        all_ += size_[i], state_[i] = kWaits;
    }
    return true;
}
void SongReader::got(int32_t result) { result_ = result, busy_ = false; }
void SongReader::close(State now) {                    // the file read, or lost
    file_.close();
    Block *const b = static_cast<Block *>(block_);
    if (now != kThere) drop_block(b);
    else if (!new_shelved(slot_, names_[now_], b)) drop_block(b), full_ = true;
    block_ = nullptr;
    done_ += size_[now_], at_ = 0;
    state_[now_] = now;
}
bool SongReader::step() {
    if (busy_) return false;
    char text[ENAGA_FILE_PATH_MAX + 5];
    if (!asked_) {
        asked_ = busy_ = true;
        slot_folder(slot_, text, sizeof text);
        if (const int32_t r = enaga::files::list<&SongReader::entry, &SongReader::listed>(text, this); r < 0) listed(r);
        return false;
    }
    if (lost_) return true;
    if (seen_) {
        seen_ = false;
        if (!find_sounds()) { unshelve(slot_); full_ = true; return true; }
    }
    if (now_ < count_ && state_[now_] == kReading) {
        if (result_ <= 0) close(kBad);
        else if ((at_ += uint32_t(result_)) >= size_[now_]) close(kThere);
    }
    for (const uint32_t from = enaga::ms(); enaga::ms() - from < kStepMs;) {
        if (full_) { unshelve(slot_); return true; }
        while (now_ < count_ && state_[now_] != kWaits && state_[now_] != kReading) now_++;
        if (now_ == count_) {
            g_shelf_songs[slot_] = 1;
            return true;
        }
        if (state_[now_] == kWaits) {
            if (Block *const b = sum_[now_] ? block_with(sum_[now_], 0) : nullptr) { block_ = held(b); close(kThere); continue; }   // (another copy has brought it)
            block_ = new_block(size_[now_], sum_[now_]);
            if (!block_) { full_ = true; continue; }
            path(now_, text, sizeof text);
            if (size_[now_] <= kSmall) {
                close(enaga::files::read_all(text, static_cast<Block *>(block_)->data(), size_[now_]) == int32_t(size_[now_]) ? kThere : kBad);
                continue;
            }
            state_[now_] = kReading;
            if (file_.open(text, ENAGA_FILE_READ) < 0) { close(kBad); continue; }
        }
        const uint32_t left = size_[now_] - at_;
        busy_ = true;
        if (file_.read<&SongReader::got>(static_cast<Block *>(block_)->data() + at_, left < kPiece ? left : kPiece, this) < 0) { busy_ = false; close(kBad); continue; }
        return false;
    }
    return false;
}
void shelve_done(int slot) { if (slot >= 0 && slot < kAllSlots) g_shelf_songs[slot] = 1; }
void shelf_holds(bool on) { g_shelf_holds = on; }
bool shelf_held() { return g_shelf_holds; }
bool shelf_waits() { return g_shelf_waits > 0; }
// In that order, over all of them: the sounds, the lists that name them, the rest, and each copy's music last. Cut short, a copy is the old one or not there yet.
bool shelf_write() {
    for (int turn = 0; turn < 4 && g_shelf_waits > 0; turn++) {
        for (int i = 0; i < g_shelf_count; i++) {
            Shelved &f = g_shelf[i];
            if (!f.waits || turn < (f.block && f.block->sum ? 0 : same_text(f.name, kSonsFile) ? 1 : same_text(f.name, "MUSIQUE.BIN") ? 3 : 2)) continue;
            if (shared_wav(f.slot, f.name) && !f.block) { set_waits(f, false); continue; }   // (off the list: that is all)
            if (!write_slot(f.slot, f.name, f.block ? f.block->data() : nullptr, f.block ? f.block->bytes : 0)) return false;
            set_waits(f, false);
            return true;
        }
    }
    return true;
}

bool copy_slot(int from, int to, const char *const *names, int count, uint8_t *scratch, uint32_t max) {
    if (from == to || to < kChainFirst || to >= kAllSlots) return false;
    unshelve(to), forget_sons(to);
    if (!shelved(from)) {                              // (from the card: the sounds stay where they are, only a copy of the same song comes here)
        if (from < kChainFirst || song_of(from) != song_of(to)) return false;
        for (int k = -1; k < count; k++) {
            const char *const name = k < 0 ? kSonsFile : names[k];
            if (is_wav(name)) continue;
            const uint32_t got = read_slot_file(from, name, scratch, max);
            if (!write_slot(to, name, scratch, got)) return false;
        }
        return true;
    }
    for (int i = g_shelf_first[from]; i > 0; i = g_shelf[i - 1].next) {
        const Shelved f = g_shelf[i - 1];
        if (!f.block) continue;
        Block *b = f.block;
        if (is_wav(f.name) && !b->sum) {               // (from one of the 64: its sound may be there already)
            const uint32_t sum = sum_of(b->data(), b->bytes);
            if (Block *const same = block_with(sum, b->bytes)) b = same; else b->sum = sum;
        }
        Shelved *const n = new_shelved(to, f.name, b);
        if (!n) { unshelve(to); return false; }
        b->users++, set_waits(*n, true);
    }
    // (what it has not: nothing of a copy that had this folder before)
    for (int k = -1; k < count; k++) {
        const char *const name = k < 0 ? kSonsFile : names[k];
        if (is_wav(name) || find_shelved(to, name)) continue;
        Shelved *const n = new_shelved(to, name, nullptr);
        if (!n) { unshelve(to); return false; }
        set_waits(*n, true);
    }
    g_shelf_songs[to] = 1;
    const bool held_now = g_shelf_holds;
    g_shelf_holds = true;
    bool done = true;
    for (int i = g_shelf_first[to]; i > 0 && done; i = g_shelf[i - 1].next) if (const Shelved &f = g_shelf[i - 1]; is_wav(f.name) && f.block) done = set_son(to, f.name, f.block->sum);
    g_shelf_holds = held_now;
    if (!done) unshelve(to);
    return done;
}

namespace {
// A small file of the data folder, all or nothing: zeros when it isn't there or isn't whole. false: there may be one, the card refused it.
bool load_whole(const char *name, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, name, path, sizeof path);
    const int32_t got = enaga::files::read_all(path, data, bytes);
    if (got == int32_t(bytes)) return true;
    __builtin_memset(data, 0, bytes);
    return got >= 0 || got == ENAGA_FILE_NOT_FOUND || got == ENAGA_FILE_TOO_BIG;
}
void (*g_before)(void *) = nullptr;
void *g_before_app = nullptr;
void about_to_write() { if (g_before) g_before(g_before_app); }

void chain_path(int which, const char *name, char *out, uint32_t max) {
    uint32_t n = song_folder(which, out, max);
    add(out, n, max, "/"), add(out, n, max, name);
}
void make_chain_folder(int which) {                    // SONGS, then SONG01...
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "SONGS", path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::make_folder(path);
    if (which < 0) return;
    song_folder(which, path, sizeof path);
    enaga::files::make_folder(path);
}
bool write_son(int slot, const char *name, const void *data, uint32_t bytes, uint32_t sum) {   // the WAV alone, not its list
    char path[ENAGA_FILE_PATH_MAX + 1];
    son_path(song_of(slot), name, sum, path, sizeof path);
    enaga::files::Info info;
    if (enaga::files::info(path, info) >= 0 && info.size == bytes) return true;   // (there already)
    char folder[ENAGA_FILE_PATH_MAX + 1];
    make_chain_folder(song_of(slot));
    chain_path(song_of(slot), "SONS", folder, sizeof folder);
    enaga::files::make_folder(folder);
    return enaga::files::save(path, data, bytes) >= 0;
}

// ---- the sounds no copy plays any more ----
struct Tidy {
    static constexpr int kMost = 256;                  // (more: at the next time)
    struct File { char name[28]; bool used; };
    File *files = nullptr;
    int which = -1, count = 0, at = 0, part = 0;
    bool listing = false, stale = false;
    void entry(const enaga::files::Info &e) {
        uint32_t n = 0, sum;
        bool own;
        while (e.name[n]) n++;
        if (stale || (e.flags & ENAGA_FILE_FOLDER) || n >= sizeof(File::name) || count >= kMost) return;
        sons_line(e.name, n, 0, nullptr, &sum, &own);
        if (!sum || n < 5 || !is_wav(e.name)) return;  // (not one of ours: left alone)
        File &f = files[count++];
        f.used = false;
        __builtin_memcpy(f.name, e.name, n + 1);
    }
    void listed(int32_t result) { listing = false; if (stale || result < 0) stop(); }
    void stop() { stale = listing; if (listing) return; delete[] files; files = nullptr, which = -1; }
    void use(const char *text, uint32_t bytes) {
        for (uint32_t p = 0; p < bytes;) {
            uint32_t sum, name = p;
            bool own;
            p = sons_line(text, bytes, p, nullptr, &sum, &own);
            while (name < p && text[name] != '=') name++;
            for (int i = 0; i < count; i++) {
                uint32_t n = 0;
                while (files[i].name[n] && name + 1 + n < p && text[name + 1 + n] == files[i].name[n]) n++;
                if (!files[i].name[n]) files[i].used = true;
            }
        }
    }
};
Tidy g_tidy;
}  // namespace

void before_write(void (*f)(void *), void *app) { g_before = f, g_before_app = app; }
void tidy_sons(int which) {
    if (g_tidy.which >= 0 || g_tidy.listing || which < 0 || which >= kAllChains) return;
    Tidy &t = g_tidy;
    if (!(t.files = new (std::nothrow) Tidy::File[Tidy::kMost])) return;
    t.which = which, t.count = t.at = t.part = 0, t.stale = false;
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, "SONS", path, sizeof path);
    t.listing = true;
    if (enaga::files::list<&Tidy::entry, &Tidy::listed>(path, &t) < 0) t.listing = false, t.stop();
}
void tidy_stop() { if (g_tidy.which >= 0) g_tidy.stop(); }
bool tidy_some() {
    Tidy &t = g_tidy;
    if (t.which < 0) return true;
    if (t.listing) return false;
    char path[ENAGA_FILE_PATH_MAX + 1];
    if (t.part == 0) {                                 // what each copy plays, on the card and on the shelf
        const int slot = kChainFirst + t.which * kChainSlots + t.at;
        if (const Shelved *const f = on_shelf(slot, kSonsFile)) t.use(reinterpret_cast<const char *>(f->block->data()), f->block->bytes);
        uint32_t n = slot_folder(slot, path, sizeof path);
        add(path, n, sizeof path, "/"), add(path, n, sizeof path, kSonsFile);
        enaga::files::Info info;
        const int32_t there = enaga::files::info(path, info);
        if (there < 0 && there != ENAGA_FILE_NOT_FOUND) { t.stop(); return true; }
        if (there >= 0 && info.size) {
            static char text[sizeof(Sons::text)];
            if (info.size > sizeof text || enaga::files::read_all(path, text, sizeof text) != int32_t(info.size)) { t.stop(); return true; }
            t.use(text, info.size);
        }
        if (++t.at == kChainSlots) t.at = 0, t.part = 1;
        return false;
    }
    while (t.at < t.count && t.files[t.at].used) t.at++;
    if (t.at >= t.count) { t.stop(); return true; }
    uint32_t n = song_folder(t.which, path, sizeof path);
    add(path, n, sizeof path, "/SONS/"), add(path, n, sizeof path, t.files[t.at++].name);
    enaga::files::remove(path);
    return false;
}

bool save_chain(int which, const void *data, uint32_t bytes) { return save_chain_file(which, "SONG.BIN", data, bytes); }
bool load_chain(int which, void *data, uint32_t bytes) { return load_chain_file(which, "SONG.BIN", data, bytes) == int32_t(bytes); }
bool save_chain_file(int which, const char *name, const void *data, uint32_t bytes) {
    if (which < 0 || which >= kAllChains) return true;
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, name, path, sizeof path);
    if (bytes == 0) { enaga::files::remove(path); return true; }
    make_chain_folder(which);
    return enaga::files::save(path, data, bytes) >= 0;
}
int32_t load_chain_file(int which, const char *name, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, name, path, sizeof path);
    return which >= 0 && which < kAllChains ? enaga::files::read_all(path, data, bytes) : -1;
}
void data_folder_path(char *out, uint32_t max) { slot_folder(0, out, max); }
void songs_folder_path(char *out, uint32_t max) { slot_path(0, "SONGS", out, max); }
int32_t open_slot_file(int slot, const char *name, enaga::files::File &file) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    return file.open(path, ENAGA_FILE_READ);
}
int32_t load_chain_later(int which, const char *name, void *data, uint32_t bytes, enaga_file_done_t done, void *user) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, name, path, sizeof path);
    return enaga::files::load(path, data, bytes, done, user);
}
bool chain_there(int which) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, "SONG.BIN", path, sizeof path);
    enaga::files::Info info;
    return enaga::files::info(path, info) >= 0;
}
bool save_chain_names(const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "SONGS/NOMS.BIN", path, sizeof path);
    make_chain_folder(-1);
    return enaga::files::save(path, data, bytes) >= 0;
}
bool load_chain_names(void *data, uint32_t bytes) { return load_whole("SONGS/NOMS.BIN", data, bytes); }

void set_slot(int slot) { g_slot = slot < 0 ? 0 : slot >= kAllSlots ? kSlots - 1 : slot; }
int slot() { return g_slot; }

bool slot_has_song(int slot, const char *song_file) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, song_file, path, sizeof path);
    enaga::files::Info info;
    return enaga::files::info(path, info) >= 0;
}

void forget_slot(int slot, const char *const *names, int count) {
    unshelve(slot);
    char path[ENAGA_FILE_PATH_MAX + 1];
    if (slot >= kChainFirst) {                         // (a copy: its files; its sounds may be another's: tidy_sons)
        for (int i = 0; i < count; i++) if (!is_wav(names[i])) slot_path(slot, names[i], path, sizeof path), enaga::files::remove(path);
        slot_path(slot, kSonsFile, path, sizeof path);
        enaga::files::remove(path);
        forget_sons(slot);
        return;
    }
    for (int i = 0; i < count; i++) {
        slot_path(slot, names[i], path, sizeof path);
        enaga::files::remove(path);
    }
    for (int row = 0; row < 8; row++) {
        slot_path(slot, SoundName(row).text, path, sizeof path);
        enaga::files::remove(path);
    }
}

bool copy_slot_file(int from, int to, const char *name, uint8_t *scratch, uint32_t max) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(from, name, path, sizeof path);
    const int32_t got = enaga::files::read_all(path, scratch, max);
    if (got <= 0 || uint32_t(got) >= max) {            // none (or too big to be ours): none there either
        write_slot(to, name, nullptr, 0);
        return false;
    }
    return save_slot_bytes(to, name, scratch, uint32_t(got));
}

bool save_slot_bytes(int slot, const char *name, const void *data, uint32_t bytes) {
    const bool son = shared_wav(slot, name), shelf = shelved(slot);
    const uint32_t sum = son && bytes ? sum_of(static_cast<const uint8_t *>(data), bytes) : 0;
    if (!shelf || !g_shelf_holds) { if (!(son ? !bytes || write_son(slot, name, data, bytes, sum) : write_slot(slot, name, data, bytes))) return false; }
    if (shelf && !put_on_shelf(slot, name, data, bytes, sum, g_shelf_holds)) {
        if (g_shelf_holds) return false;
        unshelve(slot);                                // (no memory: read from the card again)
    }
    return !son || set_son(slot, name, sum);
}
namespace {
// Onto the card. (A copy's WAV: its list goes with it, but from the shelf, where it is a file as the others.)
bool write_slot(int slot, const char *name, const void *data, uint32_t bytes) {
    if (shared_wav(slot, name)) {
        const uint32_t sum = bytes ? sum_of(static_cast<const uint8_t *>(data), bytes) : 0;
        if (bytes && !write_son(slot, name, data, bytes, sum)) return false;
        return shelved(slot) || set_son(slot, name, sum);
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    if (same_text(name, kSonsFile)) forget_sons(slot);
    if (bytes == 0) {
        enaga::files::remove(path);
        return true;
    }
    enaga::files::make_folder(enaga::files::data_folder());
    if (slot > 0) {
        char folder[ENAGA_FILE_PATH_MAX + 1];
        if (slot >= kChainFirst) make_chain_folder(song_of(slot));
        slot_folder(slot, folder, sizeof folder);
        enaga::files::make_folder(folder);
    }
    return enaga::files::save(path, data, bytes) >= 0;
}
}  // namespace

bool read_slot_bytes(int slot, const char *name, void *data, uint32_t bytes) {
    if (shelved(slot)) {
        const Shelved *const kept = on_shelf(slot, name);
        if (kept && kept->block->bytes == bytes) __builtin_memcpy(data, kept->block->data(), bytes);
        return kept && kept->block->bytes == bytes;
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

uint32_t read_slot_file(int slot, const char *name, void *data, uint32_t max) {
    if (shelved(slot)) {
        const Shelved *const kept = on_shelf(slot, name);
        if (!kept || kept->block->bytes > max) return 0;
        __builtin_memcpy(data, kept->block->data(), kept->block->bytes);
        return kept->block->bytes;
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    const int32_t got = enaga::files::read_all(path, data, max);
    return got > 0 ? uint32_t(got) : 0;
}

void export_root(char *out, uint32_t max) {
    uint32_t n = slot_folder(0, out, max);
    for (const char *sub = "/EXPORT"; *sub && n + 1 < max; sub++) out[n++] = *sub;
    out[n] = 0;
}
void kits_root(char *out, uint32_t max) {
    uint32_t n = slot_folder(0, out, max);
    for (const char *sub = "/KITS"; *sub && n + 1 < max; sub++) out[n++] = *sub;
    out[n] = 0;
}
void export_file(const char *folder, const char *name, char *out, uint32_t max) {
    export_root(out, max);
    uint32_t n = 0;
    while (out[n]) n++;
    for (int k = 0; k < 2; k++) {
        const char *part = k ? name : folder;
        if (n + 1 < max) out[n++] = '/';
        while (*part && n + 1 < max) out[n++] = *part++;
    }
    out[n] = 0;
}
bool export_folder(int slot, const char *title, int tempo, char *out, uint32_t max, char *shown, uint32_t shown_max) {
    char base[ENAGA_FILE_PATH_MAX + 1];
    uint32_t n = slot_folder(0, base, sizeof base);
    const char *sub = "/EXPORT";
    for (int i = 0; sub[i] && n + 1 < sizeof base; i++) base[n++] = sub[i];
    base[n] = 0;
    for (int k = 1; k < 100; k++) {
        char name[20] = "/M00_00 000BPM";
        const int number = slot_number(slot), song = slot >= kChainFirst ? song_of(slot) % kChains + 1 : 0;
        name[2] = char('0' + number / 10);
        name[3] = char('0' + number % 10);
        name[5] = char('0' + k / 10);
        name[6] = char('0' + k % 10);
        name[8] = char('0' + tempo / 100 % 10);
        name[9] = char('0' + tempo / 10 % 10);
        name[10] = char('0' + tempo % 10);
        uint32_t m = 0;
        for (; m < n && m + 1 < max; m++) out[m] = base[m];
        for (int i = 0; name[i] && m + 1 < max; i++) {
            if (i == 1 && song && m + 4 < max) out[m++] = 'S', out[m++] = char('0' + song / 10), out[m++] = char('0' + song % 10);   // S03M05_01: a song's own
            if (i == 8 && title) {                     // M04_01 DEPART 120BPM (simon: the song's name, its number before it)
                for (int c = 0; title[c] && m + 2 < max; c++) out[m++] = title[c];
                out[m++] = ' ';
            }
            if (i == 8 && name[i] == '0') continue;    // (97BPM)
            out[m++] = name[i];
        }
        out[m] = 0;
        enaga::files::Info info;
        if (enaga::files::info(out, info) >= 0) continue;   // taken
        if (enaga::files::make_folder(out) < 0) return false;
        // shown: from the data folder's own name on (EASYDAW/EXPORT/M01_01 120BPM)
        const char *data = enaga::files::data_folder();
        uint32_t from = 0;
        for (uint32_t i = 0; data && data[i]; i++)
            if (data[i] == '/' && data[i + 1]) from = i + 1;
        uint32_t j = 0;
        for (uint32_t i = 0; out[from + i] && j + 1 < shown_max; i++) shown[j++] = out[from + i];
        shown[j] = 0;
        return true;
    }
    return false;
}

const char *sound_file_name(int row) {
    static char names[8][9];
    for (int i = 0; i < 9; i++) names[row][i] = SoundName(row).text[i];
    return names[row];
}

void live_folder(char *out, uint32_t max) {
    uint32_t n = slot_folder(0, out, max);
    const char *sub = "/LIVE";
    for (int i = 0; sub[i] && n + 1 < max; i++) out[n++] = sub[i];
    out[n] = 0;
}

void live_file(const char *name, char *out, uint32_t max) {
    live_folder(out, max);
    uint32_t n = 0;
    while (out[n]) n++;
    if (n + 1 < max) out[n++] = '/';
    while (*name && n + 1 < max) out[n++] = *name++;
    out[n] = 0;
}

bool live_new(char *out, uint32_t max, char *shown, uint32_t shown_max) {
    enaga::files::make_folder(enaga::files::data_folder());
    char folder[ENAGA_FILE_PATH_MAX + 1];
    live_folder(folder, sizeof folder);
    enaga::files::make_folder(folder);
    for (int k = 1; k < 1000; k++) {
        char name[9] = "R000.WAV";
        name[1] = char('0' + k / 100);
        name[2] = char('0' + k / 10 % 10);
        name[3] = char('0' + k % 10);
        live_file(name, out, max);
        enaga::files::Info info;
        if (enaga::files::info(out, info) >= 0) continue;   // taken
        uint32_t j = 0;
        const char *tail = "EASYDAW/LIVE/";
        for (int i = 0; tail[i] && j + 1 < shown_max; i++) shown[j++] = tail[i];
        for (int i = 0; name[i] && j + 1 < shown_max; i++) shown[j++] = name[i];
        shown[j] = 0;
        return true;
    }
    return false;
}

bool live_names_load(void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    live_file("NOMS.BIN", path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

bool live_names_save(const void *data, uint32_t bytes) {
    char folder[ENAGA_FILE_PATH_MAX + 1], path[ENAGA_FILE_PATH_MAX + 1];
    enaga::files::make_folder(enaga::files::data_folder());
    live_folder(folder, sizeof folder);
    enaga::files::make_folder(folder);
    live_file("NOMS.BIN", path, sizeof path);
    return enaga::files::save(path, data, bytes) >= 0;
}

// The recordings' icons (F4's second page, VALUE): as NOMS.BIN, beside it.
bool live_icons_load(void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    live_file("ICONES.BIN", path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

bool live_icons_save(const void *data, uint32_t bytes) {
    char folder[ENAGA_FILE_PATH_MAX + 1], path[ENAGA_FILE_PATH_MAX + 1];
    enaga::files::make_folder(enaga::files::data_folder());
    live_folder(folder, sizeof folder);
    enaga::files::make_folder(folder);
    live_file("ICONES.BIN", path, sizeof path);
    return enaga::files::save(path, data, bytes) >= 0;
}

void save_last_slot(int slot) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    enaga::files::make_folder(enaga::files::data_folder());
    slot_path(0, kLastChainFile, path, sizeof path);
    if (slot >= kChainFirst) {
        const uint8_t own[2] = {uint8_t(song_of(slot)), uint8_t((slot - kChainFirst) % kChainSlots)};
        make_chain_folder(-1);
        enaga::files::save(path, own, 2);
        return;
    }
    enaga::files::remove(path);
    slot_path(0, kLastSlotFile, path, sizeof path);
    const uint8_t b = uint8_t(slot);
    enaga::files::save(path, &b, 1);
}

void save_simple(bool on, int song, const uint8_t *icons) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "JEU.BIN", path, sizeof path);
    uint8_t b[2 + kSimpleSlots] = {uint8_t(on), uint8_t(song)};
    for (int i = 0; i < kSimpleSlots; i++) b[2 + i] = icons[i];
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, b, sizeof b);
}
int load_simple(bool *on, uint8_t *icons) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "JEU.BIN", path, sizeof path);
    uint8_t b[2 + kSimpleSlots] = {};
    const int32_t got = enaga::files::read_all(path, b, sizeof b);
    if (got < 2) b[0] = b[1] = 0;
    for (int i = 0; icons && i < kSimpleSlots; i++) icons[i] = b[2 + i];   // (a shorter file: 16 songs, or before the icons; the rest 0)
    if (on) *on = b[0] == 1;
    return b[1] < kSimpleSlots ? b[1] : 0;
}

int load_last_slot() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kLastChainFile, path, sizeof path);
    uint8_t own[2] = {};
    if (enaga::files::read_all(path, own, 2) == 2) {
        if (own[0] < kAllChains && own[1] < kChainSlots) return kChainFirst + own[0] * kChainSlots + own[1];
    }
    slot_path(0, kLastSlotFile, path, sizeof path);
    uint8_t b = 0;
    if (enaga::files::read_all(path, &b, 1) != 1) return -1;   // never kept: the app's first time on this card
    return b < kSlots ? b : 0;
}

void save_waking(int on) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kWakingFile, path, sizeof path);
    const uint8_t b = uint8_t(on);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, &b, 1);
}
int load_waking() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kWakingFile, path, sizeof path);
    uint8_t b = 0;
    if (enaga::files::read_all(path, &b, 1) != 1) return -1;
    return b <= 2 ? b : 0;
}
void save_language(int language) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kLanguageFile, path, sizeof path);
    const uint8_t b = uint8_t(language);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, &b, 1);
}

int load_language() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kLanguageFile, path, sizeof path);
    uint8_t b = 0;
    if (enaga::files::read_all(path, &b, 1) != 1) return -1;
    return b == 1 ? 1 : 0;
}

void save_band(bool on) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kBandFile, path, sizeof path);
    const uint8_t b = on ? 1 : 0;
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, &b, 1);
}

bool load_band() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kBandFile, path, sizeof path);
    uint8_t b = 0;
    return enaga::files::read_all(path, &b, 1) != 1 || b != 0;   // (never chosen: on, for a first evening)
}

void save_clock_ms(const int *ms) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kClockFile, path, sizeof path);
    const int8_t b[2] = {int8_t(ms[0]), int8_t(ms[1])};
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, b, sizeof b);
}

void load_clock_ms(int *ms, int most) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kClockFile, path, sizeof path);
    int8_t b[2] = {};
    if (enaga::files::read_all(path, b, sizeof b) != int32_t(sizeof b)) b[0] = b[1] = 0;
    for (int k = 0; k < 2; k++) ms[k] = b[k] < -most || b[k] > most ? 0 : b[k];
}

bool load_titles(void *data, uint32_t bytes) { return load_whole(kTitlesFile, data, bytes); }

void save_titles(const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kTitlesFile, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, data, bytes);
}

void save_favourites(const uint8_t *icons) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kFavouritesFile, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, icons, kSlots);
}

bool load_favourites(uint8_t *icons) { return load_whole(kFavouritesFile, icons, kSlots); }

uint32_t sound_file_bytes() { return kHeader + 2u * kLoopMaxFrames; }   // (the longest: a LOOPER loop)

bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch) {
    return save_wav(SoundName(row).text, frames, count, scratch);
}
uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch) {
    return load_wav(SoundName(row).text, out, max, scratch);
}
void forget_sound(int row) { forget_wav(SoundName(row).text); }

bool save_wav(const char *name, const float *frames, uint32_t count, uint8_t *scratch) {
    if (count > kLoopMaxFrames) count = kLoopMaxFrames;   // (6 s before: a longer loop came back cut)
    enaga::wav::Format format;
    format.channels = 1;
    format.bits = 16;
    enaga::wav::header(scratch, format, 2u * count);
    to_pcm(scratch + kHeader, frames, count);
    return save_bytes(name, scratch, kHeader + 2u * count);
}

uint32_t wav_bytes(uint32_t count) { return kHeader + 2u * count; }
void wav_part(uint8_t *out, const float *frames, uint32_t count, uint32_t from, uint32_t n) {
    if (from == 0) {
        enaga::wav::Format format;
        format.channels = 1;
        format.bits = 16;
        enaga::wav::header(out, format, 2u * count);
    }
    to_pcm(out + kHeader + 2u * from, frames + from, n);
}

// A voice's or a loop's frames on the shelf (nullptr: none, or not a WAV as ours).
static const int16_t *shelved_pcm(const Block &b, uint32_t *count) {
    enaga::wav::Format format;
    if (b.bytes <= kHeader || !enaga::wav::parse(b.data(), b.bytes, format) || format.encoding != enaga::wav::pcm || format.bits != 16 || format.channels != 1) return nullptr;
    *count = (b.bytes - format.data_offset) / 2u;
    if (format.data_bytes && format.data_bytes / 2u < *count) *count = format.data_bytes / 2u;
    const uint8_t *const data = b.data() + format.data_offset;
    return (uintptr_t(data) & 1u) == 0 ? reinterpret_cast<const int16_t *>(data) : nullptr;
}
static bool pitched(const char *name) { return (name[0] == 'V' && name[1] == 'O') || (name[0] == 'B' && name[1] == 'O'); }   // VOIX, BOUCLE
bool pitch_some(int slot, uint32_t places) {
    if (!shelved(slot)) return true;
    constexpr uint32_t kSome = 8, kLook = 4 * 400;     // (at once; how far ahead of its place find_pitch looks: less than that)
    static float x[kSome * kPitchHop + kLook];
    for (int i = g_shelf_first[slot]; i > 0; i = g_shelf[i - 1].next) {
        if (!g_shelf[i - 1].block || !pitched(g_shelf[i - 1].name)) continue;
        Block &b = *g_shelf[i - 1].block;
        uint32_t count = 0;
        const int16_t *const pcm = shelved_pcm(b, &count);
        if (!pcm || count < 2 || count > kLoopMaxFrames) continue;
        const uint32_t all = count / kPitchHop + 1;
        if (!b.pitch && !(b.pitch = new (std::nothrow) uint16_t[all])) continue;   // (worked out as it is opened)
        while (b.heard < all) {
            if (places == 0) return false;
            const uint32_t n = all - b.heard < kSome ? all - b.heard : kSome, some = n < places ? n : places, at = b.heard * kPitchHop, left = at < count ? count - at : 0;
            easydaw_from_pcm(pcm + at, x, left < some * kPitchHop + kLook ? left : some * kPitchHop + kLook);
            find_pitch(x, left, b.pitch + b.heard, some);
            b.heard += some, places -= some;
        }
    }
    return true;
}
const uint16_t *known_pitch(const char *name, uint32_t frames) {
    const Shelved *const kept = shelved(g_slot) ? on_shelf(g_slot, name) : nullptr;
    uint32_t count = 0;
    return kept && kept->block->pitch && shelved_pcm(*kept->block, &count) && count == frames && kept->block->heard == frames / kPitchHop + 1 ? kept->block->pitch : nullptr;
}

uint32_t load_wav(const char *name, float *out, uint32_t max, uint8_t *scratch) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    const Shelved *const kept = shelved(g_slot) ? on_shelf(g_slot, name) : nullptr;
    if (shelved(g_slot) && !kept) return 0;
    const int32_t got = kept ? int32_t(kept->block->bytes) : enaga::files::read_all(path, scratch, sound_file_bytes());
    if (kept) scratch = const_cast<uint8_t *>(kept->block->data());                    // (read where it is)
    if (got <= int32_t(kHeader)) return 0;
    enaga::wav::Format format;
    if (!enaga::wav::parse(scratch, uint32_t(got), format)) return 0;
    if (format.encoding != enaga::wav::pcm || format.bits != 16 || format.channels != 1) return 0;
    uint32_t count = (uint32_t(got) - format.data_offset) / 2u;
    if (format.data_bytes && format.data_bytes / 2u < count) count = format.data_bytes / 2u;
    if (count > max) count = max;
    const uint8_t *data = scratch + format.data_offset;
    if ((uintptr_t(data) & 1u) == 0) easydaw_from_pcm(reinterpret_cast<const int16_t *>(data), out, count);
    else for (uint32_t i = 0; i < count; i++) {        // (never from ours: a chunk of an odd length before it)
        const int16_t v = int16_t(uint16_t(data[2 * i]) | uint16_t(uint16_t(data[2 * i + 1]) << 8));
        out[i] = float(v) * (1.0f / 32768.0f);
    }
    return count;
}

bool save_debug(const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "DEBUG.TXT", path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    static bool kept = false;                          // the first since the app opened: the journals of the two times before go on as DEBUG1, DEBUG2
    if (!kept) {
        kept = true;
        char one[ENAGA_FILE_PATH_MAX + 1], two[ENAGA_FILE_PATH_MAX + 1];
        slot_path(0, "DEBUG1.TXT", one, sizeof one);
        slot_path(0, "DEBUG2.TXT", two, sizeof two);
        enaga::files::remove(two);                     // (rename never replaces; one missing: nothing to move)
        enaga::files::rename(one, two);
        enaga::files::rename(path, one);
    }
    return enaga::files::save(path, data, bytes) >= 0;
}

bool save_bytes(const char *name, const void *data, uint32_t bytes) { about_to_write(); return save_slot_bytes(g_slot, name, data, bytes); }

// (slow memory to slow memory: a song's blocks in one go would hold the sound)
void copy_resting(void *to, const void *from, uint32_t bytes) {
    constexpr uint32_t kPieceBytes = 32768;
    for (uint32_t at = 0; at < bytes; at += kPieceBytes) {
        if (at) breathe_now();
        __builtin_memcpy(static_cast<uint8_t *>(to) + at, static_cast<const uint8_t *>(from) + at, bytes - at < kPieceBytes ? bytes - at : kPieceBytes);
    }
}

bool load_bytes(const char *name, void *data, uint32_t bytes) {
    if (shelved(g_slot)) {
        const Shelved *const kept = on_shelf(g_slot, name);
        if (!kept || kept->block->bytes != bytes) return false;
        copy_resting(data, kept->block->data(), bytes);
        return true;
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

void forget_wav(const char *name) {
    about_to_write();
    if (shelved(g_slot) || shared_wav(g_slot, name)) { save_slot_bytes(g_slot, name, nullptr, 0); return; }
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    enaga::files::remove(path);
}

bool SoundKeeper::init() {
    piece_ = new uint8_t[kPiece];
    return piece_ != nullptr;
}

void SoundKeeper::mark(const char *name, const float *frames, uint32_t count) {
    failed_ = false;
    int i = 0;
    for (; i < count_; i++) {
        int k = 0;
        while (name[k] && entries_[i].name[k] == name[k]) k++;
        if (name[k] == entries_[i].name[k]) break;
    }
    if (i == kMost) return;                            // (never: there are 38 names)
    if (i == count_) count_++;
    else if (i == 0) let_go();                         // being written: from its start again
    Entry &e = entries_[i];
    int k = 0;
    for (; name[k] && k + 1 < int(sizeof e.name); k++) e.name[k] = name[k];
    e.name[k] = 0;
    e.frames = frames, e.count = count > kLoopMaxFrames ? kLoopMaxFrames : count;
    e.mark = ++marks_;
}

// The file under way closed where it is and taken away.
void SoundKeeper::let_go() {
    if (!file_.is_open()) return;
    if (busy_) cancelled_++;                           // (its answer comes now or later: not the next piece's)
    busy_ = false;
    file_.close();
    char path[ENAGA_FILE_PATH_MAX + 1];
    new_path(path, sizeof path);
    enaga::files::remove(path);
}

void SoundKeeper::drop_first() {
    for (int i = 1; i < count_; i++) entries_[i - 1] = entries_[i];
    count_--;
}

void SoundKeeper::fail() {
    let_go();
    failed_ = fresh_ = true;
}

void SoundKeeper::forget() {
    if (count_ > 0) let_go();
    count_ = 0;
    failed_ = fresh_ = false;
}

void SoundKeeper::written(int32_t result) {
    if (cancelled_ > 0 && result == ENAGA_FILE_CANCELLED) { cancelled_--; return; }
    busy_ = false;
    if (result != int32_t(asked_)) fail();
}

// Where it is written first. A song's copy: in the song's SONS folder, its name known only at the end.
void SoundKeeper::new_path(char *out, uint32_t max) {
    if (g_slot >= kChainFirst) chain_path(song_of(g_slot), "SONS/PRISE.NEW", out, max); else ending_path(entries_[0].name, ".NEW", out, max);
}

bool SoundKeeper::open_first() {
    about_to_write();
    char path[ENAGA_FILE_PATH_MAX + 1];
    new_path(path, sizeof path);                       // (Enaga makes the folders it needs)
    at_ = sum_ = 0;
    return file_.open(path, ENAGA_FILE_WRITE) >= 0;
}

// Written whole: NAME.NEW becomes NAME.TMP, NAME goes, NAME.TMP becomes NAME (Enaga reads NAME.TMP while NAME is missing).
bool SoundKeeper::put_in_place() {
    char made[ENAGA_FILE_PATH_MAX + 1], spare[ENAGA_FILE_PATH_MAX + 1], path[ENAGA_FILE_PATH_MAX + 1];
    new_path(made, sizeof made);
    if (g_slot >= kChainFirst) {
        const uint32_t sum = sum_end(sum_, kHeader + 2u * entries_[0].count);
        son_path(song_of(g_slot), entries_[0].name, sum, path, sizeof path);
        if (file_.close() < 0) return false;
        enaga::files::Info info;
        if (enaga::files::info(path, info) >= 0) enaga::files::remove(made);   // (that very sound is there)
        else if (enaga::files::rename(made, path) < 0) return false;
        return set_son(g_slot, entries_[0].name, sum);
    }
    ending_path(entries_[0].name, ".TMP", spare, sizeof spare);
    data_path(entries_[0].name, path, sizeof path);
    if (file_.close() < 0) return false;
    enaga::files::remove(spare);
    if (enaga::files::rename(made, spare) < 0) return false;
    enaga::files::remove(path);
    return enaga::files::rename(spare, path) >= 0;
}

void SoundKeeper::step(bool may) {
    if (!may || busy_ || failed_ || count_ == 0) return;
    const Entry &e = entries_[0];
    if (e.count == 0) {
        forget_wav(e.name);
        drop_first();
        return;
    }
    if (!file_.is_open()) {
        if (!open_first()) fail();
        return;
    }
    if (at_ >= e.count) {
        if (put_in_place()) drop_first(); else fail();
        return;
    }
    uint32_t n = 0;
    if (at_ == 0) {
        enaga::wav::Format format;
        format.channels = 1;
        format.bits = 16;
        enaga::wav::header(piece_, format, 2u * e.count);
        n = kHeader;
    }
    uint32_t frames = (kPiece - n) / 2u;
    if (frames > e.count - at_) frames = e.count - at_;
    to_pcm(piece_ + n, e.frames + at_, frames);
    asked_ = n + 2u * frames;
    if (g_slot >= kChainFirst) sum_ = sum_more(sum_, piece_, asked_);
    at_ += frames;
    busy_ = true;
    if (file_.write<&SoundKeeper::written>(piece_, asked_, this) < 0) { busy_ = false; fail(); }
}

void SoundKeeper::all(uint8_t *scratch, uint32_t limit_ms) {
    if (count_ > 0) let_go();
    const uint32_t from = enaga::ms();
    while (count_ > 0 && enaga::ms() - from < limit_ms) {
        const Entry &e = entries_[0];
        if (e.count == 0) forget_wav(e.name);
        else if (!save_wav(e.name, e.frames, e.count, scratch)) { failed_ = true; return; }
        drop_first();
    }
}

}  // namespace easydaw
