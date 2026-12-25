#include "storage.hpp"

#include <new>

#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "recorder.hpp"
#include "reshape_loops.h"

namespace easydaw {

namespace {

constexpr uint32_t kHeader = 44;
int g_slot = 0;

// data_folder(), then "/M02" to "/M16" for songs 2 to 16
uint32_t slot_folder(int slot, char *out, uint32_t max) {
    const char *folder = enaga::files::data_folder();
    uint32_t n = 0;
    while (folder && folder[n] && n + 1 < max) { out[n] = folder[n]; n++; }
    if (slot >= kChainFirst && n + 9 < max) {          // a song's own: "/S03" first
        const int song = (slot - kChainFirst) / kBankSlots + 1;
        out[n++] = '/', out[n++] = 'S', out[n++] = char('0' + song / 10), out[n++] = char('0' + song % 10);
    }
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

// The song's folder + "/" + name
void slot_path(int slot, const char *name, char *out, uint32_t max) {
    uint32_t n = slot_folder(slot, out, max);
    if (n + 1 < max) out[n++] = '/';
    while (*name && n + 1 < max) out[n++] = *name++;
    out[n] = 0;
}
void data_path(const char *name, char *out, uint32_t max) { slot_path(g_slot, name, out, max); }

constexpr int kKeptFirst = 80;   // DERNIER.BIN counts the mode song's morceaux from there, however many MODE SIMPLE has (16 once)
constexpr const char *kLastSlotFile = "MORCEAU.BIN", *kLastChainFile = "DERNIER.BIN";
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

// ---- the shelf (storage.hpp) ----
struct Shelved { int16_t slot; char name[13]; bool waits; uint8_t *data; uint32_t bytes; };   // (0 bytes: the song has no such file any more)
constexpr int kShelfFiles = 640;
Shelved g_shelf[kShelfFiles];
int g_shelf_count = 0;
uint32_t g_shelf_bytes = 0;
uint8_t g_shelf_songs[kAllSlots] = {};
bool g_shelf_holds = false;

Shelved *find_shelved(int slot, const char *name) {
    for (int i = 0; i < g_shelf_count; i++) {
        Shelved &f = g_shelf[i];
        if (f.slot != slot) continue;
        const char *a = f.name, *b = name;
        while (*a && *a == *b) a++, b++;
        if (*a == *b) return &f;
    }
    return nullptr;
}
const Shelved *on_shelf(int slot, const char *name) {
    const Shelved *const f = find_shelved(slot, name);
    return f && f->bytes ? f : nullptr;
}
bool write_slot(int slot, const char *name, const void *data, uint32_t bytes);

// A file changed: on the shelf, if its song is there. false: no room for it.
bool put_on_shelf(int slot, const char *name, const void *data, uint32_t bytes, bool waits) {
    Shelved *f = find_shelved(slot, name);
    if (!f) {
        if (g_shelf_count >= kShelfFiles) return false;
        f = &g_shelf[g_shelf_count];
        *f = Shelved();
        f->slot = int16_t(slot);
        int k = 0;
        for (; name[k] && k + 1 < int(sizeof f->name); k++) f->name[k] = name[k];
        g_shelf_count++;
    }
    if (f->bytes != bytes) {
        uint8_t *const room = bytes ? new (std::nothrow) uint8_t[bytes] : nullptr;
        if (bytes && !room) return false;
        delete[] f->data;
        g_shelf_bytes += bytes - f->bytes;
        f->data = room, f->bytes = bytes;
    }
    if (bytes) __builtin_memcpy(f->data, data, bytes);
    f->waits = waits;
    return true;
}

}  // namespace

bool shelved(int slot) { return slot >= 0 && slot < kAllSlots && g_shelf_songs[slot]; }
uint32_t shelf_bytes() { return g_shelf_bytes; }
void unshelve(int slot) {
    int kept = 0;
    for (int i = 0; i < g_shelf_count; i++) {
        if (g_shelf[i].slot == slot) g_shelf_bytes -= g_shelf[i].bytes, delete[] g_shelf[i].data;
        else g_shelf[kept++] = g_shelf[i];
    }
    g_shelf_count = kept;
    if (slot >= 0 && slot < kAllSlots) g_shelf_songs[slot] = 0;
}
void clear_shelf() { for (int i = 0; i < kAllSlots; i++) unshelve(i); }
bool shelve_file(int slot, const char *name) {
    if (slot < 0 || slot >= kAllSlots) return false;
    if (find_shelved(slot, name)) return true;
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    enaga::files::Info info;
    if (enaga::files::info(path, info) < 0 || info.size == 0) return true;
    uint8_t *const data = g_shelf_count < kShelfFiles ? new (std::nothrow) uint8_t[info.size] : nullptr;
    if (!data || enaga::files::read_all(path, data, info.size) != int32_t(info.size)) { delete[] data; return false; }
    Shelved &f = g_shelf[g_shelf_count++];
    f = Shelved();
    f.slot = int16_t(slot), f.data = data, f.bytes = info.size;
    for (int k = 0; name[k] && k + 1 < int(sizeof f.name); k++) f.name[k] = name[k];
    g_shelf_bytes += info.size;
    return true;
}
void SongReader::begin(int slot, const char *const *names, int count) {
    end();
    unshelve(slot);
    slot_ = slot, names_ = names, count_ = count < kMost ? count : kMost;
    now_ = 0, at_ = all_ = done_ = 0, asked_ = full_ = lost_ = false;
    for (int i = 0; i < kMost; i++) state_[i] = kNone, size_[i] = 0, cut_[i] = false;
}
void SongReader::end() {
    if (busy_) return;                                 // (never: step() said true first)
    file_.close();
    delete[] data_;
    data_ = nullptr;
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
    busy_ = false;
    lost_ = result < 0 && result != ENAGA_FILE_NOT_FOUND;   // (no folder yet: a new song)
}
void SongReader::got(int32_t result) { result_ = result, busy_ = false; }
void SongReader::close(State now) {                    // the file read, or lost
    file_.close();
    if (now == kThere) {
        Shelved &f = g_shelf[g_shelf_count++];
        f = Shelved();
        f.slot = int16_t(slot_), f.data = data_, f.bytes = size_[now_];
        for (int k = 0; names_[now_][k] && k + 1 < int(sizeof f.name); k++) f.name[k] = names_[now_][k];
        g_shelf_bytes += f.bytes;
    } else delete[] data_;
    data_ = nullptr;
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
    if (now_ < count_ && state_[now_] == kReading) {
        if (result_ <= 0) close(kBad);
        else if ((at_ += uint32_t(result_)) >= size_[now_]) close(kThere);
    }
    for (const uint32_t from = enaga::ms(); enaga::ms() - from < kStepMs;) {
        while (now_ < count_ && state_[now_] != kWaits && state_[now_] != kReading) now_++;
        if (now_ == count_) {
            g_shelf_songs[slot_] = 1;
            return true;
        }
        if (state_[now_] == kWaits) {
            data_ = g_shelf_count < kShelfFiles ? new (std::nothrow) uint8_t[size_[now_]] : nullptr;
            if (!data_) { unshelve(slot_); full_ = true; return true; }
            path(now_, text, sizeof text);
            if (size_[now_] <= kSmall) {
                close(enaga::files::read_all(text, data_, size_[now_]) == int32_t(size_[now_]) ? kThere : kBad);
                continue;
            }
            state_[now_] = kReading;
            if (file_.open(text, ENAGA_FILE_READ) < 0) { close(kBad); continue; }
        }
        const uint32_t left = size_[now_] - at_;
        busy_ = true;
        if (file_.read<&SongReader::got>(data_ + at_, left < kPiece ? left : kPiece, this) < 0) { busy_ = false; close(kBad); continue; }
        return false;
    }
    return false;
}
void shelve_done(int slot) { if (slot >= 0 && slot < kAllSlots) g_shelf_songs[slot] = 1; }
void shelf_holds(bool on) { g_shelf_holds = on; }
bool shelf_held() { return g_shelf_holds; }
bool shelf_waits() {
    for (int i = 0; i < g_shelf_count; i++) if (g_shelf[i].waits) return true;
    return false;
}
bool shelf_write() {
    for (int i = 0; i < g_shelf_count; i++) {
        Shelved &f = g_shelf[i];
        if (!f.waits) continue;
        if (!write_slot(f.slot, f.name, f.data, f.bytes)) return false;
        f.waits = false;
        return true;
    }
    return true;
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
void chain_path(int which, char *out, uint32_t max, bool tracks = false) {
    char name[14] = "S01/SONG.BIN";
    if (tracks) __builtin_memcpy(name + 4, "AUTOS.BIN", 10);
    name[1] = char('0' + (which + 1) / 10), name[2] = char('0' + (which + 1) % 10);
    slot_path(0, which == kChains ? "SONGJ.BIN" : name, out, max);
}
void make_chain_folder(int which) {                    // S01 to S16
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, path, sizeof path);
    uint32_t n = 0;
    for (uint32_t i = 0; path[i]; i++) if (path[i] == '/') n = i;
    path[n] = 0;
    enaga::files::make_folder(path);
}
}  // namespace
bool save_chain(int which, const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    if (which < kChains) make_chain_folder(which);
    return enaga::files::save(path, data, bytes) >= 0;
}
bool load_old_chain(int which, void *data, uint32_t bytes) {
    char name[10] = "SONGA.BIN";
    name[4] = char('A' + which);
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, name, path, sizeof path);
    return which < 4 && enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}
