// The user's own drum sounds from the card (simon, 25 Dec): folders of WAV files in <data folder>/KITS, one file a pad in the
// order of their names, or one of them on the pad chosen. Any format a computer makes (mono or stereo, 8 to 32 bits, any rate);
// kept as a sound recorded on a pad: mono, 48 kHz, 2.5 s at most, whatever the file's length (only its beginning is read).
// Main context only, the music stopped (no card while playing): step() often, a little each time.
#pragma once

#include <stdint.h>

#include <enaga/dsp.h>
#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "groove.hpp"
#include "wav_names.hpp"

namespace easydaw {

class Kits {
public:
    static constexpr int kFolders = 40, kFiles = 64;   // (of more, the first ones by name)
    static constexpr uint32_t kText = wav_names::kText;
    struct File {
        char name[kText];
        uint32_t frames;                               // its length once at 48 kHz; 0: can't be read
    };
    ~Kits() { close(); delete[] raw_; delete[] table_; }
    void open();                                       // the folders (KITS made if there is none, for a computer to fill)
    void open(int folder);                             // one of them: its files, their lengths
    void close();                                      // everything let go
    void step();
    bool there() const { return state_ == kThere; }    // what was opened is known
    int folders() const { return folder_count_; }
    const char *folder(int i) const { return folders_[i].name; }
    int inside(int i) const { return folders_[i].files; }   // how many WAV files (-1: not known yet)
    int chosen() const { return chosen_; }             // the folder open, -1: none
    int files() const { return file_count_; }
    const File &file(int i) const { return files_[i]; }
    static bool cut(const File &f) { return f.frames > kRecordMaxFrames; }
    int whole() const { return file_count_ < kRows ? file_count_ : int(kRows); }   // how many a kit takes
    void path(int folder, const char *file, char *out, uint32_t max) const;

    // `count` files from `first` on, as sounds: ready() once all are, then sound() until the next load() or drop().
    void load(int first, int count);
    void drop();
    bool loading() const { return load_ != kIdle && load_ != kReady; }
    bool ready() const { return load_ == kReady; }
    int done() const { return at_; }                   // (of them, while loading)
    int count() const { return load_count_; }
    const float *sound(int k) const { return sounds_[k]; }   // nullptr: that one couldn't be
    uint32_t length(int k) const { return lengths_[k]; }
    // How much louder to play them (0.9 at the loudest of all: a kit keeps its balance).
    float gain() const;
    bool full() const { return full_; }                // no memory for one of them

private:
    enum State : uint8_t { kNothing, kRoot, kFolder, kHeads, kThere };
    enum Load : uint8_t { kIdle, kOpen, kReading, kTurning, kReady };
    static constexpr uint32_t kHead = 16384, kPiece = 131072, kSlice = 1024;
    static constexpr uint32_t kQuiet = 24000;          // (as much silence before the sound can be passed)
    struct Folder { char name[kText]; int files; };
    void entry(const enaga::files::Info &e);
    void listed(int32_t);
    void got(int32_t result);
    bool list(const char *path);
    void next_head();
    void begin();
    void turn();
    void settle();
    void next();
    Folder folders_[kFolders] = {};
    File files_[kFiles] = {};
    int folder_count_ = 0, file_count_ = 0, chosen_ = -1, head_ = 0;
    State state_ = kNothing;
    bool listing_ = false, asked_ = false;             // a list under way (it can't be stopped); the one wanted not begun yet
    int counting_ = -1, counted_ = 0;                  // the folder whose files are counted
    enaga::files::File file_;
    uint8_t *raw_ = nullptr;                           // what is read: a file's head, or its beginning
    uint32_t raw_room_ = 0, raw_got_ = 0, raw_want_ = 0;
    bool busy_ = false;
    int stale_ = 0;                                    // answers still to come from files closed before theirs
    // A file made into a sound.
    Load load_ = kIdle;
    int load_first_ = 0, load_count_ = 0, at_ = 0;
    enaga::wav::Format format_;
    float *wide_ = nullptr, *table_ = nullptr;
    uint32_t table_rate_ = 0, in_ = 0, in_all_ = 0, made_ = 0, made_room_ = 0;
    enaga_resampler bend_ = {};
    bool more_ = false, full_ = false;                 // the file goes on after what was read
    float *sounds_[kRows] = {};
    uint32_t lengths_[kRows] = {};
    float peaks_[kRows] = {};
};

}  // namespace easydaw
