// What the app keeps on the card, in /ENAGA/DATA/EASYDAW (song 1) and its folders M02 to M16 (songs 2 to 16). The recorded sounds: /ENAGA/DATA/EASYDAW/SON1.WAV to SON8.WAV, 16-bit mono at 48 kHz, one per drum
// pad. Main context only (Enaga's file calls), each call finished before it returns.
#pragma once

#include <cstdint>

#include <enaga/files.hpp>

namespace easydaw {

// Room these need for a whole file: the WAV header and kVoiceMaxFrames of 16-bit samples.
uint32_t sound_file_bytes();

// A sound as a WAV file of that name in the folder (16-bit mono, 48 kHz), using scratch: saved; the frames read
// (0 if none, or unreadable); deleted.
bool save_wav(const char *name, const float *frames, uint32_t count, uint8_t *scratch);
uint32_t load_wav(const char *name, float *out, uint32_t max, uint8_t *scratch);
// The pitches of a song's voices and loops on the shelf (find_pitch: 140 ms for 16 s, too long for the moment it is opened while another plays), `places`
// of them now; true: all known. known_pitch: those of one of the open song's, once known (frames / kPitchHop + 1 of them); nullptr: not known.
bool pitch_some(int slot, uint32_t places);
const uint16_t *known_pitch(const char *name, uint32_t frames);
void forget_wav(const char *name);
// The same WAV made in memory, wav_bytes(count) long: its frames from `from` on, n of them (the header with the first).
uint32_t wav_bytes(uint32_t count);
void wav_part(uint8_t *out, const float *frames, uint32_t count, uint32_t from, uint32_t n);

// Writes a drum's sound (frames of floats) using scratch (sound_file_bytes() long). true if saved.
bool save_sound(int row, const float *frames, uint32_t count, uint8_t *scratch);
// Reads a drum's sound into out (max frames) using scratch: the frames read, 0 if none (or unreadable).
uint32_t load_sound(int row, float *out, uint32_t max, uint8_t *scratch);
// Deletes a drum's sound file, if there is one.
void forget_sound(int row);

// The 64 songs (4 banks of 16): each in its own folder, with its music and its recorded sounds. Song 1 (slot 0) is the data folder
// itself, as before there were songs; songs 2 to 64 are M02 to M64 in it. Every name above and below is in the
// chosen song's folder.
constexpr int kBankSlots = 16, kBanks = 4, kSlots = kBankSlots * kBanks;   // 4 banks of 16 songs (the STEP keys), folders M02 to M64
// MODE SIMPLE's own songs, after them: folders J01 to J32, 2 pages of 16 (app/simple.inc).
constexpr int kSimpleSlots = 32;
// The mode song's: each song has copies of its own (simon: one for each place set differently), apart from the 64. 16 songs, then MODE SIMPLE's 4;
// 64 copies each at most, folders SONGS/SONG01/M01 on, SONGS/SIMPLE1/M01 on.
constexpr int kChains = 16, kKidChains = 4, kAllChains = kChains + kKidChains, kChainSlots = 64;
constexpr int kChainFirst = kSlots + kSimpleSlots, kAllSlots = kChainFirst + kAllChains * kChainSlots;
constexpr int slot_number(int slot) { return (slot < kSlots ? slot : slot < kChainFirst ? slot - kSlots : (slot - kChainFirst) % kChainSlots) + 1; }   // as its folder says
void set_slot(int slot);
int slot();
bool slot_has_song(int slot, const char *song_file);   // that song's music file is on the card
// Deletes a song: its music file and its recorded sounds (each name, in its folder).
void forget_slot(int slot, const char *const *names, int count);
// Copies one file of a song into another song's folder (the copy's folder made if need be), using scratch (max
// bytes): true if copied; false if the file isn't there (the copy's own then deleted) or won't fit.
const char *sound_file_name(int row);   // a drum's recorded sound: SON1.WAV to SON8.WAV
bool copy_slot_file(int from, int to, const char *name, uint8_t *scratch, uint32_t max);
// A file written whole into a song's folder (made if need be), the open song's or not; 0 bytes: deleted. true if done.
bool save_slot_bytes(int slot, const char *name, const void *data, uint32_t bytes);
// Another song's file read whole into data (exactly bytes long: true).
bool read_slot_bytes(int slot, const char *name, void *data, uint32_t bytes);
// The same, whatever its length up to max: the bytes read (0: none).
uint32_t read_slot_file(int slot, const char *name, void *data, uint32_t max);
// A new folder for a song's export, made: <data folder>/EXPORT/M<song>_<n> <tempo>BPM, the first n (01-99) not taken. Its
// path into out, and the part under the card's ENAGA/DATA into shown. false if all are taken, or the card refuses.
bool export_folder(int slot, const char *title, int tempo, char *out, uint32_t max, char *shown, uint32_t shown_max);
// A file of an export's folder, by the folder's own name: its path. export_root: where those folders are.
void export_root(char *out, uint32_t max);
void kits_root(char *out, uint32_t max);   // the user's drum sounds (kits.hpp): <data folder>/KITS
void export_file(const char *folder, const char *name, char *out, uint32_t max);
// The live recordings (resampling), shared by all songs: <data folder>/LIVE/R001.WAV, R002.WAV... (stereo, 16-bit,
// 48 kHz). live_folder: the folder (made if need be); live_file: a recording's path from its name; live_new: the
// first name not taken, its path into out and the part from the data folder's name on into shown. false if all taken.
void live_folder(char *out, uint32_t max);
void live_file(const char *name, char *out, uint32_t max);
bool live_new(char *out, uint32_t max, char *shown, uint32_t shown_max);
// The live recordings' names given (LIVE/NOMS.BIN): read (false: none yet) and written whole.
bool live_names_load(void *data, uint32_t bytes);
bool live_names_save(const void *data, uint32_t bytes);
bool live_icons_load(void *data, uint32_t bytes);
bool live_icons_save(const void *data, uint32_t bytes);
// The song chosen last, kept in the data folder itself (0 if none).
void save_last_slot(int slot);
// MODE SIMPLE (JEU.BIN): on or not, and its song chosen last (0 to 31): given back, 0 if none.
void save_simple(bool on, int song, const uint8_t *icons);   // (JEU.BIN; icons: each of its songs', kSimpleSlots bytes)
int load_simple(bool *on, uint8_t *icons = nullptr);
// (a song's own copy: SONGS/DERNIER.BIN, beside MORCEAU.BIN, which keeps the free one)
int load_last_slot();   // -1 if none was ever kept (the first time on this card)
// The language on the screen (0 French, 1 English), kept beside it for every song: -1 if never chosen.
void save_waking(int on);
int load_waking();
void save_language(int language);
bool load_titles(void *data, uint32_t bytes);         // MORCEAUX: each song's name (none kept: zeros; false: the card refused it)
void save_titles(const void *data, uint32_t bytes);
void save_favourites(const uint8_t *icons);   // MORCEAUX: each song's icon (kSlots bytes, 0 none)
bool load_favourites(uint8_t *icons);                 // (the same)
int load_language();
// The help band (F3), on or off, for every song (on until turned off).
void save_band(bool on);
bool load_band();
// HORLOGE OUT and IN (MIDI D), ms, for every song: 0 until turned.
void save_clock_ms(const int *ms);
void load_clock_ms(int *ms, int most);

// The groove (steps, settings, movements), as MUSIQUE.BIN in the same folder. true if saved, or read whole.
// The debug journal (DEBUG.TXT in the app's own folder, hidden from the songs): written whole. Those of the two times
// the app was opened before are kept, as DEBUG1.TXT and DEBUG2.TXT.
bool save_debug(const void *data, uint32_t bytes);
bool save_bytes(const char *name, const void *data, uint32_t bytes);
void copy_resting(void *to, const void *from, uint32_t bytes);   // memcpy, the sound's jobs going on between its pieces (main context)
bool load_bytes(const char *name, void *data, uint32_t bytes);

// The shelf (mode song): songs whose files are in RAM as they are on the card, so that the next one can be opened while
// another plays without a look at the card. A song on it is read from it by load_bytes, load_wav, load_sound; what is saved in it
// goes there too, and to the card at once, or later while the shelf holds (the music plays). Main context only.
// Two songs with the same file hold it once.
// shelve_file: that file, if the song has it (false: no memory, or too many). shelve_done: all of them are there.
bool shelve_file(int slot, const char *name);
void shelve_done(int slot);
void unshelve(int slot);                               // given back (what it held is lost)
void clear_shelf();
bool shelved(int slot);
uint32_t shelf_bytes();
void shelf_holds(bool on);                             // on: saved on the shelf only
bool shelf_held();
bool shelf_waits();                                    // some of it is not on the card yet
bool shelf_write();                                    // one of those files onto the card (false: the card refused)
// A song about to be opened: its files read onto the shelf a piece at a time, in the background, so that the screen can say how far
// it is; it is then opened from RAM. begin(), step() until it says true, open it, end(). Main context only.
class SongReader {
public:
    static constexpr int kMost = 64;
    void begin(int slot, const char *const *names, int count);
    bool step();                                       // true: all is read (or it stopped: full())
    void end();                                        // the shelf given back
    bool on() const { return slot_ >= 0; }
    int slot() const { return slot_; }
    int percent() const;                               // of their bytes
    bool full() const { return full_; }                // no memory for it: to be opened from the card
    bool there(int i) const { return state_[i] != kWaits && state_[i] != kReading; }   // read, or the song has none
    bool bad(int i) const { return state_[i] == kBad; }   // on the card, and it could not be read
    bool lost() const { return lost_; }                // the card itself: gone, or its folder can't be read
    uint32_t bytes(int i) const { return size_[i]; }

private:
    enum State : uint8_t { kWaits, kReading, kThere, kNone, kBad };
    static constexpr uint32_t kPiece = 131072;
    static constexpr uint32_t kSmall = 32768;          // read at once: no turn of the main loop lost for it
    static constexpr uint32_t kStepMs = 15;
    void entry(const enaga::files::Info &e);
    void listed(int32_t result);
    void got(int32_t result);
    void path(int i, char *out, uint32_t max) const;
    void close(State now);
    bool find_sounds();
    const char *const *names_ = nullptr;
    enaga::files::File file_;
    void *block_ = nullptr;                            // (the file being read: a Block of the shelf)
    uint32_t size_[kMost] = {}, sum_[kMost] = {}, at_ = 0, all_ = 0, done_ = 0;
    uint8_t state_[kMost] = {};
    bool cut_[kMost] = {};                             // a save cut short once its new file was whole: NAME.TMP is the one
    int slot_ = -1, count_ = 0, now_ = 0;
    int32_t result_ = 0;
    bool asked_ = false, seen_ = false, busy_ = false, full_ = false, lost_ = false;
};
// The songs of the mode song (chain.hpp), 0 to 15, then MODE SIMPLE's: SONG.BIN in the song's folder.
bool save_chain(int which, const void *data, uint32_t bytes);
bool load_chain(int which, void *data, uint32_t bytes);
bool chain_there(int which);
// SONGS/NOMS.BIN: the songs' names and icons, whole.
bool save_chain_names(const void *data, uint32_t bytes);
bool load_chain_names(void *data, uint32_t bytes);     // (none kept: zeros; false: the card refused it)
// Another file of the song's folder, whole (0 bytes: deleted). load: how much there was, `bytes` at most; under 0: none.
// AUTOS.BIN: what it does to the settings (chain::Tracks). LISTE.TXT: which place plays what, for a computer.
bool save_chain_file(int which, const char *name, const void *data, uint32_t bytes);
int32_t load_chain_file(int which, const char *name, void *data, uint32_t bytes);
// A song's copies hold no WAV: each has SONS.TXT, a line a sound, "VOIX2.WAV=VOIX2-3FA2C1D0.WAV", and the WAVs are in the song's SONS folder, once each,
// named by what is in them (simon: a take not changed is not copied). A new take is a new file; the one before stays while a copy plays it.
// All of this is done below: a copy's sounds are read and written by their usual names.
// copy_slot: all of a song into a song's copy, on the shelf if it is there itself (written by shelf_write), else on the card, with `names` its files but
// the WAVs. false: no memory, or the card refused.
bool copy_slot(int from, int to, const char *const *names, int count, uint8_t *scratch, uint32_t max);
// Called before a file of the open song is written, for the app to give it a copy of its own first.
void before_write(void (*f)(void *), void *app);
// The WAVs of a song that no copy of it plays any more, deleted: a little a call, the music stopped, everything written. true: done, or given up
// (a list that can't be read: nothing is deleted).
void tidy_sons(int which);
bool tidy_some();
void tidy_stop();
// For what F4 knows in RAM (known.inc): the folders to list, a song's file opened, a file of a mode song's read in the background.
void data_folder_path(char *out, uint32_t max);
void songs_folder_path(char *out, uint32_t max);
int32_t open_slot_file(int slot, const char *name, enaga::files::File &file);
int32_t load_chain_later(int which, const char *name, void *data, uint32_t bytes, enaga_file_done_t done, void *user);

// The recorded sounds changed since they were last on the card. They play from RAM; writing 1.5 MB holds the main loop
// for the better part of a second, a click in a full song, so nothing is written while the music plays (simon): marked
// then, written once stopped, 8 KB at a time in the background. PLAY can come back at any moment: the file waits where it is.
// Each is written beside the old one and takes its place whole: a power cut leaves the old or the new. Main context only.
class SoundKeeper {
public:
    bool init();
    // That file of the song is to hold these frames (they stay where they are, only changed with another mark); 0: deleted.
    void mark(const char *name, const float *frames, uint32_t count);
    bool pending() const { return count_ > 0; }
    // What waits, one by one: a file's name, its frames, how many (0: to be deleted), and the number of its mark (another: changed).
    struct Entry { char name[13]; const float *frames; uint32_t count, mark; };
    int waiting() const { return count_; }
    const Entry &waiting(int i) const { return entries_[i]; }
    // The next piece, if there is one and the card may be written (often: from update()).
    void step(bool may);
    // All that is left, at once, using scratch (sound_file_bytes() long); none begun after limit_ms.
    void all(uint8_t *scratch, uint32_t limit_ms);
    void forget();                       // none of them any more (their song deleted)
    // The card refused: nothing more is tried until a new mark or retry(). fresh_failure(): once for each.
    bool failed() const { return failed_; }
    bool fresh_failure() { const bool f = fresh_; fresh_ = false; return f; }
    void retry() { failed_ = false; }

private:
    static constexpr int kMost = 40;     // 8 drums, 3 voices, 8 loops, and each one's ETIREMENT and TRANSPOSE (shapes.hpp)
    static constexpr uint32_t kPiece = 8192;
    void written(int32_t result);
    void let_go();
    void drop_first();
    void fail();
    bool open_first();
    bool put_in_place();
    void new_path(char *out, uint32_t max);

    Entry entries_[kMost] = {};
    int count_ = 0;
    uint32_t marks_ = 0;
    enaga::files::File file_;
    uint8_t *piece_ = nullptr;
    uint32_t at_ = 0;                    // frames of the first entry handed to the card
    uint32_t asked_ = 0;                 // bytes of the piece under way
    uint32_t sum_ = 0;                   // of what is written (a song's copy: the WAV's name)
    int cancelled_ = 0;                  // answers still to come from files closed before their piece was written
    bool busy_ = false, failed_ = false, fresh_ = false;
};

}  // namespace easydaw
