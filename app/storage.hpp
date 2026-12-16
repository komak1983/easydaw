// What the app keeps on the card, in /ENAGA/DATA/EASYDAW (song 1) and its folders M02 to M16 (songs 2 to 16). The recorded sounds: /ENAGA/DATA/EASYDAW/SON1.WAV to SON8.WAV, 16-bit mono at 48 kHz, one per drum
// pad. Main context only (Enaga's file calls), each call finished before it returns.
#pragma once

#include <cstdint>

namespace easydaw {

// Room these need for a whole file: the WAV header and kVoiceMaxFrames of 16-bit samples.
uint32_t sound_file_bytes();

// A sound as a WAV file of that name in the folder (16-bit mono, 48 kHz), using scratch: saved; the frames read
// (0 if none, or unreadable); deleted.
bool save_wav(const char *name, const float *frames, uint32_t count, uint8_t *scratch);
uint32_t load_wav(const char *name, float *out, uint32_t max, uint8_t *scratch);
void forget_wav(const char *name);

// Writes a drum's sound (frames of floats) using scratch (sound_file_bytes() long). true if saved.
bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch);
// Reads a drum's sound into out (max frames) using scratch: the frames read, 0 if none (or unreadable).
uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch);
// Deletes a drum's sound file, if there is one.
void forget_sound(int row);

// The 16 songs: each in its own folder, with its music and its recorded sounds. Song 1 (slot 0) is the data folder
// itself, as before there were songs; songs 2 to 16 are M02 to M16 in it. Every name above and below is in the
// chosen song's folder.
constexpr int kSlots = 16;
void set_slot(int slot);
int slot();
bool slot_has_song(int slot, const char *song_file);   // that song's music file is on the card
// Deletes a song: its music file and its recorded sounds (each name, in its folder).
void forget_slot(int slot, const char *const *names, int count);
// Copies one file of a song into another song's folder (the copy's folder made if need be), using scratch (max
// bytes): true if copied; false if the file isn't there (the copy's own then deleted) or won't fit.
const char *sound_file_name(int row);   // a drum's recorded sound: SON1.WAV to SON8.WAV
bool copy_slot_file(int from, int to, const char *name, uint8_t *scratch, uint32_t max);
// A new file for a song's export: <data folder>/EXPORT/M<song>_<n>.WAV, the first n (01-99) not taken; the folder
// made. Its whole path into out, and the part under the card's ENAGA folder into shown. false if all are taken.
bool export_path(int slot, char *out, uint32_t max, char *shown, uint32_t shown_max);
// The song chosen last, kept in the data folder itself (0 if none).
void save_last_slot(int slot);
int load_last_slot();   // -1 if none was ever kept (the first time on this card)

// The groove (steps, settings, movements), as MUSIQUE.BIN in the same folder. true if saved, or read whole.
bool save_bytes(const char *name, const void *data, uint32_t bytes);
bool load_bytes(const char *name, void *data, uint32_t bytes);

}  // namespace easydaw
