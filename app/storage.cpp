#include "storage.hpp"

#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "recorder.hpp"

namespace easydaw {

namespace {

constexpr uint32_t kHeader = 44;
int g_slot = 0;

// data_folder(), then "/M02" to "/M16" for songs 2 to 16
uint32_t slot_folder(int slot, char *out, uint32_t max) {
    const char *folder = enaga::files::data_folder();
    uint32_t n = 0;
    while (folder && folder[n] && n + 1 < max) { out[n] = folder[n]; n++; }
    if (slot > 0 && n + 5 < max) {
        out[n++] = '/';
        out[n++] = 'M';
        out[n++] = char('0' + (slot + 1) / 10);
        out[n++] = char('0' + (slot + 1) % 10);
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

constexpr const char *kLastSlotFile = "MORCEAU.BIN";
constexpr const char *kLanguageFile = "LANGUE.BIN";
constexpr const char *kFavouritesFile = "FAVORIS.BIN";   // each song's icon (MORCEAUX, VALUE): 0 none

// "SON<row + 1>.WAV"
struct SoundName {
    char text[9] = "SON0.WAV";
    explicit SoundName(int row) { text[3] = char('1' + row); }
};

}  // namespace

void set_slot(int slot) { g_slot = slot < 0 ? 0 : slot >= kSlots ? kSlots - 1 : slot; }
int slot() { return g_slot; }

bool slot_has_song(int slot, const char *song_file) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, song_file, path, sizeof path);
    enaga::files::Info info;
    return enaga::files::info(path, info) >= 0;
}

void forget_slot(int slot, const char *const *names, int count) {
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
    enaga::files::make_folder(enaga::files::data_folder());
    if (to > 0) {
        char folder[ENAGA_FILE_PATH_MAX + 1];
        slot_folder(to, folder, sizeof folder);
        enaga::files::make_folder(folder);
    }
    return enaga::files::save(path, scratch, uint32_t(got)) >= 0;
}

bool read_slot_bytes(int slot, const char *name, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(slot, name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

bool export_path(int slot, char *out, uint32_t max, char *shown, uint32_t shown_max) {
    char folder[ENAGA_FILE_PATH_MAX + 1];
    uint32_t n = slot_folder(0, folder, sizeof folder);
    const char *sub = "/EXPORT";
    for (int i = 0; sub[i] && n + 1 < sizeof folder; i++) folder[n++] = sub[i];
    folder[n] = 0;
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::make_folder(folder);
    for (int k = 1; k < 100; k++) {
        char name[16] = "/M00_00.WAV";
        name[2] = char('0' + (slot + 1) / 10);
        name[3] = char('0' + (slot + 1) % 10);
        name[5] = char('0' + k / 10);
        name[6] = char('0' + k % 10);
        uint32_t m = 0;
        for (; m < n && m + 1 < max; m++) out[m] = folder[m];
        for (int i = 0; name[i] && m + 1 < max; i++) out[m++] = name[i];
        out[m] = 0;
        enaga::files::Info info;
        if (enaga::files::info(out, info) >= 0) continue;   // taken
        // shown: from the data folder's own name on (EASYDAW/EXPORT/M01_01.WAV)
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
    slot_path(0, kLastSlotFile, path, sizeof path);
    const uint8_t b = uint8_t(slot);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, &b, 1);
}

int load_last_slot() {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kLastSlotFile, path, sizeof path);
    uint8_t b = 0;
    if (enaga::files::read_all(path, &b, 1) != 1) return -1;   // never kept: the app's first time on this card
    return b < kSlots ? b : 0;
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

void save_favourites(const uint8_t *icons) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kFavouritesFile, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    enaga::files::save(path, icons, kSlots);
}

void load_favourites(uint8_t *icons) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, kFavouritesFile, path, sizeof path);
    if (enaga::files::read_all(path, icons, kSlots) != kSlots) for (int i = 0; i < kSlots; i++) icons[i] = 0;
}

uint32_t sound_file_bytes() { return kHeader + 2u * kLoopMaxFrames; }   // (the longest: a LOOPER loop)

bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch) {
    return save_wav(SoundName(row).text, frames, count, scratch);
}
uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch) {
    return load_wav(SoundName(row).text, out, max, scratch);
}
void forget_sound(int row) { forget_wav(SoundName(row).text); }

bool save_wav(const char *name, const float *frames, uint32_t count, uint8_t *scratch) {
    if (count > kVoiceMaxFrames) count = kVoiceMaxFrames;
    enaga::wav::Format format;
    format.channels = 1;
    format.bits = 16;
    enaga::wav::header(scratch, format, 2u * count);
    for (uint32_t i = 0; i < count; i++) {
        float x = frames[i] * 32767.0f;
        x = x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x;
        const int16_t v = int16_t(x);
        scratch[kHeader + 2 * i] = uint8_t(uint16_t(v) & 0xFF);       // little-endian, byte by byte
        scratch[kHeader + 2 * i + 1] = uint8_t(uint16_t(v) >> 8);
    }
    return save_bytes(name, scratch, kHeader + 2u * count);
}

uint32_t load_wav(const char *name, float *out, uint32_t max, uint8_t *scratch) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    const int32_t got = enaga::files::read_all(path, scratch, sound_file_bytes());
    if (got <= int32_t(kHeader)) return 0;
    enaga::wav::Format format;
    if (!enaga::wav::parse(scratch, uint32_t(got), format)) return 0;
    if (format.encoding != enaga::wav::pcm || format.bits != 16 || format.channels != 1) return 0;
    uint32_t count = (uint32_t(got) - format.data_offset) / 2u;
    if (format.data_bytes && format.data_bytes / 2u < count) count = format.data_bytes / 2u;
    if (count > max) count = max;
    const uint8_t *data = scratch + format.data_offset;
    for (uint32_t i = 0; i < count; i++) {
        const int16_t v = int16_t(uint16_t(data[2 * i]) | uint16_t(uint16_t(data[2 * i + 1]) << 8));
        out[i] = float(v) * (1.0f / 32768.0f);
    }
    return count;
}

bool save_debug(const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    slot_path(0, "DEBUG.TXT", path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    return enaga::files::save(path, data, bytes) >= 0;
}

bool save_bytes(const char *name, const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    if (g_slot > 0) {
        char folder[ENAGA_FILE_PATH_MAX + 1];
        slot_folder(g_slot, folder, sizeof folder);
        enaga::files::make_folder(folder);
    }
    return enaga::files::save(path, data, bytes) >= 0;
}

bool load_bytes(const char *name, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

void forget_wav(const char *name) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    enaga::files::remove(path);
}

}  // namespace easydaw