bool save_chain_tracks(int which, const void *data, uint32_t bytes) {
    if (which < 0 || which >= kChains) return true;
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, path, sizeof path, true);
    make_chain_folder(which);
    return enaga::files::save(path, data, bytes) >= 0;
}
bool load_chain_tracks(int which, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, path, sizeof path, true);
    return which >= 0 && which < kChains && enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}
void data_folder_path(char *out, uint32_t max) { slot_folder(0, out, max); }
void chain_folder(int which, char *out, uint32_t max) {
    chain_path(which, out, max);
    uint32_t n = 0;
    for (uint32_t i = 0; out[i]; i++) if (out[i] == '/') n = i;
    out[n] = 0;
}
int32_t open_slot_file(int slot, const char *name, enaga::files::File &file) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    return file.open(path, ENAGA_FILE_READ);
}
int32_t load_chain_later(int which, bool tracks, bool old, void *data, uint32_t bytes, enaga_file_done_t done, void *user) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    if (old) {
        char name[10] = "SONGA.BIN";
        name[4] = char('A' + which);
        slot_path(0, name, path, sizeof path);
    } else chain_path(which, path, sizeof path, tracks);
    return enaga::files::load(path, data, bytes, done, user);
}
bool save_chain_names(const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "SONGS.BIN", path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    return enaga::files::save(path, data, bytes) >= 0;
}
bool load_chain_names(void *data, uint32_t bytes) { return load_whole("SONGS.BIN", data, bytes); }
bool load_chain(int which, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    chain_path(which, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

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
    slot_path(to, name, path, sizeof path);
    if (got <= 0 || uint32_t(got) >= max) {            // none (or too big to be ours): none there either
        enaga::files::remove(path);
        return false;
    }
    return save_slot_bytes(to, name, scratch, uint32_t(got));
}

bool save_slot_bytes(int slot, const char *name, const void *data, uint32_t bytes) {
    if (shelved(slot)) {
        const bool there = put_on_shelf(slot, name, data, bytes, g_shelf_holds);
        if (g_shelf_holds) return there;
    }
    return write_slot(slot, name, data, bytes);
}
namespace {
bool write_slot(int slot, const char *name, const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    if (bytes == 0) {
        enaga::files::remove(path);
        return true;
    }
    enaga::files::make_folder(enaga::files::data_folder());
    if (slot > 0) {
        char folder[ENAGA_FILE_PATH_MAX + 1];
        if (slot >= kChainFirst) make_chain_folder((slot - kChainFirst) / kBankSlots);
        slot_folder(slot, folder, sizeof folder);
        enaga::files::make_folder(folder);
    }
    return enaga::files::save(path, data, bytes) >= 0;
}
}  // namespace

bool read_slot_bytes(int slot, const char *name, void *data, uint32_t bytes) {
    if (shelved(slot)) {
        const Shelved *const kept = on_shelf(slot, name);
        if (kept && kept->bytes == bytes) __builtin_memcpy(data, kept->data, bytes);
        return kept && kept->bytes == bytes;
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

uint32_t read_slot_file(int slot, const char *name, void *data, uint32_t max) {
    if (shelved(slot)) {
        const Shelved *const kept = on_shelf(slot, name);
        if (!kept || kept->bytes > max) return 0;
        __builtin_memcpy(data, kept->data, kept->bytes);
        return kept->bytes;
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
        const int number = slot_number(slot), song = slot >= kChainFirst ? (slot - kChainFirst) / kBankSlots + 1 : 0;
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
        const int kept = slot - kChainFirst + kKeptFirst;
        const uint8_t own[2] = {uint8_t(kept & 255), uint8_t(kept >> 8)};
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
        const int slot = (own[0] | own[1] << 8) - kKeptFirst + kChainFirst;
        if (slot >= kChainFirst && slot < kAllSlots) return slot;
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

uint32_t load_wav(const char *name, float *out, uint32_t max, uint8_t *scratch) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    const Shelved *const kept = shelved(g_slot) ? on_shelf(g_slot, name) : nullptr;
    if (shelved(g_slot) && !kept) return 0;
    const int32_t got = kept ? int32_t(kept->bytes) : enaga::files::read_all(path, scratch, sound_file_bytes());
    if (kept) scratch = kept->data;                    // (read where it is)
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

bool save_bytes(const char *name, const void *data, uint32_t bytes) { return save_slot_bytes(g_slot, name, data, bytes); }

bool load_bytes(const char *name, void *data, uint32_t bytes) {
    if (shelved(g_slot)) {
        const Shelved *const kept = on_shelf(g_slot, name);
        if (!kept || kept->bytes != bytes) return false;
        __builtin_memcpy(data, kept->data, bytes);
        return true;
    }
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

void forget_wav(const char *name) {
    if (shelved(g_slot)) { save_slot_bytes(g_slot, name, nullptr, 0); return; }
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
    ending_path(entries_[0].name, ".NEW", path, sizeof path);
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

bool SoundKeeper::open_first() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    ending_path(entries_[0].name, ".NEW", path, sizeof path);     // (Enaga makes the folders it needs)
    at_ = 0;
    return file_.open(path, ENAGA_FILE_WRITE) >= 0;
}

// Written whole: NAME.NEW becomes NAME.TMP, NAME goes, NAME.TMP becomes NAME (Enaga reads NAME.TMP while NAME is missing).
bool SoundKeeper::put_in_place() {
    char made[ENAGA_FILE_PATH_MAX + 1], spare[ENAGA_FILE_PATH_MAX + 1], path[ENAGA_FILE_PATH_MAX + 1];
    ending_path(entries_[0].name, ".NEW", made, sizeof made);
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
