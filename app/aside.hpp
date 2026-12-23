// The open song set aside in RAM as a paste is asked (F4), its files as they would be on the card at that moment: written into
// the other song's folder once the music is stopped, whatever was changed since. Only what the card doesn't have yet is taken: the
// small files, always, and the recorded sounds still waiting for STOP (SoundKeeper). Main context only.
#pragma once

#include <cstdint>
#include <new>

#include "storage.hpp"

namespace easydaw {

class Aside {
public:
    struct Piece { char name[13]; uint8_t *data; uint32_t bytes; bool own; SoundKeeper::Entry from; };   // bytes 0: the song has no such file; own: a sound

    bool on() const { return on_; }
    // Before anything is put: room for the small files, all together (kept from then on). false: no memory.
    bool begin(uint32_t bytes) {
        drop();
        if (room_ < bytes) {
            delete[] small_;
            small_ = new (std::nothrow) uint8_t[bytes];
            room_ = small_ ? bytes : 0;
        }
        used_ = 0;
        on_ = small_ != nullptr;
        return on_;
    }
    // A small file's place, to be filled (nullptr: the song has none).
    uint8_t *put(const char *name, uint32_t bytes) {
        if (used_ + bytes > room_) return nullptr;      // (never: begin() was told)
        uint8_t *const at = small_ + used_;
        used_ += padded(bytes);
        add(name, bytes ? at : nullptr, bytes, false);
        return bytes ? at : nullptr;
    }
    // The sounds waiting for the card, each as its WAV: their room first (false: no memory, nothing kept), then a little at each
    // fill(), as a long one takes a while. true: all there.
    bool take_sounds(const SoundKeeper &keeper) {
        for (int i = 0; i < keeper.waiting(); i++) {
            const SoundKeeper::Entry &e = keeper.waiting(i);
            const uint32_t bytes = e.count ? wav_bytes(e.count) : 0;
            uint8_t *const to = bytes ? new (std::nothrow) uint8_t[bytes] : nullptr;
            if (bytes && !to) { drop(); return false; }
            add(e.name, to, bytes, true);
            pieces_[count_ - 1].from = e;
        }
        return true;
    }
    bool fill() {
        while (sound_ < count_ && at_ >= pieces_[sound_].from.count) sound_++, at_ = 0;
        if (sound_ == count_) return true;
        const Piece &p = pieces_[sound_];
        const uint32_t left = p.from.count - at_, n = left < kFill ? left : kFill;
        wav_part(p.data, p.from.frames, p.from.count, at_, n);
        at_ += n;
        return false;
    }
    // One of these sounds was changed since: what was filled may hold some of the new one.
    bool spoiled(const SoundKeeper &keeper) const {
        for (int i = 0; i < count_; i++)
            for (int k = 0; pieces_[i].own && k < keeper.waiting(); k++)
                if (same(pieces_[i].name, keeper.waiting(k).name) && keeper.waiting(k).mark != pieces_[i].from.mark) return true;
        return false;
    }
    bool sounds() const { for (int i = 0; i < count_; i++) if (pieces_[i].own) return true; return false; }
    const Piece *find(const char *name) const {
        for (int i = 0; on_ && i < count_; i++) if (same(name, pieces_[i].name)) return &pieces_[i];
        return nullptr;
    }
    void forget_pieces() {
        for (int i = 0; i < count_; i++) if (pieces_[i].own) delete[] pieces_[i].data;
        count_ = 0;
        used_ = at_ = 0;
        sound_ = 0;
    }
    void drop() { forget_pieces(); on_ = false; }
    static constexpr uint32_t padded(uint32_t bytes) { return (bytes + 7u) & ~7u; }

private:
    static constexpr int kMost = 60;                   // 13 small files, 38 sounds
    static constexpr uint32_t kFill = 4096;              // frames a turn
    static bool same(const char *a, const char *b) {
        while (*a && *a == *b) a++, b++;
        return *a == *b;
    }
    void add(const char *name, uint8_t *data, uint32_t bytes, bool own) {
        if (count_ == kMost) return;
        Piece &p = pieces_[count_++];
        int k = 0;
        for (; name[k] && k + 1 < int(sizeof p.name); k++) p.name[k] = name[k];
        p.name[k] = 0;
        p.data = data, p.bytes = bytes, p.own = own, p.from = {};
    }
    Piece pieces_[kMost] = {};
    int count_ = 0;
    uint8_t *small_ = nullptr;
    uint32_t room_ = 0, used_ = 0;
    int sound_ = 0;                                    // the piece being filled, from which frame
    uint32_t at_ = 0;
    bool on_ = false;
};

}  // namespace easydaw
