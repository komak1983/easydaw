// What the app keeps on the card, in /ENAGA/DATA/EASYDAW. The recorded sounds: /ENAGA/DATA/EASYDAW/SON1.WAV to SON8.WAV, 16-bit mono at 48 kHz, one per drum
// pad. Main context only (Enaga's file calls), each call finished before it returns.
#pragma once

#include <cstdint>

namespace easydaw {

// Room these need for a whole file: the WAV header and kRecordMaxFrames of 16-bit samples.
uint32_t sound_file_bytes();

// Writes a drum's sound (frames of floats) using scratch (sound_file_bytes() long). true if saved.
bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch);
// Reads a drum's sound into out (max frames) using scratch: the frames read, 0 if none (or unreadable).
uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch);
// Deletes a drum's sound file, if there is one.
void forget_sound(int row);

// The groove (steps, settings, movements), as MUSIQUE.BIN in the same folder. true if saved, or read whole.
bool save_bytes(const char *name, const void *data, uint32_t bytes);
bool load_bytes(const char *name, void *data, uint32_t bytes);

}  // namespace easydaw
