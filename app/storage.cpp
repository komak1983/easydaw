#include "storage.hpp"

#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "recorder.hpp"

namespace easydaw {

namespace {

constexpr uint32_t kHeader = 44;

// data_folder() + "/" + name
void data_path(const char *name, char *out, uint32_t max) {
    const char *folder = enaga::files::data_folder();
    uint32_t n = 0;
    while (folder && folder[n] && n + 1 < max) { out[n] = folder[n]; n++; }
    if (n + 1 < max) out[n++] = '/';
    while (*name && n + 1 < max) out[n++] = *name++;
    out[n] = 0;
}

// data_folder() + "/SON<row + 1>.WAV"
void sound_path(int row, char *out, uint32_t max) {
    char name[] = "SON0.WAV";
    name[3] = char('1' + row);
    data_path(name, out, max);
}

}  // namespace

uint32_t sound_file_bytes() { return kHeader + 2u * kRecordMaxFrames; }

bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch) {
    if (count > kRecordMaxFrames) count = kRecordMaxFrames;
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
    char path[ENAGA_FILE_PATH_MAX + 1];
    sound_path(row, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    return enaga::files::save(path, scratch, kHeader + 2u * count) >= 0;
}

uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    sound_path(row, path, sizeof path);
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

bool save_bytes(const char *name, const void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    enaga::files::make_folder(enaga::files::data_folder());
    return enaga::files::save(path, data, bytes) >= 0;
}

bool load_bytes(const char *name, void *data, uint32_t bytes) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    data_path(name, path, sizeof path);
    return enaga::files::read_all(path, data, bytes) == int32_t(bytes);
}

void forget_sound(int row) {
    char path[ENAGA_FILE_PATH_MAX + 1];
    sound_path(row, path, sizeof path);
    enaga::files::remove(path);
}

}  // namespace easydaw
