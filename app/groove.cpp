#include "groove.hpp"
#include "loops.h"
#include "lift.hpp"
#include "temp.hpp"
#include "fast.hpp"

#include <initializer_list>
#include <new>

#include <enaga/dsp.hpp>
#include <enaga/midi.hpp>

namespace easydaw {

namespace {

// Where each drum sits, left (0) to right (1), and its level in the mix.
constexpr float kPan[kSoundCount] = {0.5f, 0.5f, 0.45f, 0.62f, 0.62f, 0.35f, 0.65f, 0.4f};
constexpr float kLevel[kSoundCount] = {0.9f, 0.7f, 0.55f, 0.5f, 0.45f, 0.7f, 0.7f, 0.6f};
constexpr float kBassLevel = 0.8f, kVoiceLevel = 0.85f;

constexpr uint16_t bits(std::initializer_list<int> steps) {
    uint16_t r = 0;
    for (int s : steps) r = uint16_t(r | (1u << s));
    return r;
}

constexpr int kPadArpStep = -2;   // an arpeggio's note from a pad: the settings, and a step's length

float note_hz(int note) { return 440.0f * enaga::dsp::semitones(float(note - 69)); }

// The pad's and the piano's instruments that a WindVoice plays (the others: -1).
constexpr int kPadWinds[kPadModelCount] = {-1, kStrings, kCello, kOrgan, kChoir, kFlute, kShaku, kClarinet, kOboe, kSax, -1};

}  // namespace

Groove::Groove() {
    __builtin_memset(song_v_, kNoMovement, sizeof song_v_);
    for (int l = 0; l < kStripLanes; l++) strip_val_[l] = int8_t(strip_start(l));   // (FREQUENCE wide open)
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int p = 0; p < kParamCount; p++) {
                param_[t][r][p] = int8_t(kParamStart[t][p]);
                for (int st = 0; st < kMaxSteps; st++) pat_->movement_[t][r][p][st] = int8_t(kNoMovement);
            }
    for (int r = 0; r < kRows; r++) {
        for (int k = 0; k < kExtPages; k++) pat_->ext_count_[r][k] = kSteps;
        for (int p = 0; p < kParamCount; p++)
            for (int st = 0; st < kExtSteps; st++) pat_->ext_move_[r][p][st] = int8_t(kNoMovement);
    }
    for (int s = 0; s < kSoundCount; s++) {
        drums_[s].set_sound(Sound(s));
        drums_[s].set_room(drum_ends_[s]), drums_over_[s].set_room(drum_ends_[kSoundCount + s]);
    }
    for (int t = 0; t < kTrackCount; t++) {
        track_volume_[t] = kTrackVolumeStart;
        for (int w = 0; w < kMixCount; w++) clear_mix_movements(t, w);
    }
    for (Later &l : rolls_) l.frames = -1;
    for (Arp &a : arp_seq_) a.frames = -1;
    __builtin_memset(voice_note_, -1, sizeof voice_note_);
    __builtin_memset(midi_note_, -1, sizeof midi_note_);
    for (int t = 0; t < kTrackCount; t++) for (int r = 0; r < kRows; r++) clear_pages(t, r);
    for (int t = 0; t < kTrackCount; t++) {
        set_length(t, kSteps);
        for (int r = 0; r < kRows; r++) pat_->per_bar_[t][r] = kSteps;
    }
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < kSoundSettings; k++) sound_[t][k] = int8_t(kSoundStart[t][k]);
    for (int p = 0; p < kMasterAll; p++) clear_master_movements(p);
    adopt_autos(nullptr);
    adopt_loops(nullptr);
    col_turn(-1);
    for (auto &lane : pat_->synth_mv_)
        for (volatile int8_t &m : lane) m = int8_t(kNoMovement);
    for (auto &lane : pat_->strip_mv_)
        for (volatile int8_t &m : lane) m = int8_t(kNoMovement);
    for (int t = 0; t < kTrackCount; t++) enaga_delay_init(&strip_state_[t].late, strip_late_[t], 1024);
    for (auto &slot : pat_->tone_moves_)
        for (auto &lane : slot)
            for (volatile int8_t &m : lane) m = int8_t(kNoMovement);
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            last_stretch_[t][r] = kSteps;
            for (int b = 0; b < kBars; b++) { pat_->count_[t][r][b] = kSteps; pat_->stretch_[t][r][b] = kSteps; }
        }
    reset_playhead();
    load_default_beat();
}

// A first groove, so PLAY makes music at once: four on the floor, a snare on 2 and 4, eighth-note hats, and a
// bass line on C.
void Groove::load_default_beat() {
    for (int t = 0; t < kTrackCount; t++) clear_track(t);
    pat_->rows_[kDrums][kKick][0] = bits({0, 4, 8, 12});
    pat_->rows_[kDrums][kSnare][0] = bits({4, 12});
    pat_->rows_[kDrums][kHatClosed][0] = bits({0, 2, 4, 6, 8, 10, 12, 14});
    pat_->rows_[kBass][0][0] = bits({0, 3, 8, 11});
    pat_->rows_[kBass][3][0] = bits({6});
    pat_->rows_[kBass][4][0] = bits({14});
}

bool Groove::init() {
    for (int r = 0; r < kRows; r++) {
        samples_[r] = new float[kRecordMaxFrames];
        if (!samples_[r]) return false;
        drums_[r].set_sample(samples_[r], &sample_length_[r]);
        drums_over_[r].set_sample(samples_[r], &sample_length_[r]);
        drums_[r].set_hold(&holds_[r]), drums_over_[r].set_hold(&holds_[r]);
    }
    for (float *&v : voice_) {
        v = new float[kVoiceMaxFrames];
        if (!v) return false;
    }
    for (auto &slot : winds_)                          // each free track's winds (as a pad): blown tubes
        for (WindVoice &w : slot)
            if (!w.init()) return false;
    for (float *&l : loops_) {
        l = new float[kLoopMaxFrames];
        if (!l) return false;
    }
    for (int i = 0; i < kSounds; i++) bare(i, 0);
    if (!echo_fx_.init()) return false;
    reverb_fx_.init();
    reverb_fx_.set(2.2f, 0.45f);
    if (!chip_reverb_.init() || !chip_dub_.init()) return false;
    for (int v = 0; v < 3; v++) if (!chip_blur_[v].init(v)) return false;
#ifndef __TMS320C6X__
    chips::start();                                    // (a PC: the same sums, nothing to wake; the unit's: app.cpp, wake_chips)
#endif
    for (enaga::dsp::Tape &t : lofi_) t.init(0.5f * float(ENAGA_SAMPLE_RATE));   // LOFI's tape at 24 kHz (half the work)
    if (!voice_blur_[0].init() || !voice_blur_[1].init() || !voice_blur_[2].init() || !dub_fx_.init()) return false;
    echo_ready_ = true;
    tape_log_ = new TapePlace[kTapeJobs * uint32_t(kRows)]();
    if (!tape_log_) return false;
    ext_buf_ = new uint8_t[16 + ext_copy(nullptr, true)];
    if (!ext_buf_) return false;
    pattern_bytes_ = pattern_copy(nullptr, true);
    mem_ = new uint8_t[16 + 5 * pattern_bytes_];            // header, 4 blocks, and an empty one to start new ones from
    if (!mem_) return false;
    for (uint32_t i = 0; i < 16 + 4 * pattern_bytes_; i++) mem_[i] = 0;
    // The empty one a new block starts from: the pattern with no notes (the live one, base_, stays as it is).
    __builtin_memcpy(slot(4), &base_, pattern_bytes_);
    pat_ = slot(4);
    for (int t = 0; t < kTrackCount; t++) clear_track(t);
    pat_ = &base_;
    reset_blocks();                                    // block 0 live: base_ copied in
    return true;
}

// The pattern arrays (what differs from block to block) as bytes, one after the other: out of the live arrays into
// the buffer, or from it into them. Returns the size (buffer null: only that).
uint32_t Groove::pattern_copy(uint8_t *buffer, bool out) {
    static_assert(sizeof(Pattern) == sizeof(Pattern::rows_) + sizeof(Pattern::length_) + sizeof(Pattern::per_bar_) + sizeof(Pattern::count_)
                  + sizeof(Pattern::stretch_) + sizeof(Pattern::movement_) + sizeof(Pattern::volume_movement_)
                  + sizeof(Pattern::pan_movement_) + sizeof(Pattern::eq_movement_) + sizeof(Pattern::tone_moves_)
                  + sizeof(Pattern::synth_mv_) + sizeof(Pattern::mute_set_) + sizeof(Pattern::mute_on_)
                  + sizeof(Pattern::master_movement_) + sizeof(Pattern::ext_rows_) + sizeof(Pattern::ext_count_)
                  + sizeof(Pattern::ext_move_) + sizeof(Pattern::strip_mv_) + sizeof(Pattern::page_mv_), "the store's layout: no padding");
    static_assert(sizeof(Pattern) % 4 == 0, "each block 4-byte aligned in the store");
    Pattern *const live = pat_;
    if (buffer && buffer != reinterpret_cast<uint8_t *>(live)) {
        if (out) __builtin_memcpy(buffer, static_cast<const void *>(live), sizeof(Pattern));
        else __builtin_memcpy(static_cast<void *>(live), buffer, sizeof(Pattern));
    }
    if (!out && buffer) {                              // (the live block changed: their files are to be kept again)
        col_changed();
        ext_serial_ = ext_serial_ + 1;
        synth_serial_ = synth_serial_ + 1;
        strip_serial_ = strip_serial_ + 1;
    }
    return uint32_t(sizeof(Pattern));
}

// Just the drums' extra pages, as bytes (as pattern_copy).
uint32_t Groove::ext_copy(uint8_t *buffer, bool out) {
    uint32_t at = 0;
    auto move = [&](volatile void *p, uint32_t n) {
        volatile uint8_t *v = static_cast<volatile uint8_t *>(p);
        if (buffer) {
            uint8_t *b = buffer + at;
            if (out) for (uint32_t i = 0; i < n; i++) b[i] = v[i];
            else for (uint32_t i = 0; i < n; i++) v[i] = b[i];
        }
        at += n;
    };
    move(pat_->ext_rows_, sizeof pat_->ext_rows_);
    move(pat_->ext_count_, sizeof pat_->ext_count_);
    move(pat_->ext_move_, sizeof pat_->ext_move_);
    return at;
}

void Groove::ext_flush() {
    if (!ext_buf_) return;
    ext_buf_[0] = 'D', ext_buf_[1] = 'R', ext_buf_[2] = 'M', ext_buf_[3] = 'X';
    ext_copy(ext_buf_ + 16, true);
}

bool Groove::ext_adopt() {
    if (!ext_buf_ || ext_buf_[0] != 'D' || ext_buf_[1] != 'R' || ext_buf_[2] != 'M' || ext_buf_[3] != 'X') return false;
    ext_copy(ext_buf_ + 16, false);
    return true;
}

// The drums' extra pages empty (a song without any kept).
void Groove::reset_ext() {
    for (int r = 0; r < kRows; r++) {
        for (int k = 0; k < kExtPages; k++) { pat_->ext_rows_[r][k] = 0; pat_->ext_count_[r][k] = kSteps; }
        for (int p = 0; p < kParamCount; p++)
            for (int st = 0; st < kExtSteps; st++) pat_->ext_move_[r][p][st] = int8_t(kNoMovement);
    }
}

uint8_t *Groove::block_memory() { return mem_; }
uint32_t Groove::block_bytes() const { return 16 + 4 * pattern_bytes_; }

static void split_octaves(const volatile uint16_t rows[kRows][kBars], volatile int8_t moves[kRows][kParamCount][kMaxSteps],
                          volatile int8_t pages[kRows][kPageLanes][kMaxSteps]);   // (version 34)
// BEGAIE before version 34, on SPLIT and on the LOOPER: the same cut, in the middle of its place among the 6 choices.
static int split_cut(int v) { return v == kNoMovement || v <= 0 ? v : Groove::choice_middle(1 + int(float(v) * (4.0f / float(kAmountMax)) + 0.5f), Groove::kStutterChoices); }
static int loop_cut(int v) {
    if (v == kNoMovement || v <= 0) return v;
    const int t = (v * 10 + kAmountMax / 2) / kAmountMax;
    return Groove::choice_middle(((t < 1 ? 1 : t) + 1) / 2, Groove::kStutterChoices);
}
// RYTHME ARP before it was a time (0: the chord at once, then 8 (1 - v / 127)^2 steps between two notes): the place nearest.
static int new_arp(int v) {
    if (v == kNoMovement) return v;
    const float slow = 1.0f - float(v < 0 ? 0 : v) * (1.0f / float(kSoundMax)), steps = 8.0f * slow * slow;
    const int last = Groove::kArpMarkAt[Groove::kArpMarks - 1];
    int best = 0;
    float off = 100.0f;
    for (int n = 0; n <= last; n++) {
        const float d = Groove::arp_steps(n) - steps, a = d < 0.0f ? -d : d;
        if (a < off) off = a, best = n;
    }
    return best;
}
// The knobs kept beside the song by an older EasyDAW (strip_memory(), its song just loaded): RYTHME ARP as a time, and the
// chord it played at 0 kept (ARPEGE off there); SPLIT's VOIX ROBOT, which was its SON 3, as the LOOPER's (-64..64).
void Groove::old_strip() {
    for (int t = 0; t < kTrackCount; t++) {
        const int l = strip_lane(t, kArpSpeed);
        if (melodic_slot(t) < 0) continue;
        int8_t *moves = strip_buf_ + kStripLanes + l * kMaxSteps;
        bool moving = false;
        for (int st = 0; st < kMaxSteps; st++) moving |= moves[st] != kNoMovement, moves[st] = int8_t(new_arp(moves[st]));
        if (strip_buf_[l] <= 0 && !moving) {
            if (paged(t)) {
                for (int r = 0; r < kRows; r++) set_param(t, r, kFx2, 0);
                for (int st = 0; st < kMaxSteps; st++) clear_movement(t, 0, kFx2, st);
            }
            strip_buf_[l] = kArpBefore;
        } else {
            strip_buf_[l] = int8_t(new_arp(strip_buf_[l]));
        }
    }
    strip_buf_[strip_lane(kVoice, kRobotVoice)] = int8_t(sound_[kVoice][2] - 64);
    sound_[kVoice][2] = 64;
    strip_buf_[kStripMark] = 1;
}

void Groove::widen_strip(int8_t *strip, int before) {
    const int was = old_strip_lanes(before);
    for (int i = was * kMaxSteps; i-- > 0;) strip[kStripLanes + i] = strip[was + i];
    for (int l = was; l < kStripLanes; l++) strip[l] = int8_t(strip_start(l));
    for (int i = kStripLanes + was * kMaxSteps; i < int(strip_bytes()); i++) strip[i] = int8_t(kNoMovement);
    for (int t = 0; t < kTrackCount; t++)
        for (int k : {int(kDuck), int(kHache)}) {
            const int l = strip_lane(t, k);
            strip[l] = int8_t(new_strip(t, k, strip[l]));
            for (int st = 0; st < kMaxSteps; st++) { int8_t &m = strip[kStripLanes + l * kMaxSteps + st]; m = int8_t(new_strip(t, k, m)); }
        }
}

void Groove::widen_blocks(int before) {
    col_changed();
    const uint32_t now = pattern_bytes_, was = old_pattern_bytes(before), pages = before <= kStripOlder ? uint32_t(sizeof pat_->page_mv_) : 0, head = was - pages;
    for (int b = 3; b >= 0; b--) {                     // (last first, each from its end: it moves up)
        uint8_t *from = mem_ + 16 + uint32_t(b) * was, *to = mem_ + 16 + uint32_t(b) * now;
        for (uint32_t i = pages; i-- > 0;) to[now - pages + i] = from[head + i];
        for (uint32_t i = head; i-- > 0;) to[i] = from[i];
        for (uint32_t i = head; i < now - pages; i++) to[i] = uint8_t(int8_t(kNoMovement));
        if (before <= kStripOlder + 1)                 // (PISTE there)
            for (int t = 0; t < kTrackCount; t++)
                for (int k : {int(kDuck), int(kHache)})
                    for (int st = 0; st < kMaxSteps; st++) { volatile int8_t &m = slot(b)->strip_mv_[strip_lane(t, k)][st]; m = int8_t(new_strip(t, k, m)); }
        if (before <= kStripOlder) continue;
        for (int t = 0; t < kTrackCount; t++)
            if (paged(t)) split_octaves(slot(b)->rows_[t], slot(b)->movement_[t], slot(b)->page_mv_[melodic_slot(t)]);
        for (int r = 0; r < kRows; r++)
            for (int st = 0; st < kMaxSteps; st++) {
                slot(b)->movement_[kVoice][r][kFx1][st] = int8_t(split_cut(slot(b)->movement_[kVoice][r][kFx1][st]));
                slot(b)->movement_[kVoice3][r][kFx2][st] = int8_t(loop_cut(slot(b)->movement_[kVoice3][r][kFx2][st]));
            }
        for (int t = 0; before == kStripOlder + 1 && t < kTrackCount; t++)
            for (int st = 0; melodic_slot(t) >= 0 && st < kMaxSteps; st++) {
                volatile int8_t &m = slot(b)->strip_mv_[strip_lane(t, kArpSpeed)][st];
                m = int8_t(new_arp(m));
            }
    }
}

void Groove::restore_store(const uint8_t *old, bool blocks) {
    if (!mem_ || old[4] >= kBlocks) return;
    const uint8_t *live = old + 16 + uint32_t(old[4]) * pattern_bytes_;
    if (!blocks) { pattern_copy(const_cast<uint8_t *>(live), false); return; }
    park_blocks();
    __builtin_memcpy(mem_, old, block_bytes());
    __builtin_memcpy(static_cast<void *>(&base_), live, pattern_bytes_);   // (adopt_blocks puts it in the live block's place)
    if (!adopt_blocks()) reset_blocks();
    serial_ = serial_ + 1;
}

// The live block into its place in the store, and the other way: one block now plays (audio context while playing).
void Groove::swap_to(int block) {
    if (!mem_ || block < 0 || block >= kBlocks || block == live_ || pat_ != slot(live_)) return;
    pat_ = slot(block);                                // (nothing copied: the live pattern is the block's own)
    block_tone_[live_][0] = master_[kMasterScale], block_tone_[live_][1] = master_[kMasterKey];   // GAMME, TONALITE: the block's own
    if (!((tone_set_ >> block) & 1)) block_tone_[block][0] = master_[kMasterScale], block_tone_[block][1] = master_[kMasterKey], tone_set_ |= uint8_t(1u << block), __builtin_memcpy(perso_[block], perso_[live_], sizeof perso_[0]);
    master_[kMasterScale] = block_tone_[block][0];
    master_[kMasterKey] = block_tone_[block][1];
    col_changed();
    ext_serial_ = ext_serial_ + 1;
    synth_serial_ = synth_serial_ + 1;
    strip_serial_ = strip_serial_ + 1;
    live_ = uint8_t(block);
    leaves_ = false;
    used_ = true;
    serial_ = serial_ + 1;
}
void Groove::flush_block() {
    if (!mem_) return;                                 // (the live pattern is in its place already)
    mem_[0] = 'B', mem_[1] = 'L', mem_[2] = 'O', mem_[3] = 'C', mem_[4] = uint8_t(live_);
    mem_[5] = uint8_t(mask_);
    block_tone_[live_][0] = master_[kMasterScale], block_tone_[live_][1] = master_[kMasterKey];   // each block's GAMME, TONALITE
    for (int b = 0; b < kBlocks; b++) mem_[6 + b * 2] = uint8_t(block_tone_[b][0]), mem_[7 + b * 2] = uint8_t(block_tone_[b][1]);
    mem_[14] = 'T', mem_[15] = tone_set_;
}
void Groove::tone_into(int b, int from) {
    const bool own = (tone_set_ >> from) & 1;
    const int8_t scale = from == live_ || !own ? master_[kMasterScale] : block_tone_[from][0];
    const int8_t key = from == live_ || !own ? master_[kMasterKey] : block_tone_[from][1];
    block_tone_[b][0] = scale, block_tone_[b][1] = key, tone_set_ |= uint8_t(1u << b);
    const int pads = own ? from : live_;               // (its PERSO too)
    if (b != pads) {
        __builtin_memcpy(perso_[b], perso_[pads], sizeof perso_[0]);
        pads_serial_ = pads_serial_ + 1;
    }
    if (b == live_) { master_[kMasterScale] = scale; master_[kMasterKey] = key; }
}
void Groove::select_block(int b) { swap_to(b); }

bool Groove::toggle_block(int b) {
    if (b < 0 || b >= kBlocks) return false;
    if (block_enabled(b) && blocks_enabled() <= 1) return false;
    mask_ = uint8_t(mask_ ^ (1u << b));
    if (b == live_) leaves_ = !block_enabled(b);           // (one off chosen by hand goes round, to be made: only one turned off is left)
    if (block_enabled(b) && !((tone_set_ >> b) & 1)) tone_into(b, live_);   // a new block: the tone it is made from
    used_ = true;
    serial_ = serial_ + 1;
    return true;
}

bool Groove::copy_block(int from, int to) {
    col_changed();
    if (!mem_ || from < 0 || to < 0 || from >= kBlocks || to >= kBlocks || from == to) return false;
    if (to == live_ && enaga::clock::running()) return false;
    flush_block();
    __builtin_memcpy(static_cast<void *>(slot(to)), static_cast<const void *>(slot(from)), pattern_bytes_);
    __builtin_memcpy(nudge_store_[to], nudge_store_[from], sizeof nudge_store_[0]);   // (DECALE too)
    nudge_serial_ = nudge_serial_ + 1;
    tone_into(to, from);                               // (GAMME, TONALITE too)
    if (to == live_) {
        ext_serial_ = ext_serial_ + 1;
        synth_serial_ = synth_serial_ + 1;
        strip_serial_ = strip_serial_ + 1;
    }
    mask_ = uint8_t(mask_ | (1u << to));
    used_ = true;
    serial_ = serial_ + 1;
    return true;
}

// A song with one block: the others empty. (Loading a song first.)
void Groove::reset_blocks() {
    col_changed();
    if (!mem_) return;
    if (live_ != 0) __builtin_memcpy(nudge_store_[0], nudge_store_[live_], sizeof nudge_store_[0]);   // (DECALE: the live one's)
    for (int b = 1; b < kBlocks; b++) __builtin_memset(nudge_store_[b], 0, sizeof nudge_store_[b]);
    nudge_serial_ = nudge_serial_ + 1;
    if (live_ != 0) __builtin_memcpy(perso_[0], perso_[live_], sizeof perso_[0]);   // (PERSO too)
    __builtin_memset(perso_[1], 0, (kBlocks - 1) * sizeof perso_[0]);
    live_ = 0;
    mask_ = 1;
    pending_ = 255;
    tone_set_ = 1;                                     // (the other blocks take the live one's when made)
    used_ = false;
    if (pat_ != slot(0)) {                           // block 0: the live pattern, as it is
        __builtin_memcpy(static_cast<void *>(slot(0)), static_cast<const void *>(pat_), pattern_bytes_);
        pat_ = slot(0);
    }
    flush_block();
    for (int b = 1; b < kBlocks; b++) rest(), __builtin_memcpy(static_cast<void *>(slot(b)), static_cast<const void *>(slot(4)), pattern_bytes_);
}

// Before the store is read from the card: the live pattern aside (base_), so the file can't overwrite what plays.
uint8_t *Groove::park_blocks() {
    if (!mem_) return nullptr;
    if (pat_ != &base_) {
        __builtin_memcpy(static_cast<void *>(&base_), static_cast<const void *>(pat_), pattern_bytes_);
        pat_ = &base_;
    }
    return mem_;
}

// The header: 'B','L','O','C', then the live block, which are on. (The live block's own pattern is the song file's.)
bool Groove::adopt_blocks() {
    col_changed();
    if (!mem_ || mem_[0] != 'B' || mem_[1] != 'L' || mem_[2] != 'O' || mem_[3] != 'C' || mem_[4] >= kBlocks || !(mem_[5] & 15)) return false;
    if (live_ != mem_[4]) __builtin_memcpy(perso_[mem_[4]], perso_[live_], sizeof perso_[0]);   // (the song file's PERSO: the live block's)
    live_ = mem_[4];
    mask_ = mem_[5] & 15;
    if (mem_[14] == 'T') {                             // each block's GAMME, TONALITE (else all the song's)
        for (int b = 0; b < kBlocks; b++) block_tone_[b][0] = int8_t(mem_[6 + b * 2]), block_tone_[b][1] = int8_t(mem_[7 + b * 2]);
        tone_set_ = mem_[15] & 15;
        master_[kMasterScale] = clamp_master(kMasterScale, block_tone_[live_][0]);
        master_[kMasterKey] = clamp_master(kMasterKey, block_tone_[live_][1]);
    }
    tone_set_ |= uint8_t(1u << live_);
    used_ = true;
    if (pat_ == &base_) __builtin_memcpy(static_cast<void *>(slot(live_)), static_cast<const void *>(&base_), pattern_bytes_);   // the song's own
    else if (pat_ != slot(live_)) __builtin_memcpy(static_cast<void *>(slot(live_)), static_cast<const void *>(pat_), pattern_bytes_);
    pat_ = slot(live_);
    flush_block();
    return true;
}

// The bars of the pattern now: its longest line's.
int Groove::song_bars() const { return song_steps() / kSteps; }
// The blocks that are on, once each: how many bars PLAY takes to come back to its start.
int Groove::round_bars() const {
    int all = 0;
    for (int b = 0; b < kBlocks; b++) if (block_plays(b)) all += bars_of(b);
    return all;
}
void Groove::start_at(int bar) {
    int from = 0;
    pending_ = 255;
    for (int b = 0; b < kBlocks; b++) {
        if (!block_plays(b)) continue;
        const int bars = bars_of(b);
        if (bar < from + bars) { swap_to(b), block_start_ = uint32_t(from); break; }
        from += bars;
    }
    reset_playhead();
}

int Groove::bars_left(int bar) const {
    const int mine = bars_of(live_), in = bar - int(block_start_);
    int left = mine - (in < 0 ? 0 : in % mine);
    for (int b = live_ + 1; b < kBlocks; b++) if (block_plays(b)) left += bars_of(b);
    return left;
}
uint32_t Groove::bar_picture(int track, bool last) const {
    int b = last ? kBlocks - 1 : 0;
    if (last) { while (b > 0 && !block_plays(b)) b--; } else { while (b < kBlocks - 1 && !block_plays(b)) b++; }
    const Pattern *const p = pattern_of(b);
    uint32_t steps = 0;
    for (int r = 0; r < kRows; r++) {
        const int from = settings_row(track, r), per = p->per_bar_[track][from] ? p->per_bar_[track][from] : kSteps;
        int bars = (p->length_[track][from] + per - 1) / per;
        bars = bars < 1 ? 1 : bars > kBars ? kBars : bars;
        steps |= p->rows_[track][r][last ? (bars_of(b) - 1) % bars : 0];
    }
    return steps & 0xffffu;
}

int Groove::song_steps() const {
    int bars = 1;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            if (r != settings_row(t, r)) continue;
            const int b = (length(t, r) + steps_per_bar(t, r) - 1) / steps_per_bar(t, r);
            if (b > bars) bars = b;
        }
    return (bars > kBars ? kBars : bars) * kSteps;
}

int Groove::degree(int track, int row) const {
    const int scale = master_value(kMasterScale);
    if (scale < kScalePerso) return kScales[scale][row];
    const int8_t (*const own)[kRows] = perso_[live_];
    const int by = own[0][row] + (track > kDrums ? own[1 + track][row] : 0);   // (the drums' row: kFromRow)
    return kScales[kPersoFrom][row] + (by < -kPadMoveMax ? -kPadMoveMax : by > kPadMoveMax ? kPadMoveMax : by);
}
int Groove::comb_degree() const {
    const uint32_t notes = comb_scale();
    int left = master_value(kMasterCombNote) + comb_octave(), d = -12;   // (as many notes under its NOTE as in an octave)
    for (;; d++)                                       // (up the notes, octave after octave, to the last one an octave up)
        if ((notes >> ((d + 12) % 12) & 1u) && (left-- <= 0 || d >= 12)) return d;
}
// The GAMME's notes, whatever their octave: a bit a semitone from the song's NOTE (PERSO's pads moved: theirs).
uint32_t Groove::comb_scale() const {
    uint32_t notes = 0;
    for (int r = 0; r < kRows; r++) notes |= 1u << ((degree(-1, r) + 120) % 12);
    return notes;
}

void Groove::start_perso(int scale) {
    if (scale < 0 || scale >= kScaleCount) return;
    for (int r = 0; r < kRows; r++) perso_[live_][0][r] = int8_t(kScales[scale][r] - kScales[kPersoFrom][r]);
    __builtin_memset(perso_[live_][1], 0, sizeof perso_[0] - sizeof perso_[0][0]);
    perso_[live_][kFromRow][0] = int8_t(1 + scale);
    pads_serial_ = pads_serial_ + 1;
}
int Groove::perso_from() const {
    const int kept = perso_[live_][kFromRow][0];
    if (kept > 0 && kept <= kScaleCount) return kept - 1;
    int best = kPersoFrom, most = -1;                  // (made before it was kept: the scale most of its pads are still on)
    for (int i = -1; i < kScaleCount; i++) {
        const int s = i < 0 ? kPersoFrom : i;          // (as many: MAJEUR)
        int on = 0;
        for (int r = 0; r < kRows; r++) on += degree_kept(r) == kScales[s][r];
        if (on > most) most = on, best = s;
    }
    return best;
}
void Groove::perso_back(int row) {
    const int from = perso_from();
    for (int r = 0; r < kRows; r++)
        if (row < 0 || r == row) perso_[live_][0][r] = int8_t(kScales[from][r] - kScales[kPersoFrom][r]);
    perso_[live_][kFromRow][0] = int8_t(1 + from);
    pads_serial_ = pads_serial_ + 1;
}
bool Groove::move_pad(int track, int row, int by) {
    if (track == kDrums || track >= kTrackCount || row < 0 || row >= kRows) return false;
    int8_t (*const own)[kRows] = perso_[live_];
    int8_t &moved = own[track < 0 ? 0 : 1 + track][row];
    const int v = moved + by, all = track < 0 ? v : v + own[0][row];
    if (v < -kPadMoveMax || v > kPadMoveMax || all < -kPadMoveMax || all > kPadMoveMax) return false;
    moved = int8_t(v);
    pads_serial_ = pads_serial_ + 1;
    return true;
}
void Groove::clear_pads(int track) {
    if (track <= kDrums || track >= kTrackCount) return;
    __builtin_memset(perso_[live_][1 + track], 0, sizeof perso_[0][0]);
    pads_serial_ = pads_serial_ + 1;
}
void Groove::clear_pad(int track, int row) {
    if (track <= kDrums || track >= kTrackCount || row < 0 || row >= kRows) return;
    perso_[live_][1 + track][row] = 0;
    pads_serial_ = pads_serial_ + 1;
}
bool Groove::pads_moved(int track) const {
    if (track <= kDrums || track >= kTrackCount) return false;
    for (int r = 0; r < kRows; r++) if (perso_[live_][1 + track][r]) return true;
    return false;
}
void Groove::adopt_pads(const int8_t *kept) {
    for (int b = 0; b < kBlocks; b++) {
        if (b == live_) continue;
        if (kept) __builtin_memcpy(perso_[b], kept + uint32_t(b) * sizeof perso_[0], sizeof perso_[0]);
        else __builtin_memset(perso_[b], 0, sizeof perso_[0]);
    }
}

int Groove::note(int track, int row) const {
    const int above = degree(track, row);
    const int key = key_shift(master_value(kMasterKey)) + master_value(kMasterTranspose);   // HAUTEUR: every note
    switch (kind(track)) {
    case kBass: return 36 + key + above;
    case kPad: return 48 + key + above;
    case kPiano: return 60 + key + above;
    default: return key + above - 12;   // a voice: as before (row 5 at 0 in PENTA MINEUR, DO)
    }
}

int Groove::master_value(int p) const {
    if ((master_hand_on_ >> p) & 1u) return master_of(p, master_hand_[p]);
    const int m = moved_now(kColMaster + p);
    return master_of(p, m != kNoMovement ? m : master_[p]);
}

// ---- The tracks' movements on loops of their own (Loops).
static int8_t clamp_move(int track, int p, int value, int least);
int Groove::lane_of(int t, int kind, int k) const {
    if (t < 0 || t >= kTrackCount || k < 0) return -1;
    switch (kind) {
    case kLoopMix: return k < kMixCount ? mix_col(t, k) : -1;
    case kLoopTone: return k < kToneSettings && tone_slot(t) >= 0 ? kColTone + tone_slot(t) * kToneSettings + k : -1;
    case kLoopSynth: {
        const int lane = k / 16 < (t == kDrums ? kRows : 1) ? synth_lane(t, k / 16, k % 16) : -1;
        return lane < 0 ? -1 : kColSynth + lane;
    }
    case kLoopStrip: return strip_lane(t, k) < 0 ? -1 : strip_auto(strip_lane(t, k));
    case kLoopParam: {
        const int row = k / 16, p = k % 16;
        return row >= kRows || p >= kParamCount || on_notes(t, p) || move_row(t, row, p) != row ? -1 : par_lane(t, row, p);
    }
    default: return -1;
    }
}
int Groove::lane_try(int t, int i, uint16_t *id) const {
    static_assert(kStripAll <= 256 && kMelodicSynth <= 16 && kParamCount <= 16);
    int kind = kLoopMix;
    for (const int n : {int(kMixCount), int(kToneSettings), kRows * 16, 256}) {
        if (i < n) break;
        i -= n, kind++;
    }
    *id = uint16_t(0x8000u | uint32_t(t) << 11 | uint32_t(kind) << 8 | uint32_t(i));
    return lane_of(t, kind, i);
}
// Each lane's place, from the ids; the ones of a track on its blocks: kNotOwn.
void Groove::map_loops() {
    for (int t = 0; t < kTrackCount; t++) {
        const bool own = rounds_.halves[t] != 0;
        uint16_t id;
        for (int i = 0; i < kLaneTries; i++)
            if (const int lane = lane_try(t, i, &id); lane >= 0) lane_slot_[lane] = own ? kNoSlot : kNotOwn;
    }
    for (int s = 0; s < kLoopSlots; s++) {
        const int id = rounds_.id[s], t = id >> 11 & 15, lane = id ? lane_of(t, id >> 8 & 7, id & 255) : -1;
        if (lane < 0) rounds_.id[s] = 0;
        else if (rounds_.halves[t] || (rounds_.apart[s] & kApartHalves)) lane_slot_[lane] = uint8_t(s);
        if (lane < 0) rounds_.apart[s] = 0;
    }
    lanes_apart();
    uint8_t own = 0;
    for (int t = 0; t < kTrackCount; t++) own = uint8_t(own | (rounds_.halves[t] ? 1u << t : 0u));
    own_loops_ = own;
    be_special();
}
void Groove::lanes_apart() {
    uint8_t apart = 0, fresh = 0;
    for (int s = 0; s < kLoopSlots; s++) {
        const int t = rounds_.id[s] >> 11 & 15, own = rounds_.id[s] ? rounds_.apart[s] : 0;
        if (own & kFresh) fresh = uint8_t(fresh | 1u << t);
        if (!(own & kApartHalves)) continue;
        apart = uint8_t(apart | 1u << t);
        slot_at_[s] = master_head_ >= 0 ? uint8_t(loop_count_ % uint32_t((own & kApartHalves) * kHalf)) : uint8_t(0);
    }
    fresh_ = fresh;
    apart_ = apart;
    be_special();
}
void Groove::not_fresh(int t) {
    for (int s = 0; s < kLoopSlots; s++) {
        if (!rounds_.id[s] || (rounds_.id[s] >> 11 & 15) != t || !(rounds_.apart[s] & kFresh)) continue;
        if (rounds_.apart[s] &= uint8_t(~kFresh); !rounds_.apart[s]) rounds_.id[s] = 0;   // (no use any more)
    }
    fresh_ = uint8_t(fresh_ & ~(1u << t));
    loops_changed();
}
// (full: one kept only for a curve that would leave its blocks again)
int Groove::free_place(int from) {
    for (int s = from; s < kLoopSlots; s++) if (!rounds_.id[s]) return s;
    for (int s = 0; s < kLoopSlots; s++)
        if (rounds_.apart[s] == kFresh && !own_loop(rounds_.id[s] >> 11 & 15)) { rounds_.id[s] = 0, rounds_.apart[s] = 0; return s; }
    return kLoopSlots;
}
uint32_t Groove::loops_heard(uint32_t tracks) const {
    uint32_t found = 0;
    if (has_autos()) found |= 1u << (autos_.halves > 0 ? autos_.halves - 1 : 0);
    for (int p = 0; p < kMasterAll; p++) if (auto_apart(p) && has_master_movements(p)) found |= 1u << (auto_apart(p) - 1);
    for (int t = 0; t < kTrackCount; t++) if ((tracks >> t & 1u) && rounds_.halves[t]) found |= 1u << (rounds_.halves[t] - 1);
    for (int s = 0; s < kLoopSlots; s++) {
        const int own = rounds_.id[s] && !(rounds_.apart[s] & kEmpty) ? rounds_.apart[s] & kApartHalves : 0;
        if (own && (tracks >> (rounds_.id[s] >> 11 & 15) & 1u)) found |= 1u << (own - 1);
    }
    return found;
}
void Groove::adopt_loops(const Loops *kept) {
    own_loops_ = 0;
    apart_ = 0;
    be_special();                      // (the sound reads the blocks' meanwhile)
    for (int l = 0; l < kAutoLaneCount; l++) lane_slot_[l] = kNotOwn;
    const bool good = kept && (kept->mark == 'R' || kept->mark == 'Q' || kept->mark == 'P'), before = good && kept->mark == 'P';   // (P: new_strip)
    if (good) __builtin_memcpy(static_cast<void *>(&rounds_), kept, kLoopsBefore);
    for (int s = 0; s < kLoopSlots; s++) {
        const int own = good && kept->mark == 'R' ? kept->apart[s] : 0;
        rounds_.apart[s] = uint8_t((own & kApartHalves) <= kAutoHalves ? own : 0);
    }
    if (!good) {
        for (int8_t &h : rounds_.halves) h = 0;
        for (uint16_t &i : rounds_.id) i = 0;
        rounds_.stale = 0xff;
        __builtin_memset(&rounds_.mv[0][0], kNoMovement, sizeof rounds_.mv);
    }
    rounds_.mark = 'R';
    for (int8_t &h : rounds_.halves) if (h < 0 || h > kAutoHalves) h = 0;
    for (int t = 0; t < kTrackCount; t++) loop_at_[t] = 0;
    for (int s = 0; s < kLoopSlots; s++) {             // (what a file may hold: within each setting's range)
        const int id = rounds_.id[s], t = id >> 11 & 15, kind = id >> 8 & 7, k = id & 255;
        if (!id || lane_of(t, kind, k) < 0) continue;
        for (int st = 0; st < kAutoSteps; st++) {
            int8_t &m = rounds_.mv[st][s];
            if (m == kNoMovement) continue;
            if (before && kind == kLoopStrip) m = int8_t(new_strip(t, k, m));
            if (kind == kLoopMix) m = int8_t(m < kMixMin[k] ? kMixMin[k] : m > kMixMax[k] ? kMixMax[k] : m);
            else if (kind == kLoopTone) m = int8_t(clamp_tone(k, m));
            else if (kind == kLoopSynth) m = int8_t(m < synth_min(t, k % 16) ? synth_min(t, k % 16) : m > synth_max(t, k % 16) ? synth_max(t, k % 16) : m);
            else if (kind == kLoopStrip) m = int8_t(strip_clamp(strip_lane(t, k), m));
            else m = clamp_move(t, k % 16, m, param_min(t, k % 16));
        }
    }
    loops_full_ = false;
    map_loops();
    loops_changed();
    col_changed();
}
// A pattern's movement at a 16th of its block, from the playhead of the setting's own row (its bars, its steps a bar).
int8_t Groove::raw_at(const Pattern *p, int t, int lane, int step16) const {
    if (lane < kParLane) return raw_lane(p, lane)[step16 % kMaxSteps];
    const int row = (lane - kParLane) / kParamCount % kRows, param = (lane - kParLane) % kParamCount;
    const int long_ = p->length_[t][row], bars = long_ <= kSteps ? 1 : (long_ + kSteps - 1) / kSteps, b = step16 / kSteps % bars;
    const int wide = p->stretch_[t][row][b] ? p->stretch_[t][row][b] : kSteps, j = step16 % kSteps * wide / kSteps;
    if (t == kDrums && j >= kSteps) return p->ext_move_[row][param][(b * 3 + j / kSteps - 1) * kSteps + j % kSteps];
    const int n = p->count_[t][row][b] ? p->count_[t][row][b] : kSteps;
    return raw_lane(p, lane)[b * kSteps + j % n % kSteps];
}
void Groove::put_in_block(int block, int lane, int step, int v) {
    if (lane < 0 || step < 0) return;
    Pattern *const p = pattern_of(block);
    if (step < kMaxSteps) const_cast<volatile int8_t *>(raw_lane(p, lane))[step] = int8_t(v);
    else if (lane >= kParLane && step < kStepIds) {
        const int row = (lane - kParLane) / kParamCount % kRows, param = (lane - kParLane) % kParamCount;
        p->ext_move_[row][param][step - kMaxSteps] = int8_t(v);
        ext_serial_ = ext_serial_ + 1;
    }
    synth_serial_ = synth_serial_ + 1;
    strip_serial_ = strip_serial_ + 1;
    col_changed();
}
void Groove::take_blocks(int s, int t, int lane, uint16_t id) {
    for (int st = 0; st < kAutoSteps;)
        for (int b = 0; b < kBlocks && st < kAutoSteps; b++) {
            if (!block_enabled(b)) continue;
            const Pattern *const from = pattern_of(b);
            for (int k = 0; k < bars_of(b) * kSteps && st < kAutoSteps; k++, st++) rounds_.mv[st][s] = raw_at(from, t, lane, k);
        }
    rounds_.id[s] = id;
}
// One curve's own loop (Loops::apart), 0: its track's again. From the blocks: what they have of it along, unless it was taken before and
// they weren't changed since.
bool Groove::set_lane_apart(int t, int lane, int halves) {
    if (lane < 0 || halves < 0 || halves > kAutoHalves || halves == lane_apart(lane)) return true;
    int s = lane_slot_[lane];
    if (s == kNoSlot || (s == kNotOwn && halves == 0)) return true;
    if (s == kNotOwn) {
        uint16_t id = 0;
        for (int i = 0; i < kLaneTries && lane_try(t, i, &id) != lane; i++) {}
        for (s = 0; s < kLoopSlots && rounds_.id[s] != id; s++) {}
        if (s == kLoopSlots || !((rounds_.apart[s] & kFresh) || !(rounds_.stale >> t & 1u))) {
            if (s == kLoopSlots) s = free_place();
            if (s == kLoopSlots) { loops_full_ = true; return false; }
            take_blocks(s, t, lane, id);
            rounds_.apart[s] = kFresh;
        }
    }
    rounds_.apart[s] = uint8_t((rounds_.apart[s] & ~kApartHalves) | halves);
    lanes_apart();                                     // (where it is, before the way to it)
    asm volatile("" ::: "memory");
    lane_slot_[lane] = uint8_t(halves || own_loop(t) ? s : int(kNotOwn));
    if (!halves && (rounds_.apart[s] & kEmpty)) {      // (nothing in it: its place given back)
        lane_slot_[lane] = own_loop(t) ? kNoSlot : kNotOwn;
        asm volatile("" ::: "memory");
        rounds_.id[s] = 0, rounds_.apart[s] = 0;
    }
    if (lane >= kColAll && lane < kParLane) own_changed();
    loops_changed();
    col_changed();
    return true;
}
void Groove::set_track_halves(int t, int halves, void (*rest)(void *), void *of) {
    if (t < 0 || t >= kTrackCount || halves < 0 || halves > kAutoHalves || halves == rounds_.halves[t]) return;
    if (!rounds_.halves[t] && ((rounds_.stale >> t) & 1u)) {   // what was heard goes on: the blocks on, one after the other, all along
        for (int s = 0; s < kLoopSlots; s++) if (rounds_.id[s] && (rounds_.id[s] >> 11 & 15) == t && !(rounds_.apart[s] & kApartHalves)) rounds_.id[s] = 0, rounds_.apart[s] = 0;
        int s = 0;
        for (int i = 0; i < kLaneTries; i++) {
            uint16_t id;
            if (rest && i % 32 == 0) rest(of);         // (the sound still reads the blocks': nothing is mapped yet)
            const int lane = lane_try(t, i, &id);
            if (lane < 0 || lane_own(lane)) continue;  // (one on its own already stays so)
            bool any = false;
            for (int b = 0; b < kBlocks && !any; b++)
                any = block_enabled(b) && lane_moves(pattern_of(b), t, lane);
            if (!any) continue;
            s = free_place(s);
            if (s == kLoopSlots) { loops_full_ = true; break; }
            take_blocks(s, t, lane, id);
            if (rest) rest(of);
        }
        rounds_.stale = uint8_t(rounds_.stale & ~(1u << t));
    }
    if (halves) loop_at_[t] = master_head_ >= 0 ? uint8_t(loop_count_ % uint32_t(halves * kHalf)) : uint8_t(0);
    if (rounds_.halves[t] == 0 || halves == 0) {
        rounds_.halves[t] = int8_t(halves);
        map_loops();
        col_changed();
    } else rounds_.halves[t] = int8_t(halves);
    loops_changed();
}
// On its step each time the loop comes round, up to the longest, as record_auto; a grid's step: each round of the block's steps.
void Groove::loop_write(int t, int lane, int step, int v) {
    if (lane < 0 || !lane_own(lane)) return;
    const int loop = loop_steps(t, lane);
    int s = lane_slot_[lane];
    if (s == kNoSlot) {
        if (v == kNoMovement) return;
        s = free_place();
        if (s == kLoopSlots) { loops_full_ = true; return; }
        uint16_t id = 0;
        int i = 0;
        while (i < kLaneTries && lane_try(t, i, &id) != lane) i++;
        if (i == kLaneTries) return;
        for (int st = 0; st < kAutoSteps; st++) rounds_.mv[st][s] = int8_t(kNoMovement);
        rounds_.id[s] = id, rounds_.apart[s] = 0;
        asm volatile("" ::: "memory");                 // (audio() may read between: the place first, then the way to it)
        lane_slot_[lane] = uint8_t(s);
    }
    if (v != kNoMovement && (rounds_.apart[s] & kEmpty)) rounds_.apart[s] = uint8_t(rounds_.apart[s] & ~kEmpty);
    const auto put = [&](int at) {
        for (int st = at; st < kAutoSteps; st += loop) rounds_.mv[st][s] = int8_t(v);
        if (at == loop_step(t, lane) && col_head_ >= 0 && lane < kColAll) col_[lane] = int8_t(v);
    };
    if (step < kTile) { if (step - kExact < loop) put(step - kExact); }
    else {
        const int round = song_steps(), at = (step - kTile) % (loop < round ? loop : round);
        for (int st = at; st < loop; st += round) put(st);
    }
    if (lane >= kColAll && lane < kParLane) own_changed();
    moved_lane(lane);
    loops_changed();
}
void Groove::loop_clear(int t, int lane) {
    if (lane_slot_[lane] >= kNoSlot) return;
    const int s = lane_slot_[lane];
    if (!own_loop(t)) {                                // (one on its own over the blocks: it stays there, empty)
        rounds_.apart[s] = uint8_t((rounds_.apart[s] & kApartHalves) | kEmpty);
        for (int st = 0; st < kAutoSteps; st++) rounds_.mv[st][s] = int8_t(kNoMovement);
    } else {
        lane_slot_[lane] = kNoSlot;
        asm volatile("" ::: "memory");
        rounds_.id[s] = 0, rounds_.apart[s] = 0;
        lanes_apart();
        loops_full_ = false;
    }
    if (lane >= kColAll && lane < kParLane) own_changed();
    loops_changed();
    col_changed();
}
bool Groove::lane_moves(const Pattern *p, int t, int lane) const {
    return any_moved(raw_lane(p, lane), kMaxSteps) ||
           (t == kDrums && lane >= kParLane && any_moved(p->ext_move_[(lane - kParLane) / kParamCount % kRows][(lane - kParLane) % kParamCount], kExtSteps));
}

// ---- How much the automations move (set_dose).
// DUB (0 to Dub::kMost) as its middle is worked out, within a byte.
constexpr int kDubMiddle = 32;
static int dub_middle(int byte) { return Dub::from_byte(byte) - kDubMiddle; }
__attribute__((noinline)) int Groove::closer(int lane, int m, bool before) const {
    const bool own = lane_slot_[lane] != kNotOwn || (autos_.halves && uint32_t(lane - kColMaster) < uint32_t(kMasterAll));
    const Middles &all = middles_[own ? int(kOwnMiddles) : int(before ? col_block_was_ : col_block_)];
    const int slot = all.slot[lane];
    if (slot == 0 || in_hand(lane)) return m;
    const Middle &c = all.m[slot - 1];
    if (m == kNoMovement) m = c.base;                  // (the steps it leaves to the setting move with it)
    if (c.how & kMiddleChoice) return 2 * dose_ >= kDoseAll ? m : int(c.at);
    const bool dub = lane == kColMaster + kMasterDub;
    if (dub) m = dub_middle(m);
    if (c.how & kMiddleFold) m = unfold(m);
    const int d = m - c.at, dose = dose_;
    int v;
    if (dose <= kDoseAll) v = c.at + ((d * dose + kDoseAll / 2) >> 8);
    else {                                             // x + a x (1 - x), x its place between the middle (0) and its end (1)
        const int size = d < 0 ? -d : d, end = d < 0 ? c.down : c.up;
        const int near = size >= end ? 256 : (size * (d < 0 ? c.by_down : c.by_up)) >> 8;
        const int x = near + (((near * (256 - near)) >> 8) * (2 * (dose - kDoseAll)) >> 8), out = ((x < 256 ? x : 256) * end + 128) >> 8;
        v = d < 0 ? c.at - out : c.at + out;
    }
    return dub ? Dub::byte_of(v + kDubMiddle) : (c.how & kMiddleFold) ? unfold(v) : v;
}
// One lane's middle in a block (row), or on its own loop: its mean, step by step, and how far it goes on either side.
void Groove::settle_lane(int row, int t, int lane, int id) {
    Middles &all = middles_[row];
    const bool own = row == kOwnMiddles, song = t == kTrackCount;
    const int kind = song ? -1 : id >> 8 & 7, k = song ? lane - kColMaster : id & 255, at = lane_slot_[lane];
    const Pattern *const p = own ? pat_ : pattern_of(row);
    const bool moves = own ? (song ? autos_.halves != 0 : at < kNoSlot) : lane_moves(p, t, lane);
    int slot = all.slot[lane];
    if (!moves) {
        if (slot) all.slot[lane] = 0, all.m[slot - 1].how = 0;
        return;
    }
    Middle c = {0, 0, 0, 0, kMiddleUsed, 0, 0};
    int base = 0;
    bool choice = false;
    switch (kind) {
    case -1: base = master_[k], choice = k == kMasterScale || k == kMasterKey || k == kMasterCombNote; break;
    case kLoopMix: base = mix(t, k); break;
    case kLoopTone: base = tone(t, k); break;
    case kLoopSynth: base = synth_get(t, k / 16, k % 16); if (wah_sweep(t, k % 16)) c.how |= kMiddleFold; break;
    case kLoopStrip: base = strip_get(t, k), choice = strip_choice(k); break;
    default: base = param(t, k / 16, k % 16), choice = k % 16 == kReverse || (t == kVoice && k % 16 == kFx1) || (t == kVoice3 && k % 16 == kFx2);
    }
    const bool dub = song && k == kMasterDub;
    if (kind == kLoopStrip && t == kDrums)
        for (const int p : {int(kEcho), int(kReverb), int(kFilter), int(kFx1), int(kFx2)}) if (kit_move(p) == k) base = kit_[p];   // (kept there)
    const bool fold = (c.how & kMiddleFold) != 0;
    const int steps = own ? (song ? master_steps(k) : loop_steps(t, lane)) : bars_of(row) * kSteps;
    uint16_t times[256] = {};
    int sum = 0, low = 127, high = -128, most = 0;
    bool any = false;
    for (int st = 0; st < steps; st++) {
        int m = own ? (song ? autos_.mv[st][k] : rounds_.mv[st][at]) : raw_at(p, song ? 0 : t, lane, st);
        any = any || m != kNoMovement;
        if (m == kNoMovement) m = base;
        if (fold) m = unfold(m);
        if (dub) m = dub_middle(m);
        sum += m, low = m < low ? m : low, high = m > high ? m : high;
        if (++times[m + 128] > times[most]) most = m + 128;
    }
    if (!any) {
        if (slot) all.slot[lane] = 0, all.m[slot - 1].how = 0;
        return;
    }
    const int twice = 2 * sum + steps, mean = twice >= 0 ? twice / (2 * steps) : -((2 * steps - 1 - twice) / (2 * steps));
    if (choice) c.how |= kMiddleChoice;
    c.at = int8_t(choice ? most - 128 : mean), c.base = int8_t(base);
    c.up = uint8_t(high - c.at), c.down = uint8_t(c.at - low);
    c.by_up = uint16_t(c.up > 1 ? 65536 / c.up : 65535), c.by_down = uint16_t(c.down > 1 ? 65536 / c.down : 65535);
    if (!slot) {
        for (slot = 1; slot <= kMiddles && all.m[slot - 1].how; slot++) {}
        if (slot > kMiddles) return;                   // (more than can be: it plays as recorded)
    }
    all.m[slot - 1] = c;
    asm volatile("" ::: "memory");
    all.slot[lane] = uint8_t(slot);
}
// One drum a pass: its recorded sound as it is heard now, if TENUE holds it.
void Groove::settle_holds() {
    const int r = holds_at_ = (holds_at_ + 1) % kRows;
    if (sample_length_[r] <= 1 || wear_on_[r] || (at_rest(strip_lane(kDrums, kDrumBody + r * 2 + 1)) && at_rest(strip_lane(kDrums, kKitBody + 1)))) return;
    const uint32_t n = sample_length_[r];
    int from = strip_get(kDrums, kDrumCut + r * 2), to = strip_get(kDrums, kDrumCut + r * 2 + 1);
    if (from > to) { const int c = from; from = to, to = c; }
    HoldOf &of = hold_of_[r];
    if (of.x == worn_[r] && of.frames == n && of.from == from && of.to == to) return;
    of.x = worn_[r], of.from = int8_t(from), of.to = int8_t(to);
    of.frames = n;
    const uint32_t a = uint32_t(float(n - 1) * float(from + kSoundMax) * (1.0f / float(2 * kSoundMax))), b = uint32_t(float(n - 1) * float(to + kSoundMax) * (1.0f / float(2 * kSoundMax)));
    HoldLoop found = hold_place(worn_[r] + a, b - a, breathe_now);
    const uint32_t end = found.to ? found.to + a : 0;
    found.from += a, found.to = 0;
    volatile uint32_t &there = holds_[r].to;           // (0 while the rest changes: a hit now isn't held)
    there = 0;
    asm volatile("" ::: "memory");
    holds_[r] = found;
    asm volatile("" ::: "memory");
    if (of.frames == n) there = end;
}
void Groove::settle_some() {
    constexpr int kAPass = 400, kTracksAll = kTrackCount * kLaneTries, kRowAll = kTracksAll + kMasterAll, kAll = kRowAll * (kBlocks + 1);
    if (dose_to_ == kDoseAll && dose_ == kDoseAll) { middles_on_ = false; return; }
    if (!middles_ok_) {                                // (all of them again, from the start; what is heard meanwhile: the ones before)
        middles_ok_ = true, middles_at_ = 0, lanes_due_ = 0;
        if (!middles_on_) for (Middles &m : middles_) __builtin_memset(&m, 0, sizeof m);
    }
    if (!middles_on_ && middles_at_ >= kAll) middles_at_ = 0;
    const auto one = [&](int row, int i, int only) {
        uint16_t id = 0;
        const int t = i < kTracksAll ? i / kLaneTries : int(kTrackCount), lane = t < kTrackCount ? lane_try(t, i % kLaneTries, &id) : kColMaster + i - kTracksAll;
        if (lane < 0 || (only >= 0 && lane != only)) return false;
        settle_lane(row, t, lane, id);
        return true;
    };
    for (int n = 0; n < kAPass && middles_at_ < kAll; n++, middles_at_++) one(middles_at_ / kRowAll, middles_at_ % kRowAll, -1);
    if (middles_at_ < kAll) return;
    middles_on_ = true;
    if (lanes_due_) {                                  // (one recorded now: in the block that plays, or its loop)
        const int lane = lane_due_[--lanes_due_];
        for (int i = 0; i < kRowAll && !one(live_, i, lane); i++) {}
        for (int i = 0; i < kRowAll && !one(kOwnMiddles, i, lane); i++) {}
    }
}
// What is out of the ordinary (special_).
__attribute__((noinline)) int Groove::loop_read(int t, int lane, int step) const {
    const int s = lane_slot_[lane], n = loop_steps(t, lane);
    return s >= kNoSlot ? kNoMovement : int(rounds_.mv[(step >= kTile ? step - kTile : step - kExact) % n][s]);
}
__attribute__((noinline)) int Groove::movement_there(int t, int row, int p, int step) const {
    if (on_notes(t, p)) return movement(t, row, p, step >= kTile ? step - kTile : step - kExact);   // (the notes' own: on the grid)
    return loop_read(t, par_lane(t, row, p), step);
}
__attribute__((noinline)) int Groove::special(int t, int lane, int step) const {
    if (lane < 0 || col_head_ < 0) return kNoMovement;
    const int m = lane_own(lane) ? (step == master_head_ ? loop_now(t, lane) : loop_then(t, lane, step)) : step < kMaxSteps ? int(raw_lane(pat_, lane)[step]) : kNoMovement;
    return dose_ == kDoseAll ? m : closer(lane, m, cols_ == col_was_);
}
__attribute__((noinline)) int Groove::special_param(int t, int row, int p, int step) const {
    const int lane = par_lane(t, row, p);
    const bool own = lane_own(lane);
    if (step >= kExact || on_notes(t, p) || (!own && step >= kMaxSteps)) return step < kExact && step >= kMaxSteps ? kNoMovement : movement(t, row, p, step);
    const int m = own ? loop_then(t, lane, step) : movement(t, row, p, step);
    return dose_ == kDoseAll ? m : closer(lane, m, cols_ == col_was_);
}
__attribute__((noinline)) void Groove::dose_column() {
    if (own_loops_ | apart_)
        for (int l = 0; l < kColAll; l++) {
            const uint32_t s = lane_slot_[l];
            if (s != kNotOwn) col_[l] = s == kNoSlot ? int8_t(kNoMovement) : rounds_.mv[(rounds_.apart[s] & kApartHalves) ? slot_at_[s] : loop_at_[rounds_.id[s] >> 11 & 15]][s];
        }
    if (dose_ != kDoseAll) for (int l = 0; l < kColAll; l++) col_[l] = int8_t(closer(l, col_[l]));
}
int Groove::loop_moves(int t, int step) const {
    int found = 0;
    for (int s = 0; s < kLoopSlots; s++) {
        if (!rounds_.id[s] || (rounds_.id[s] >> 11 & 15) != t) continue;
        const int own = rounds_.apart[s] & kApartHalves, n = own ? own * kHalf : loop_steps(t), st = step % n;   // (round its own)
        if (const int m = rounds_.mv[st][s]; m != kNoMovement) { if (m != rounds_.mv[(st > 0 ? st : n) - 1][s]) return 2; found = 1; }
    }
    return found;
}
int Groove::block_moves(int t, int part, int8_t *seen) const {
    const int to = part + 24, steps = song_steps();
    for (; part < to && part < kLaneTries; part++) {
        uint16_t id;
        const int lane = lane_try(t, part, &id);
        if (lane < 0 || !(lane_own(lane) ? loop_has(lane) : lane_moves(pat_, t, lane))) continue;
        const int n = lane_own(lane) ? loop_steps(t, lane) : steps;   // (one on its own loop: round it)
        const auto at = [&](int st) { return lane_own(lane) ? int8_t(loop_read(t, lane, kExact + st)) : raw_at(pat_, t, lane, st); };
        for (int st = 0; st < steps; st++) {
            const int8_t m = at(st % n);
            if (m == kNoMovement) continue;
            const int8_t kind = m != at((st % n > 0 ? st % n : n) - 1) ? 2 : 1;
            if (kind > seen[st]) seen[st] = kind;
        }
    }
    return part < kLaneTries ? part : 0;
}

// ---- GLOBAL's movements on a loop of their own (autos_).
void Groove::adopt_autos(const Autos *kept) {
    const int halves = !kept ? -1 : kept->mark == 'B' ? int(kept->halves) : kept->mark == 'A' ? 2 * kept->halves : -1;   // ('A': whole bars)
    const bool good = halves >= 0 && halves <= kAutoHalves;
    autos_.halves = 0;                                   // (the sound reads the blocks' meanwhile)
    if (good) __builtin_memcpy(&autos_.mv[0][0], &kept->mv[0][0], sizeof autos_.mv);
    else __builtin_memset(&autos_.mv[0][0], kNoMovement, sizeof autos_.mv);
    auto_any_ = 0;
    for (int st = 0; st < kAutoSteps; st++)
        for (int p = 0; p < kMasterAll; p++) {
            int8_t &m = autos_.mv[st][p];
            if (m == kNoMovement) continue;
            m = clamp_master(p, master_of(p, m));
            auto_any_ |= 1u << p;
        }
    auto_apart_ = 0;
    uint32_t apart = 0;
    for (int p = 0; p < kMasterAll; p++) if (const int own = autos_.mv[p][kAutoApart]; own > 0 && own <= kAutoHalves) apart |= 1u << p; else autos_.mv[p][kAutoApart] = int8_t(kNoMovement);
    auto_apart_ = apart;
    autos_.stale = good ? kept->stale : int8_t(1);
    autos_.halves = int8_t(good ? halves : 0);
    auto_changed();
    col_changed();
}
EASYDAW_SMALL_CODE void Groove::twice_as_many_steps() {
    Pattern &p = *pat_;
    // A lane of kMaxSteps: `both`, the step and the one after it; else (what a note carries) the first alone.
    const auto spread = [](volatile int8_t *m, int none, bool both) {
        for (int st = kMaxSteps - 1; st >= 0; st--) m[st] = st % 2 && !both ? int8_t(none) : int8_t(m[st / 2]);
    };
    for (int t = 0; t < kTrackCount; t++) {
        const int k = kind(t), add = length_quarters(param(t, 0, kLength));
        int over = 0;                                      // (DUREE after: what its own notches can't say goes on each note)
        const auto longer = [&](volatile int8_t &m, bool on) {
            if (!on || !steps_long(k)) return;
            const int heard = note_quarters(k, m == kNoMovement ? kNoteLengthStart[k] : int(m)) + add;   // (never under a quarter: `length_units`)
            m = int8_t(easydaw::note_code(k, 2 * (heard < 1 ? 1 : heard) - over));
        };
        if (steps_long(k) && add) {
            const int want = 2 * (add < 0 ? -add : add), near = want <= 8 ? want : 8 + (want - 8) / 4, code = near > kLengthAddMax ? kLengthAddMax : near;
            over = (add < 0 ? -1 : 1) * length_quarters(code);
            for (int r = 0; r < kRows; r++) set_param(t, r, kLength, add < 0 ? -code : code);
        }
        for (int r = 0; r < kRows; r++) {
            uint32_t on[2] = {};
            for (int b = 0; b < kBars; b++) on[b / 2] |= uint32_t(p.rows_[t][r][b]) << (kSteps * (b % 2));
            for (int b = kBars - 1; b >= 0; b--) {
                uint32_t bits = 0;
                for (int i = 0; i < kSteps / 2; i++) bits |= (on[b / 4] >> (b % 4 * kSteps / 2 + i) & 1u) << (2 * i);
                p.rows_[t][r][b] = uint16_t(bits);
                p.count_[t][r][b] = p.count_[t][r][b / 2];
                p.stretch_[t][r][b] = p.stretch_[t][r][b / 2];
            }
            const int steps = 2 * p.length_[t][r];
            p.length_[t][r] = uint8_t(steps > kMaxSteps ? kMaxSteps : steps);
            for (int q = 0; q < kParamCount; q++) spread(p.movement_[t][r][q], kNoMovement, !on_notes(t, q));
        }
        const int m = melodic_slot(t) >= 0 ? page_slot(t) : -1;
        for (int r = 0; r < kRows; r++) {
            if (m >= 0) for (int l = 0; l < kPageLanes; l++) spread(p.page_mv_[m][r][l], kNoMovement, false);
            for (int st = 0; st < kMaxSteps; st += 2) {
                const uint32_t pages = paged(t) ? note_pages(t, r, st) : 0u;
                longer(p.movement_[t][move_row(t, r, kLength)][kLength][st], step(t, r, st) && (!paged(t) || (pages >> kPageMax & 1u)) && move_row(t, r, kLength) == r);
                for (int q = 0; q < kNotePages && pages; q++) if (q != kPageMax && (pages >> q & 1u)) longer(p.page_mv_[m][r][page_lane(q - kPageMax, kLength)][st], true);
            }
        }
        if (melodic_slot(t) >= 0) {                        // the arpeggio: the same time, now twice as many steps
            const int v = strip_get(t, kArpSpeed);
            if (!strumming(v)) {
                int near = 0;
                const auto off = [&](int w) { const float d = arp_steps(w) - 2.0f * arp_steps(v); return d < 0.0f ? -d : d; };
                for (int w = 1; w <= kArpMarkAt[kArpMarks - 1]; w++) if (off(w) < off(near)) near = w;
                set_strip(t, kArpSpeed, near);
            }
        }
        if (filter_family(strip_get(t, kLowCut)) == 2 && strip_get(t, kFreq) == 0) set_strip(t, kLowCut, 0), set_strip(t, kFreq, kSoundMax);   // (the lows cut, none of them: open)
    }
    for (int l = 0; l < kColStrip; l++) spread(const_cast<volatile int8_t *>(col_lane(&p, l)), l == kColMuteSet || l == kColMuteOn ? 0 : int(kNoMovement), true);
    for (int l = 0; l < kStripLanes; l++) spread(p.strip_mv_[l], kNoMovement, true);
    {
        const float want = 2.0f * echo_steps(echo_time_);
        const auto off = [&](int w) { const float d = echo_steps(w) - want; return d < 0.0f ? -d : d; };
        int near = 1;
        for (int w = 2; w <= kEchoWhole; w++) if (off(w) < off(near)) near = w;
        set_echo_time(near);
    }
    if (autos_.halves && has_autos()) {                    // GLOBAL's own loop, and those of its settings that have one
        for (int st = kAutoSteps - 1; st > 0; st--) for (int q = 0; q < kMasterAll; q++) autos_.mv[st][q] = autos_.mv[st / 2][q];
        for (int q = 0; q < kMasterAll; q++) if (auto_apart_ >> q & 1u) { const int own = 2 * autos_.mv[q][kAutoApart]; autos_.mv[q][kAutoApart] = int8_t(own > kAutoHalves ? kAutoHalves : own); }
        autos_.halves = int8_t(2 * autos_.halves > kAutoHalves ? kAutoHalves : 2 * autos_.halves);
        auto_changed();
    }
    synth_serial_ = synth_serial_ + 1;
    strip_serial_ = strip_serial_ + 1;
    col_changed();
}
// From the block's length to a loop of its own: what was heard goes on, the blocks' movements one after the other all along
// it (unless it has its own since). From one length to another: the same steps, more or fewer of them.
void Groove::set_auto_halves(int halves) {
    if (halves < 0 || halves > kAutoHalves || halves == autos_.halves) return;
    if (!autos_.halves && autos_.stale) {
        auto_any_ = 0;
        for (int st = 0; st < kAutoSteps;)
            for (int b = 0; b < kBlocks && st < kAutoSteps; b++) {
                if (!block_enabled(b)) continue;
                const Pattern *const from = pattern_of(b);
                const int steps = bars_of(b) * kSteps;
                for (int s = 0; s < steps && st < kAutoSteps; s++, st++)
                    for (int p = 0; p < kMasterAll; p++) {
                        const int8_t m = from->master_movement_[p][s];
                        autos_.mv[st][p] = m;
                        if (m != kNoMovement) auto_any_ |= 1u << p;
                    }
            }
        autos_.stale = 0;
    }
    autos_.halves = int8_t(halves);
    auto_changed();
    col_changed();
}
// A song made on its blocks' lengths (simon: the block as a length, no use): the blocks on, one after the other, as they play;
// without a movement, 4 bars.
void Groove::own_autos() {
    if (autos_.halves) return;
    int bars = 0;
    for (int b = 0; b < kBlocks; b++) if (block_enabled(b)) bars += bars_of(b);
    autos_.stale = 1;
    set_auto_halves(bars > 0 && 2 * bars <= kAutoHalves ? 2 * bars : 8);
    if (!has_autos()) set_auto_halves(8);
}
// On that step each time the loop comes round, up to the longest: made longer later, it goes on the same.
void Groove::record_auto(int p, int step, int v) {
    const int loop = master_steps(p);
    if (step < 0 || step >= loop) return;
    for (int st = step; st < kAutoSteps; st += loop) autos_.mv[st][p] = int8_t(v);
    auto_any_ |= 1u << p;
    moved_lane(kColMaster + p);
    if (step == master_step(p) && col_head_ >= 0) col_[kColMaster + p] = int8_t(v);
    auto_changed();
}
void Groove::clear_auto(int p) {
    for (int st = 0; st < kAutoSteps; st++) autos_.mv[st][p] = int8_t(kNoMovement);
    auto_any_ &= ~(1u << p);
    set_auto_apart(p, 0);
    auto_changed();
    col_changed();
}
void Groove::set_auto_apart(int p, int halves) {       // (0: GLOBAL's line's again)
    if (!autos_.halves || halves < 0 || halves > kAutoHalves || halves == auto_apart(p)) return;
    auto_apart_ = auto_apart_ & ~(1u << p);
    asm volatile("" ::: "memory");
    autos_.mv[p][kAutoApart] = int8_t(halves ? halves : kNoMovement);
    asm volatile("" ::: "memory");
    if (halves) auto_apart_ = auto_apart_ | 1u << p;
    auto_changed();
    col_changed();
}

// FILTRE as the sound reads it: from a step's movement to the next one's all along the step (simon: smoothed between two
// values, no stairs). A jump of a quarter of the knob or more was meant: it stays one, at once.
// (the passage FILTRE of the mode song: from where it is down to nearly nothing)
float Groove::shut(float filter) const {
    constexpr float kShut = -56.0f;
    return over_.shut <= 0.0f || filter <= kShut ? filter : filter + (kShut - filter) * over_.shut;
}
float Groove::filter_now() const {
    if ((master_hand_on_ >> kMasterFilter) & 1u) return float(master_value(kMasterFilter));
    return shut(filter_meant());
}
float Groove::filter_meant() const {                   // (with the song's, before what a passage closes of it)
    const float own = own_filter();
    return !song_filters_ ? own : song_filter_fixed_ ? song_filter_ : enaga::dsp::clamp(own + song_filter_, float(kMasterMin[kMasterFilter]), float(kMasterMax[kMasterFilter]));
}
float Groove::own_filter() const {
    constexpr int kLane = kColMaster + kMasterFilter, kJump = 32;
    if (col_head_ < 0) return float(master_value(kMasterFilter));
    // The part of the step gone by, in the job heard; before col_'s step is reached (two chains), the end of the one before.
    float along = float(int32_t(playing_ / kJobHalves - col_since_)) * float(kJobFrames) * beat_step_ * 4.0f;
    const bool before = chains_ && along < 0.0f;
    const int from = (before ? col_was_ : col_)[kLane];
    if (from == kNoMovement) return float(master_value(kMasterFilter));
    int to = col_[kLane];
    if (before) along += 1.0f;
    else if (autos_.halves) { const int next = master_step(kMasterFilter) + 1; to = autos_.mv[next < master_steps(kMasterFilter) ? next : 0][kMasterFilter]; }
    else to = next_fill_ > kLane ? int(next_[kLane]) : int(col_lane(col_pat_, kLane)[next_step_]);
    if (dose_ != kDoseAll && !before) to = closer(kLane, to);
    if (to == kNoMovement || to - from >= kJump || from - to >= kJump) return float(from);
    return float(from) + float(to - from) * (along < 0.0f ? 0.0f : along > 1.0f ? 1.0f : along);
}

void Groove::set_swing(int percent) {
    swing_ = uint8_t(percent < kSwingMin ? kSwingMin : percent > kSwingMax ? kSwingMax : percent);
}

static int8_t clamp_param(int p, int value, int least = -1000, int most = 1000) {
    const int lowest = least > -1000 ? least : int(kParamMin[p]);
    const int highest = most < 1000 ? most : int(kParamMax[p]);
    return int8_t(value < lowest ? lowest : value > highest ? highest : value);
}
static int own_length(int kind, int v) { return v < 1 ? 1 : v > length_most(kind) ? length_most(kind) : v; }   // (a note lasts 1 at least)
static int8_t clamp_move(int track, int p, int value, int least) {   // (a voice's note's own: the whole byte)
    return voice_own(track, p) ? int8_t(value < -kFineMax ? -kFineMax : value > kFineMax ? kFineMax : value) : clamp_param(p, value, least, Groove::param_max(track, p));
}

void Groove::set_param(int track, int row, int p, int value) {
    if (p == kLength) {                              // (steps over the notes' own: length_quarters)
        const int most = length_add_most(kind(track));
        value = value < -most ? -most : value > most ? most : value;
    }
    param_[track][param_row(track, row, p)][p] = clamp_param(p, value, param_min(track, p), param_max(track, p));
}

void Groove::record_movement(int track, int row, int p, int step, int value) {
    if (step >= kExact && on_notes(track, p)) step = step >= kTile ? step - kTile : step - kExact;   // (the notes' own: on the grid)
    if (step >= kExact) { loop_write(track, par_lane(track, row, p), step, clamp_move(track, p, value, param_min(track, p))); return; }
    blocks_moved(track);
    moved_lane(par_lane(track, row, p));
    if (step >= kMaxSteps) {
        if (track == kDrums && step < kStepIds) pat_->ext_move_[row][p][step - kMaxSteps] = clamp_param(p, p == kLength ? own_length(kDrums, value) : value);
        ext_serial_ = ext_serial_ + 1;
    } else if (step >= 0) {
        pat_->movement_[track][move_row(track, row, p)][p][step] = clamp_move(track, p, p == kLength ? own_length(kind(track), value) : value, param_min(track, p));
    }
}

void Groove::clear_movements(int track, int row) {
    for (int p = 0; p < kParamCount; p++) clear_movements(track, row, p);
}

void Groove::clear_movements(int track, int row, int p) {
    blocks_moved(track);
    if (!on_notes(track, p)) loop_clear(track, par_lane(track, row, p));
    for (int st = 0; st < kMaxSteps; st++) pat_->movement_[track][move_row(track, row, p)][p][st] = int8_t(kNoMovement);
    if (track == kDrums) {
        for (int st = 0; st < kExtSteps; st++) pat_->ext_move_[row][p][st] = int8_t(kNoMovement);
        ext_serial_ = ext_serial_ + 1;
    }
}

bool Groove::has_movements(int track, int row) const {
    for (int p = 0; p < kParamCount; p++) if (has_movements(track, row, p)) return true;
    return false;
}

bool Groove::has_movements(int track, int row, int p) const {
    if (const int lane = par_lane(track, row, p); lane_own(lane) && !on_notes(track, p)) return loop_has(lane);
    return any_moved(pat_->movement_[track][move_row(track, row, p)][p], kMaxSteps) ||
           (track == kDrums && any_moved(pat_->ext_move_[row][p], kExtSteps));
}

int Groove::value(int track, int row, int p, int step, int page) const {
    const int v = own_value(track, row, p, step, page);   // (DUREE: the note's own; length_units adds the track's and the song's)
    return knob_live_ && step >= 0 ? knob_param(track, p, v) : v;   // (STEP + A-D: the note's offset)
}

// STEP + A-D (simon): the knobs' lanes under the playhead with their offsets, after each look at the movements (the
// readers see them there as any movement; without an offset, the lane as recorded).
EASYDAW_SMALL_CODE void Groove::knob_patch() {
    const Pattern *const pat = col_pat_;
    const int head = col_head_;
    if (head < 0 || pat == nullptr) return;
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < 4; k++) {
            const KnobTarget &g = knob_target_[t][k];
            if (g.lane < 0) continue;
            const int raw = special_ ? special(t, g.lane, head) : int(col_lane(pat, g.lane)[head]), off = knob_now_[t][k];
            if (off == 0) { col_[g.lane] = int8_t(raw); continue; }
            const int from = raw != kNoMovement ? raw : g.base, by = raw != kNoMovement ? off * g.span / kKnobMax : offset_dosed(off * g.span / kKnobMax);
            const int v = g.fold ? unfold(from) - by : from + by, to = v < g.lo ? g.lo : v > g.hi ? g.hi : v;
            col_[g.lane] = int8_t(g.fold ? unfold(to) : to);
        }
}
EASYDAW_SMALL_CODE int Groove::knob_param(int track, int p, int v) const {
    if (track < 0 || track >= kTrackCount || (p == kRoll && v < 0 && !is_voice(track))) return v;   // (ACCELERE on it: the roll as set)
    for (int k = 0; k < 4; k++) {
        const KnobTarget &g = knob_target_[track][k];
        const int off = knob_now_[track][k];
        if (off == 0 || g.param != p) continue;
        const int w = v + offset_dosed(off * g.span / kKnobMax);
        return w < g.lo ? g.lo : w > g.hi ? g.hi : w;
    }
    return v;
}
EASYDAW_STEP_CODE void Groove::knob_step(int track, int step) {
    if (step < 0 || step >= kMaxSteps) return;
    bool live = false;
    for (int k = 0; k < 4; k++) knob_now_[track][k] = knob_store_[live_][track][k][step];
    for (int t = 0; t < kTrackCount && !live; t++)
        for (int k = 0; k < 4; k++) live = live || knob_now_[t][k] != 0;
    knob_live_ = live;
}

int Groove::own_value(int track, int row, int p, int step, int page) const {
    if (step >= 0 && (step < kMaxSteps || special_)) {
        const int m = note_param(p) ? note_movement(track, row, p, step, page) : special_ ? special_param(track, row, p, step) : movement(track, row, p, step);
        if (p == kPitch && m != kNoMovement)        // (a note's own pitch, over HAUTEUR; an older block's octave mark read as one)
            return drum_param(track, row, p) + (is_octave_mark_v28(m) ? 12 * (m - kOctaveMarkV28) : m);
        if (m != kNoMovement && track == kDrums && p != kLength) {   // a drum's movement, the kit's knob over it
            const int v = m + kit_now(p);
            return v < kParamMin[p] ? kParamMin[p] : v > kParamMax[p] ? kParamMax[p] : v;
        }
        if (m != kNoMovement) return track != kDrums && !note_param(p) ? song_over(track, p, m) : m;   // (the song's line over it)
    }
    if (p == kLength) return kNoteLengthStart[kind(track)];   // (the track's DUREE is steps added, not a length)
    return drum_param(track, row, p);
}

EASYDAW_STEP_CODE int Groove::drum_synth(int row, int k, int step) const {
    const int v = synth_at(kDrums, row, k, step) + strip_now(kDrums, kKit + k);
    return v < kSynthMin[k] ? kSynthMin[k] : v > kSynthMax[k] ? kSynthMax[k] : v;
}

EASYDAW_STEP_CODE int Groove::drum_body(int row, int k, int step) const {
    const int at = step < 0 ? int(master_head_) : step;
    int v = strip_at(kDrums, kDrumBody + row * 2 + k, at) + strip_at(kDrums, kKitBody + k, at);
    for (int q = 0; q < 4 && knobs_any_ && step >= 0 && step < kMaxSteps; q++)   // (STEP + A-D)
        if (body_knob_[q] == k) v += offset_dosed(knob_store_[live_][kDrums][q][step] * kSoundMax / kKnobMax);
    return v < 0 ? 0 : v > kSoundMax ? kSoundMax : v;
}

const int16_t *Groove::drum_now(int s) {
    DrumNow &d = drum_now_[s];
    const int step = played_step_[kDrums][s];
    if (d.step != step || (drum_stale_ & (1u << s))) {
        drum_stale_ &= ~(1u << s);
        d.step = int16_t(step);
        static const int8_t kWhich[kNowCount] = {kFx1, kDrumLow, kDrumHigh, kDrumGain, kDrumPan, kEcho, kReverb};
        for (int k = 0; k < kNowCount; k++) d.v[k] = int16_t(value(kDrums, s, kWhich[k], step));
    }
    return d.v;
}

int Groove::drum_param(int track, int row, int p) const {
    const int own = track == kDrums ? param(track, row, p) : song_over(track, p, param(track, row, p));
    const int kit = track == kDrums ? kit_now(p) : 0;
    if (kit == 0) return own;
    const int v = own + kit;
    return v < kParamMin[p] ? kParamMin[p] : v > kParamMax[p] ? kParamMax[p] : v;
}

// A note's length (its own, as played or set on its step; as made without one), in the track's units, plus the steps the
// track's DUREE and the song's add or take off (simon). Never under a quarter of a step (a 16th of a drum's or SPLIT's
// sound, which is drawn as one step): a note shortened to nothing is still heard.
float Groove::length_units(int track, int row, int step, int page) const {
    const int k = kind(track);
    const int v = own_value(track, row, kLength, step, page);
    const bool whole = !steps_long(k);
    const float quarter = whole ? 4.0f : k == kBass ? 1.0f : k == kPiano ? 0.5f : 0.25f, least = whole ? 1.0f : quarter;
    const float own = whole ? float(v) : quarter * float(note_quarters(k, v));
    const float most = whole ? 32.0f : quarter * float(2 * kNoteQuarters);   // (its 64 steps, and what the two DUREES add)
    const float u = own + quarter * float(length_quarters(drum_param(track, row, kLength)) + length_quarters(master_value(kMasterLength)));
    return u < least ? least : u > most ? most : u;
}

void Groove::save_to(Song &song, int tempo) const {
    save_head(song, tempo);
    for (int t = 0; t < kTrackCount; t++) save_movements(song, t);
    for (int m = 0; m < kMelodicCount; m++) save_pages(song, m);
}

// One track's movements (most of a Song: 7.7 KB a track), for a look in pieces (the undo list: a whole Song read and
// compared at once empties the processor's cache under the audio, docs/DEVELOPERS.md).
void Groove::save_movements(Song &song, int t, int block) const {
    if (t < 0 || t >= kTrackCount) return;
    __builtin_memcpy(song.movements[t], const_cast<const int8_t *>(&pattern_of(block)->movement_[t][0][0][0]), sizeof song.movements[t]);
}

// One free track's octave pages (6.5 KB).
void Groove::save_pages(Song &song, int m, int block) const {
    if (m < 0 || m >= kMelodicCount) return;
    __builtin_memcpy(song.pages[m], const_cast<const int8_t *>(&pattern_of(block)->page_mv_[m][0][0][0]), sizeof song.pages[m]);
}

void Groove::save_beside(Beside *to, int block) const {
    const Pattern *const p = pattern_of(block);
    const int b = block < 0 || block >= kBlocks ? live_ : block;
    __builtin_memcpy(to->synth, const_cast<const int8_t *>(&p->synth_mv_[0][0]), sizeof to->synth);
    __builtin_memcpy(to->strip, const_cast<const int8_t *>(&p->strip_mv_[0][0]), sizeof to->strip);
    __builtin_memcpy(to->ext_rows, const_cast<const uint16_t *>(&p->ext_rows_[0][0]), sizeof to->ext_rows);
    __builtin_memcpy(to->ext_count, const_cast<const uint8_t *>(&p->ext_count_[0][0]), sizeof to->ext_count);
    __builtin_memcpy(to->ext_move, const_cast<const int8_t *>(&p->ext_move_[0][0][0]), sizeof to->ext_move);
    __builtin_memcpy(to->nudge, &nudge_store_[b][0][0][0], sizeof to->nudge);
    __builtin_memcpy(to->knob, &knob_store_[b][0][0][0], sizeof to->knob);
}

void Groove::load_beside(const Beside &from, int block) {
    Pattern *const p = pattern_of(block);
    const int b = block < 0 || block >= kBlocks ? live_ : block;
    __builtin_memcpy(const_cast<int8_t *>(&p->synth_mv_[0][0]), from.synth, sizeof from.synth);
    __builtin_memcpy(const_cast<int8_t *>(&p->strip_mv_[0][0]), from.strip, sizeof from.strip);
    __builtin_memcpy(const_cast<uint16_t *>(&p->ext_rows_[0][0]), from.ext_rows, sizeof from.ext_rows);
    __builtin_memcpy(const_cast<uint8_t *>(&p->ext_count_[0][0]), from.ext_count, sizeof from.ext_count);
    __builtin_memcpy(const_cast<int8_t *>(&p->ext_move_[0][0][0]), from.ext_move, sizeof from.ext_move);
    __builtin_memcpy(&nudge_store_[b][0][0][0], from.nudge, sizeof from.nudge);
    __builtin_memcpy(&knob_store_[b][0][0][0], from.knob, sizeof from.knob);
    nudges_any_ = true;                                  // (at worst looked at for nothing)
    synth_serial_ = synth_serial_ + 1;
    strip_serial_ = strip_serial_ + 1;
    ext_serial_ = ext_serial_ + 1;
    nudge_serial_ = nudge_serial_ + 1;
    knob_serial_ = knob_serial_ + 1;
    col_changed();
}

// All but the movements and the octave pages (those left as they are in `song`).
void Groove::save_head(Song &song, int tempo, int block) const {
    const Pattern *const from_block = pattern_of(block);
    {
        uint8_t *const bytes = reinterpret_cast<uint8_t *>(&song);
        constexpr uint32_t from = __builtin_offsetof(Song, movements), to = from + sizeof(Song::movements);
        __builtin_memset(bytes, 0, from);
        __builtin_memset(bytes + to, 0, __builtin_offsetof(Song, pages) - to);
    }
    song.magic = kSongMagic;
    song.version = kSongVersion;
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = uint8_t(length(t, r));
            song.steps_per_bar[t][r] = uint8_t(steps_per_bar(t, r));
        }
        for (int r = 0; r < kRows; r++) {
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = from_block->rows_[t][r][b];
            for (int p = 0; p < kParamCount; p++) song.params[t][r][p] = param_[t][r][p];
        }
    }
    song.swing = swing_;
    song.tempo = uint8_t(tempo);
    song.voice_mode = voice_mode_[0];
    for (int v = 1; v < kVoiceTracks; v++) song.voice_modes[v - 1] = voice_mode_[v];
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = sound_[t][k];
    for (int t = kToneTracks; t < kToneSlots; t++)       // the voices' (version 24)
        for (int k = 0; k < kToneSettings; k++) {
            song.voice_tones[t - kToneTracks][k] = tone_[t][k];
            for (int st = 0; st < kMaxSteps; st++) song.voice_tone_movements[t - kToneTracks][k][st] = from_block->tone_moves_[t][k][st];
        }
    for (int p = 0; p < kParamCount; p++) song.drum_kit[p] = kit_[p];
    for (int t = 0; t < kToneTracks; t++)
        for (int k = 0; k < kToneSettings; k++) {
            song.tones[t][k] = tone_[t][k];
            for (int st = 0; st < kMaxSteps; st++) song.tone_movements[t][k][st] = from_block->tone_moves_[t][k][st];
        }
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int b = 0; b < kBars; b++) song.counts[t][r][b] = from_block->count_[t][r][b], song.stretches[t][r][b] = from_block->stretch_[t][r][b];
    for (int p = kMasterCount; p < kMasterAll; p++) {
        const int k = p - kMasterCount, start = master_start(p);
        song.more_master[k] = int8_t(master_[p] - start);
        for (int st = 0; st < kMaxSteps; st++) {
            const int m = from_block->master_movement_[p][st];
            song.more_master_movements[k][st] = int8_t(m ^ 0x80);       // (kNoMovement: 0, as a new song's)
        }
    }
    for (int p = 0; p < kMasterCount; p++) {
        song.master[p] = master_[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = from_block->master_movement_[p][st];
    }
    if (block >= 0 && block != live_ && ((tone_set_ >> block) & 1))   // another block than the live one: its own GAMME, TONALITE
        song.master[kMasterScale] = block_tone_[block][0], song.master[kMasterKey] = block_tone_[block][1];
    __builtin_memcpy(song.pads, perso_[block >= 0 && block < kBlocks ? block : live_], sizeof song.pads);   // GAMME PERSO
    song.volume = volume_;
    song.echo_time = echo_time_;
    for (int t = 0; t < kTrackCount; t++) song.instruments[t] = instrument_[t], song.kinds[t] = uint8_t(kind_[t] + 1);
    for (int r = 0; r < kRows; r++) song.drum_kits[r] = uint8_t(drum_kit_[r] + 1), song.drum_sounds[r] = uint8_t(drum_sound_[r] + 1);
    for (int r = 0; r < kRows; r++) song.split_cuts[r] = split_cuts_[r];
    song.mutes = 0;
    const Mutes m = mutes();
    song.mutes = m.kept && solo() >= 0 ? m.before : m.now;   // (a solo is not kept with the song)
    for (int st = 0; st < kMaxSteps; st++) song.mute_set[st] = from_block->mute_set_[st], song.mute_on[st] = from_block->mute_on_[st];
    for (int t = 0; t < kTrackCount; t++) song.octaves[t] = octave_[t];
    for (int t = 0; t < kTrackCount; t++) {
        song.track_volume[t] = track_volume_[t];
        song.track_pan[t] = track_pan_[t];
        for (int b = 0; b < 2; b++) song.track_eq[b][t] = eq_[b][t];
        for (int st = 0; st < kMaxSteps; st++) {
            song.volume_movements[t][st] = from_block->volume_movement_[t][st];
            song.pan_movements[t][st] = from_block->pan_movement_[t][st];
            for (int b = 0; b < 2; b++) song.eq_movements[b][t][st] = from_block->eq_movement_[b][t][st];
        }
    }
}

// An empty Song of this version: one bar per track, every setting at its start, no movements.
void blank(Song &song, bool v14, bool v18) {
    song = Song{};
    song.magic = kSongMagic;
    song.version = kSongVersionV24;
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) song.lengths[t][r] = song.steps_per_bar[t][r] = kSteps;
        for (int r = 0; r < kRows; r++)
            for (int p = 0; p < kParamCount; p++) {
                song.params[t][r][p] = int8_t(v14 && p < kParamsV13 ? kParamStartV14[t][p] : v18 ? kParamStartV18[t][p] : kParamStartV25[t][p]);
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = int8_t(kNoMovement);
            }
    }
    song.swing = kSwingStraight;
    song.tempo = 100;
    song.voice_modes[voice_slot(kVoice3) - 1] = kMelody;
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = int8_t(v18 ? kSoundStartV18[t][k] : kSoundStartV25[t][k]);
    for (int p = 0; p < kMasterCount; p++)
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = int8_t(kNoMovement);
    song.volume = v18 ? kVolumeStartV18 : kVolumeStartV25;
    song.echo_time = 3;
    for (int t = 0; t < kTrackCount; t++) {
        song.track_volume[t] = v18 ? kTrackVolumeStartV18 : kTrackVolumeStartV25;
        for (int st = 0; st < kMaxSteps; st++) song.volume_movements[t][st] = song.pan_movements[t][st] = int8_t(kNoMovement);
        for (int b = 0; b < 2; b++)
            for (int st = 0; st < kMaxSteps; st++) song.eq_movements[b][t][st] = int8_t(kNoMovement);
    }
    for (auto &slot : song.tone_movements)
        for (auto &lane : slot)
            for (int8_t &m : lane) m = int8_t(kNoMovement);
    for (auto &slot : song.voice_tone_movements)
        for (auto &lane : slot)
            for (int8_t &m : lane) m = int8_t(kNoMovement);
}

namespace {

// Versions 2 to 4: one bar per track, and the first Params settings.
template <class Old, int Params>
void copy_bar(const Old &old, Song &song) {
    blank(song, true, true);
    for (int t = 0; t < kOldTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.rows[t][r][0] = old.rows[t][r];
            for (int p = 0; p < Params; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
}

// Before version 15, FORCE, ECHO, REVERB and the effects went 0 to 10: now 0 to 32, as loud and as strong.
template <class S>
void to_32(S &song) {
    auto up = [](int v) { return int8_t((v * 32 + kAmountMaxV14 / 2) / kAmountMaxV14); };   // (0-32: to_v26() goes on)
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int p = 0; p < int(sizeof song.params[0][0]); p++) {
                if (!is_amount(p)) continue;
                int8_t &v = song.params[t][r][p];
                v = up(v > kAmountMaxV14 ? kAmountMaxV14 : v);
                for (int st = 0; st < kMaxSteps; st++) {
                    int8_t &m = song.movements[t][r][p][st];
                    if (m != kNoMovement) m = up(m > kAmountMaxV14 ? kAmountMaxV14 : m);
                }
            }
    song.version = sizeof(S) == sizeof(Song) ? kSongVersionV24 : 15;   // an older song, upgraded: as now
}

template <int Params>
bool upgrade_from(const OldSong<Params> &old, uint32_t version, Song &song) {
    if (old.magic != kSongMagic || old.version != version) return false;
    copy_bar<OldSong<Params>, Params>(old, song);
    // The sends were per row; the bass and the voice now have one setting: their strongest row's.
    for (int t = 0; t < kOldTracks; t++)
        for (int r = 0; r < kRows; r++) {
            int8_t *mine = song.params[t][settings_row(t, r)];
            if (old.echo[t][r] > mine[kEcho]) mine[kEcho] = int8_t(old.echo[t][r]);       // the start is 0
            if (old.reverb[t][r] > mine[kReverb]) mine[kReverb] = int8_t(old.reverb[t][r]);
        }
    to_32(song);
    return true;
}

// Before version 13, ENVERS was SPLIT's and LOOPER's first effect (FUNC + C): now a switch of its own.
void move_envers(Song &song) {
    for (int t : {int(kVoice), int(kVoice3)})
        for (int r = 0; r < kRows; r++) {
            int8_t *p = song.params[t][r];
            p[kReverse] = int8_t(p[kFx1] > 0 ? 1 : 0);
            p[kFx1] = 0;
            for (int st = 0; st < kMaxSteps; st++) {
                const int8_t m = song.movements[t][r][kFx1][st];
                if (m == kNoMovement) continue;
                song.movements[t][r][kReverse][st] = int8_t(m > 0 ? 1 : 0);
                song.movements[t][r][kFx1][st] = int8_t(kNoMovement);
            }
        }
}

}  // namespace

static bool upgrade18(const SongV2 &old, Song &song) { return upgrade_from(old, 2, song); }
static bool upgrade18(const SongV3 &old, Song &song) { return upgrade_from(old, 3, song); }
static bool upgrade18(const SongV4 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 4) return false;
    copy_bar<SongV4, kOldParams>(old, song);
    to_32(song);
    return true;
}

static bool upgrade18(const SongV5 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 5) return false;
    blank(song, true, true);
    for (int t = 0; t < kOldTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kOldParams; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV6 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 6) return false;
    blank(song, true, true);
    for (int t = 0; t < kOldTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kOldParams; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV7 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 7) return false;
    blank(song, true, true);
    for (int t = 0; t < kOldTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kOldParams; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV8 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 8) return false;
    blank(song, true, true);
    for (int t = 0; t < kFiveTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kOldParams; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV9 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 9) return false;
    blank(song, true, true);
    for (int t = 0; t < kFiveTracks; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV12; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV10 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 10) return false;
    blank(song, true, true);
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV12; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    to_32(song);
    return true;
}

static bool upgrade18(const SongV11 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 11) return false;
    blank(song, true, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV12; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
    }
    for (int p = 0; p < kOldMasters; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    to_32(song);
    return true;
}

static bool upgrade18(const SongV12 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 12) return false;
    blank(song, true, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV12; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
    }
    for (int p = 0; p < kMastersV18; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    for (int t = 0; t < kTrackCount; t++) song.instruments[t] = old.instruments[t];
    song.instruments[kPiano] = uint8_t(kPianoBefore14[old.instruments[kPiano] < 4 ? old.instruments[kPiano] : 0]);
    song.mutes = old.mutes;
    move_envers(song);
    to_32(song);
    return true;
}

static bool upgrade18(const SongV13 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 13) return false;
    blank(song, true, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV13; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
    }
    for (int p = 0; p < kMastersV18; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    for (int t = 0; t < kTrackCount; t++) song.instruments[t] = old.instruments[t];
    song.instruments[kPiano] = uint8_t(kPianoBefore14[old.instruments[kPiano] < 4 ? old.instruments[kPiano] : 0]);
    song.mutes = old.mutes;
    to_32(song);
    return true;
}

// Version 24 to 25: the voices' DEBUT, FIN fine (KEY, LOOPER: where in the sound, as they were; SPLIT: as cut, since
// they were parts of the slice), KEY's and the LOOPER's DUREE in steps (the LOOPER's as long as its track: it went on
// to the next note), the voices' SON as made (A ATTAQUE, B RELACHE now).
void to_v25(Song &song) {
    for (int t : kVoiceTrack)
        for (int r = 0; r < kRows; r++)
            for (int p : {int(kStart), int(kEnd)}) {
                int8_t &v = song.params[t][r][p];
                const auto fine = [](int x) { return int8_t(x * 2 * kFineMax / 32 - kFineMax); };
                if (t == kVoice) v = 0;
                else if (v >= 0 && v <= 32) v = fine(v);
                for (int st = 0; st < kMaxSteps; st++) {
                    int8_t &m = song.movements[t][r][p][st];
                    if (m == kNoMovement) continue;
                    m = t == kVoice ? int8_t(kNoMovement) : m >= 0 && m <= 32 ? fine(m) : m;
                }
            }
    for (int t = 0; t < kTrackCount; t++) {              // (DEBUT, FIN meant nothing off the voices; now ROULE, FORME: off)
        if (is_voice(t)) continue;
        for (int r = 0; r < kRows; r++)
            for (int p : {int(kStart), int(kEnd)}) {
                song.params[t][r][p] = 0;
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = int8_t(kNoMovement);
            }
    }
    const int looper = song.lengths[kVoice3][0] ? song.lengths[kVoice3][0] : kSteps;
    for (int t : {int(kVoice2), int(kVoice3)})
        for (int r = 0; r < kRows; r++) {
            song.params[t][r][kLength] = int8_t(t == kVoice3 ? note_length_v25(looper) : kParamStartV25[t][kLength]);
            for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][kLength][st] = int8_t(kNoMovement);
        }
    for (int t : kVoiceTrack)
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = int8_t(kSoundStartV25[t][k]);
    song.version = kSongVersionV25;
}

// Version 26: most settings 0-127 (were 0-32), the two-way ones (pans, the voices' HAUTEUR, FILTRE) -64 to 64 (were
// +-16): the same sound, finer. A recorded movement is converted as the setting is.
void to_v26(Song &song) {
    const auto up = [](int8_t &v) { if (v != kNoMovement) v = int8_t(scale26(v)); };
    const auto four = [](int8_t &v) { if (v != kNoMovement) v = int8_t(v * 4); };
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int p = 0; p < kParamCount; p++) {
                const bool amount = is_amount(p) || p == kDrumGain, pan = p == kDrumPan;
                if (!amount && !pan) continue;
                auto convert = amount ? up : four;
                convert(song.params[t][r][p]);
                for (int st = 0; st < kMaxSteps; st++) convert(song.movements[t][r][p][st]);
            }
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < kSoundSettings; k++) up(song.sounds[t][k]);
    for (int t = 0; t < kToneTracks; t++)
        for (int k = 0; k < kToneSettings; k++) {
            up(song.tones[t][k]);
            for (int st = 0; st < kMaxSteps; st++) up(song.tone_movements[t][k][st]);
        }
    for (int t = 0; t < kToneSlots - kToneTracks; t++)
        for (int k = 0; k < kToneSettings; k++) {
            up(song.voice_tones[t][k]);
            for (int st = 0; st < kMaxSteps; st++) up(song.voice_tone_movements[t][k][st]);
        }
    for (int p = 0; p < kMasterCount; p++) {
        if (!master_scaled(p)) continue;
        auto convert = p == kMasterFilter ? four : up;
        convert(song.master[p]);
        for (int st = 0; st < kMaxSteps; st++) convert(song.master_movements[p][st]);
    }
    for (int p = kMasterCount; p < kMasterAll; p++) {
        const int k = p - kMasterCount;
        if (!master_scaled(p)) continue;
        int8_t v = int8_t(song.more_master[k] + master_start_v25(p));
        up(v);
        song.more_master[k] = int8_t(v - master_start(p));
        for (int st = 0; st < kMaxSteps; st++) {
            int8_t &m = song.more_master_movements[k][st];     // (0: none, else the value + 1)
            if (m > 0) { int8_t x = int8_t(m - 1); up(x); m = int8_t(x + 1); }
        }
    }
    song.volume = uint8_t(scale26(song.volume));
    for (int t = 0; t < kTrackCount; t++) {
        up(song.track_volume[t]);
        four(song.track_pan[t]);
        for (int st = 0; st < kMaxSteps; st++) up(song.volume_movements[t][st]), four(song.pan_movements[t][st]);
    }
    song.version = kSongVersionV26;
}

// Version 27: TRK 2-4's FILTRE moved from inside the instrument to the track's analog filter after it. What was set
// there was the instrument's own (made dark on purpose: the bass at 40); the new one starts wide open.
void to_v27(Song &song) {
    for (int t : {int(kBass), int(kPad), int(kPiano)})
        for (int r = 0; r < kRows; r++) {
            song.params[t][r][kFilter] = int8_t(kParamStart[t][kFilter]);
            for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][kFilter][st] = int8_t(kNoMovement);
        }
    song.version = kSongVersionV27;
}

// Version 28: a voice pad's HAUTEUR is a fine correction, 1/64 semitone a notch (+-1 semitone; was quarter tones,
// +-16 semitones): kept as near as it goes (the track's HAUTEUR transposes).
void to_v28(Song &song) {
    const auto fine = [](int8_t &v) { if (v != kNoMovement) v = int8_t(v * 16 > 64 ? 64 : v * 16 < -64 ? -64 : v * 16); };
    for (int t : {int(kVoice), int(kVoice2), int(kVoice3)})
        for (int r = 0; r < kRows; r++) {
            fine(song.params[t][r][kDrumPan]);
            for (int st = 0; st < kMaxSteps; st++) fine(song.movements[t][r][kDrumPan][st]);
        }
    // GLOBAL's ARPEGE became REPETE (a beat repeat, simon): off, not what the arpeggio was set to.
    song.more_master[kMasterArp - kMasterCount] = 0;
    for (int st = 0; st < kMaxSteps; st++) song.more_master_movements[kMasterArp - kMasterCount][st] = 0;   // (0: none)
    song.version = kSongVersionV28;
}

// Version 29: the track's DUREE multiplies the notes' own lengths (0 as they are). What a song played stays: its
// notes' lengths are scaled by the old DUREE, a note without one takes it, and the DUREE goes to 0. (The song's
// playing block only; the other blocks keep their notes' lengths as they were.)
void to_v29(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            if (param_row(t, r, kLength) != r) continue;
            const int was = song.params[t][r][kLength], made = kNoteLengthStart[t];
            for (int st = 0; st < kMaxSteps; st++) {
                int8_t &m = song.movements[t][r][kLength][st];
                bool on = false;
                for (int r2 = 0; r2 < kRows; r2++)
                    if (param_row(t, r2, kLength) == r && (song.rows[t][r2][st / kSteps] >> (st % kSteps) & 1u)) on = true;
                int v = m != kNoMovement ? m * was / made : on && was != made ? was : kNoMovement;
                if (v != kNoMovement) v = v < 1 ? 1 : v > kLengthMaxV28 ? kLengthMaxV28 : v;
                m = int8_t(v);
            }
            song.params[t][r][kLength] = 0;
        }
    // HAUTEUR: the notes' own pitch over the track's (octave marks: 12 each; an old automation: what it moved by).
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            if (param_row(t, r, kPitch) != r) continue;
            const int base = song.params[t][r][kPitch];
            for (int st = 0; st < kMaxSteps; st++) {
                int8_t &m = song.movements[t][r][kPitch][st];
                if (m == kNoMovement) continue;
                int v = is_octave_mark_v28(m) ? 12 * (m - kOctaveMarkV28) : m - base;
                v = v < -24 ? -24 : v > 24 ? 24 : v;
                m = int8_t(v == 0 ? kNoMovement : v);
            }
        }
    song.version = kSongVersionV29;
}

// Version 30: the drum kit's knobs over each drum's own (none: 0).
void to_v30(Song &song) {
    for (int p = 0; p < kParamCount; p++) song.drum_kit[p] = 0;
    song.version = kSongVersionV30;
}

// Version 31: a note's HAUTEUR, DUREE, FORCE kept on its own line (the bass, pad, piano and voices kept one for the
// step, on line 0): each note on the step takes the step's.
void to_v31(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        for (int p = 0; p < kParamCount; p++) {
            if (!note_param(p) || param_row(t, 1, p) == 1) continue;
            for (int st = 0; st < kMaxSteps; st++) {
                const int8_t m = song.movements[t][0][p][st];
                for (int r = 1; r < kRows; r++)
                    song.movements[t][r][p][st] = (song.rows[t][r][st / kSteps] >> (st % kSteps) & 1u) ? m : int8_t(kNoMovement);
            }
        }
    song.version = kSongVersionV31;
}

// Version 32: POMPE, VIT POMPE and REPETE gone; NOTE PEIGNE in POMPE's place (0: the song's NOTE, as the comb was tuned).
void to_v32(Song &song) {
    for (int p : {int(kMasterArp), int(kMasterCombNote), int(kMasterSpare)}) {   // (REPETE gone too: its place free)
        song.more_master[p - kMasterCount] = 0;
        for (int st = 0; st < kMaxSteps; st++) song.more_master_movements[p - kMasterCount][st] = 0;   // (0: none, kept + 1)
    }
    for (int p : {int(kMasterLow), int(kMasterHigh)}) {   // GRAVE and AIGU gone from GLOBAL: flat
        song.master[p] = 0;
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = int8_t(kNoMovement);
    }
    song.version = kSongVersionV32;
}

// Version 33: DUB is its repeat's time in steps (0 off, 1-6), woken by its knob: an old amount means nothing there.
void to_v33(Song &song) {
    song.master[kMasterDub] = 0;
    for (int st = 0; st < kMaxSteps; st++) song.master_movements[kMasterDub][st] = int8_t(kNoMovement);
    song.version = kSongVersionV33;
}

// Version 34: the octave pages. A pad's or a piano's notes: the whole octaves of their own pitch, and the octave doubled,
// become notes on those pages, each with the note's length and force.
static void split_octaves(const volatile uint16_t rows[kRows][kBars], volatile int8_t moves[kRows][kParamCount][kMaxSteps],
                          volatile int8_t pages[kRows][kPageLanes][kMaxSteps]) {
    for (int r = 0; r < kRows; r++)
        for (int st = 0; st < kMaxSteps; st++) {
            const int m = moves[r][kPitch][st];
            if (m == kNoMovement) continue;
            const int own = pitch_plain(m), bits = pitch_bits(m), page = own / 12, rest = own - 12 * page;
            if (!((rows[r][st / kSteps] >> (st % kSteps)) & 1u)) { moves[r][kPitch][st] = clamp_param(kPitch, own); continue; }
            const int8_t note[3] = {int8_t(rest == 0 ? kNoMovement : rest), moves[r][kLength][st], moves[r][kVelocity][st]};
            uint32_t mask = 0;
            for (int q = -kPageMax; q <= kPageMax; q++) {
                if (q != page && !(q == page + 1 && (bits & 1)) && !(q == page - 1 && (bits & 2))) continue;
                mask |= 1u << (q + kPageMax);
                if (q == 0) { moves[r][kPitch][st] = note[0]; continue; }
                for (int p : {int(kPitch), int(kLength), int(kVelocity)}) pages[r][page_lane(q, p)][st] = note[kNoteLane[p]];
            }
            if (!(mask >> kPageMax & 1u))
                for (int p : {int(kPitch), int(kLength), int(kVelocity)}) moves[r][p][st] = int8_t(kNoMovement);
            pages[r][0][st] = int8_t(mask == 1u << kPageMax ? kNoMovement : int(mask));
        }
}
static bool paged_kind(int k) { return k == kPad || k == kPiano; }
void to_v34(Song &song) {
    __builtin_memset(song.pages, kNoMovement, sizeof song.pages);
    for (int t = 0; t < kTrackCount; t++) {
        const int m = melodic_slot(t), k = song.kinds[t] ? int(song.kinds[t]) - 1 : t;
        if (m >= 0 && paged_kind(k)) split_octaves(song.rows[t], song.movements[t], song.pages[m]);
    }
    // BEGAIE: 6 choices, the cut heard kept. SPLIT's RELACHE did nothing: none.
    for (int r = 0; r < kRows; r++) {
        song.params[kVoice][r][kFx1] = int8_t(split_cut(song.params[kVoice][r][kFx1]));
        song.params[kVoice3][r][kFx2] = int8_t(loop_cut(song.params[kVoice3][r][kFx2]));
        for (int st = 0; st < kMaxSteps; st++) {
            song.movements[kVoice][r][kFx1][st] = int8_t(split_cut(song.movements[kVoice][r][kFx1][st]));
            song.movements[kVoice3][r][kFx2][st] = int8_t(loop_cut(song.movements[kVoice3][r][kFx2][st]));
        }
    }
    song.sounds[kVoice][1] = 0;
    song.version = kSongVersionV34;
}

// Version 35: TPS DELAI on DUB's times (1-127), no longer 1 to 12 whole sixteenths: each to its name's place, the others as
// they were (kEchoWhole).
void to_v35(Song &song) {
    const int n = song.echo_time < 1 ? 3 : song.echo_time > kEchoWholeMax ? kEchoWholeMax : song.echo_time;
    song.echo_time = uint8_t(kEchoWhole + n);
    for (int k = 2; k < Dub::kMarks; k++)
        if (Dub::kMarkSteps[k] == float(n)) song.echo_time = uint8_t(Dub::kMarkAt[k]);
    song.version = kSongVersionV35;
}

// Version 36: DUREE counts steps, the song's and the tracks': a multiplier can't be told in steps, so every note goes
// back to its own length. The movements of the settings after kMasterCount were kept + 1 (0: none), which lost a
// HAUTEUR of -1 and a 127: now the value with its top bit turned over. NOTE PEIGNE goes from an octave
// under its NOTE to an octave over, no longer the GAMME's 8 lines (those past the octave: the octave).
void to_v36(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) song.params[t][r][kLength] = 0;
    song.drum_kit[kLength] = 0;
    for (int k = 0; k < kMasterAll - kMasterCount; k++)
        for (int st = 0; st < kMaxSteps; st++) {
            int8_t &m = song.more_master_movements[k][st];
            m = m == 0 || k == kMasterLength - kMasterCount ? int8_t(0) : int8_t((m - 1) ^ 0x80);
        }
    song.more_master[kMasterLength - kMasterCount] = 0;
    song.version = kSongVersionV36;
}

// Version 37: VIOLONCELLE, a place after CORDES: the pads' instruments from ORGUE on, one further.
void to_v37(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        if ((song.kinds[t] ? song.kinds[t] - 1 : t) == kPad && song.instruments[t] >= kPadCello) song.instruments[t]++;
    song.version = kSongVersionV37;
}

// Version 38: CONTREBAS' CLAQUE, from plucked to the bow, is ARCHET, the other way: plucked at the end.
void to_v38(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        if ((song.kinds[t] ? song.kinds[t] - 1 : t) == kBass && song.instruments[t] == kBassUpright) song.sounds[t][2] = song.sounds[t][2] > 76 ? 48 : kSoundMax;
    song.version = kSongVersionV38;
}

// Version 39: SHAKU, a place after FLUTE: the pads' instruments from CLARINET on, one further.
void to_v39(Song &song) {
    for (int t = 0; t < kTrackCount; t++)
        if ((song.kinds[t] ? song.kinds[t] - 1 : t) == kPad && song.instruments[t] >= kPadShaku) song.instruments[t]++;
    song.version = kSongVersion;
}

int Groove::echo_knob(int v) {
    if (v <= kEchoWhole) return v;
    int near = 1;
    for (int k = 1; k <= 127; k++)
        if (__builtin_fabsf(echo_steps(k) - echo_steps(v)) < __builtin_fabsf(echo_steps(near) - echo_steps(v))) near = k;
    return near;
}

bool Groove::load_from(Song &song, int *tempo, int block) {
    Pattern *const to = pattern_of(block);
    const bool other = block >= 0 && block != live_;   // (the undo list: a block that isn't the live one)
    col_changed();
    master_hand_on_ = 0;
    if (song.magic == kSongMagic && song.version == kSongVersionV24) to_v25(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV25) to_v26(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV26) to_v27(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV27) to_v28(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV28) to_v29(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV29) to_v30(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV30) to_v31(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV31) to_v32(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV32) to_v33(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV33) to_v34(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV34) to_v35(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV35) to_v36(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV36) to_v37(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV37) to_v38(song);
    if (song.magic == kSongMagic && song.version == kSongVersionV38) to_v39(song);
    if (song.magic != kSongMagic || song.version != kSongVersion) return false;
    rest();
    fit_steps(song);
    rest();
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            const int n = song.lengths[t][0] ? song.lengths[t][0] : kSteps;   // (the track's, every row the same)
            to->length_[t][r] = uint8_t(n > kMaxSteps ? kMaxSteps : n);
            to->per_bar_[t][r] = kSteps;
            for (int b = 0; b < kBars; b++) {
                const int s = song.stretches[t][r][b], n = song.counts[t][r][b];
                to->stretch_[t][r][b] = uint8_t(s < 1 || s > kMaxStretch ? kSteps : s);
                const int most = to->stretch_[t][r][b] < kSteps ? to->stretch_[t][r][b] : kSteps;
                to->count_[t][r][b] = uint8_t(n < 1 ? most : n > most ? most : n);
            }
        }
        for (int r = 0; r < kRows; r++) {
            for (int b = 0; b < kBars; b++) to->rows_[t][r][b] = song.rows[t][r][b];
            for (int p = 0; p < kParamCount; p++) {
                const int least = p == kFx2 && melodic_slot(t) >= 0 && (song.kinds[t] ? int(song.kinds[t]) - 1 : t) == kBass ? -kAmountMax : p == kDrumPan && is_voice(t) ? -kFineMax : int(kParamMin[p]);   // (param_min: its kind comes later)
                param_[t][r][p] = clamp_param(p, song.params[t][r][p], least, param_max(t, p));
                for (int st = 0; st < kMaxSteps; st++) {
                    const int m = song.movements[t][r][p][st];
                    to->movement_[t][r][p][st] = m == kNoMovement ? int8_t(kNoMovement) : clamp_move(t, p, m, least);
                }
            }
            if (r & 1) rest();
        }
    }
    for (int m = 0; m < kMelodicCount; m++)
        for (int r = 0; r < kRows; r++, rest())
            for (int l = 0; l < kPageLanes; l++)
                for (int st = 0; st < kMaxSteps; st++) {
                    const int v = song.pages[m][r][l][st];
                    to->page_mv_[m][r][l][st] = v == kNoMovement || l == 0 ? int8_t(v) : clamp_param((l - 1) % 3 == 0 ? kPitch : (l - 1) % 3 == 1 ? kLength : kVelocity, v);
                }
    rest();
    set_swing(song.swing);
    set_voice_mode(song.voice_mode, 0);
    for (int v = 1; v < kVoiceTracks; v++) set_voice_mode(song.voice_modes[v - 1], v);
    for (int t = 0; t < kTrackCount; t++)
        for (int k = 0; k < kSoundSettings; k++) set_sound(t, k, song.sounds[t][k]);
    for (int p = 0; p < kParamCount; p++) set_kit(p, song.drum_kit[p]);
    for (int t = 0; t < kToneSlots; t++)
        for (int k = 0; k < kToneSettings; k++) {
            const bool voice = t >= kToneTracks;
            const int v = voice ? song.voice_tones[t - kToneTracks][k] : song.tones[t][k];
            tone_[t][k] = int8_t(clamp_tone(k, v));
            for (int st = 0; st < kMaxSteps; st++) {
                const int m = voice ? song.voice_tone_movements[t - kToneTracks][k][st] : song.tone_movements[t][k][st];
                to->tone_moves_[t][k][st] = int8_t(m == kNoMovement ? kNoMovement : clamp_tone(k, m));
            }
        }
    rest();
    for (int p = kMasterCount; p < kMasterAll; p++) {
        const int k = p - kMasterCount, start = master_start(p);
        set_master(p, song.more_master[k] + start);
        for (int st = 0; st < kMaxSteps; st++) {
            const int m = int8_t(song.more_master_movements[k][st] ^ 0x80);
            to->master_movement_[p][st] = m == kNoMovement ? int8_t(kNoMovement) : clamp_master(p, m);
        }
    }
    for (int p : {int(kMasterVowel), int(kMasterRadio), int(kMasterVinyl)}) {   // gone (simon didn't like them)
        set_master(p, 0);
        for (int st = 0; st < kMaxSteps; st++) to->master_movement_[p][st] = int8_t(kNoMovement);
    }
    for (int p = 0; p < kMasterCount; p++) {
        if (other && (p == kMasterScale || p == kMasterKey)) block_tone_[block][p == kMasterKey] = clamp_master(p, song.master[p]);
        else set_master(p, master_of(p, song.master[p]));
        for (int st = 0; st < kMaxSteps; st++) {
            const int m = song.master_movements[p][st];
            to->master_movement_[p][st] = m == kNoMovement ? int8_t(kNoMovement) : clamp_master(p, master_of(p, m));
        }
    }
    __builtin_memcpy(perso_[other ? block : live_], song.pads, sizeof song.pads);   // GAMME PERSO
    pads_serial_ = pads_serial_ + 1;
    rest();
    set_volume(kVolumeStart);                        // the unit's VOLUME knob is the global volume
    set_echo_time(song.echo_time ? song.echo_time : kEchoTimeStart);
    for (int t = 0; t < kTrackCount; t++) {           // each free track's engine first (its own if not said)
        const int k = song.kinds[t] ? int(song.kinds[t]) - 1 : t;
        const int now = melodic_slot(t) >= 0 && melodic_slot(k) >= 0 ? k : t;
        if (block >= 0) turn_blocks(t, kind(t), now, block, true);   // (undo: this block as it was, the others' notes follow the instrument)
        kind_[t] = uint8_t(now);
    }
    for (int t = 0; t < kTrackCount; t++) set_instrument(t, song.instruments[t]);
    for (int r = 0; r < kRows; r++)                    // a pad's own drum, if chosen
        if (song.drum_kits[r] && song.drum_sounds[r]) set_drum(r, song.drum_kits[r] - 1, song.drum_sounds[r] - 1);
    for (int r = 0; r < kRows; r++) split_cuts_[r] = song.split_cuts[r];
    apply_cuts();
    if (block < 0) set_mutes({song.mutes, 0, false});   // (undo: the mutes stay, they are for the stage)
    for (int st = 0; st < kMaxSteps; st++) { to->mute_set_[st] = song.mute_set[st]; to->mute_on_[st] = song.mute_on[st]; }
    rest();
    for (int t = 0; t < kTrackCount; t++) set_octave(t, song.octaves[t]);
    for (int t = 0; t < kTrackCount; t++) {
        set_track_volume(t, song.track_volume[t]);
        set_track_pan(t, song.track_pan[t]);
        for (int b = 0; b < 2; b++) set_mix(t, kMixLow + b, song.track_eq[b][t]);
        for (int st = 0; st < kMaxSteps; st++) {
            const int v = song.volume_movements[t][st], p = song.pan_movements[t][st];
            to->volume_movement_[t][st] = int8_t(v == kNoMovement ? kNoMovement : v < 0 ? 0 : v > kTrackVolumeMax ? kTrackVolumeMax : v);
            to->pan_movement_[t][st] = int8_t(p == kNoMovement ? kNoMovement : p < -kPanMax ? -kPanMax : p > kPanMax ? kPanMax : p);
            for (int b = 0; b < 2; b++) {
                const int e = song.eq_movements[b][t][st];
                to->eq_movement_[b][t][st] = int8_t(e == kNoMovement ? kNoMovement : e < -kEqMax ? -kEqMax : e > kEqMax ? kEqMax : e);
            }
        }
    }
    if (tempo) *tempo = song.tempo;
    return true;
}

// Another instrument of the same engine (F8): its SYNTHESE settings as made, as another engine's would be; the notes, their
// FORCE / DUREE and the PISTE effects stay.
void Groove::reset_instrument(int track) {
    const int m = melodic_slot(track);
    if (m < 0) return;
    for (int q = 0; q < kSoundSettings; q++) sound_[track][q] = int8_t(kSoundStart[kind(track)][q]);
    for (int q = 0; q < kMelodicSynth; q++) {
        if (q >= kSoundSettings) set_synth(track, 0, q, 0);
        clear_synth_movements(track, 0, q);
    }
    for (int k : {int(kArpSpeed), int(kBassVibrato), int(kBassOctave), int(kVibDelay), int(kBassWidth)}) {
        set_strip(track, k, strip_start(track, k));
        clear_strip_movements(track, k);
    }
    bass_[m].note_off();
}

// An instrument loaded: the whole track as made, as on any 90s synth (simon: one instrument's settings sound dirty on
// another), only its notes kept: every setting (MIDI, SYNTHESE, PISTE, VOLUME, PAN) and its recorded movements.
void Groove::reset_strip(int track) { strip_made(track, true); }
void Groove::strip_made(int track, bool movements) {
    if (track < 0 || track >= kTrackCount) return;
    for (int k = 0; k < kStripAll; k = k + 1 == kStripSettings ? int(kGhost) : k + 1) {   // (each drum's FLANGER aside)
        if (strip_lane(track, k) < 0) continue;
        set_strip(track, k, strip_start(track, k));
        if (movements) clear_strip_movements(track, k);
    }
    for (int w = 0; w < kMixCount; w++) {
        set_mix(track, w, w == kMixVolume ? kTrackVolumeStart : 0);
        if (movements) clear_mix_movements(track, w);
    }
}

void Groove::settings_back(int track) {
    if (track < 0 || track >= kTrackCount) return;
    reset_strip(track);
    clear_knob_mods(track);
    for (int r = 0; r < kRows; r++) {
        pad_back(track, r);
        for (int p = 0; p < kParamCount; p++) {
            if (kept_setting(track, p)) continue;
            set_param(track, r, p, param_start(track, p));
            if (!on_notes(track, p)) clear_movements(track, r, p);
        }
    }
    if (track == kDrums) for (int p = 0; p < kParamCount; p++) set_kit(p, 0);
    for (int q = 0; q < kSoundSettings; q++) set_sound(track, q, synth_start(track, q));
    for (int q = 0; q < kMelodicSynth && melodic_slot(track) >= 0; q++) set_synth(track, 0, q, synth_start(track, q)), clear_synth_movements(track, 0, q);
    for (int q = 0; q < kToneSettings && tone_slot(track) >= 0; q++) set_tone(track, q, 0), clear_tone_movements(track, q);
    clear_pads(track);
    if (chip(track)) chip_settings(track);
}

void Groove::pad_back(int track, int row) {
    if (track < 0 || track >= kTrackCount || row < 0 || row >= kRows) return;
    for (int p = 0; p < kParamCount; p++) {
        if (param_row(track, 1, p) != 1 || kept_setting(track, p)) continue;   // (what the pads share: the track's)
        set_param(track, row, p, param_start(track, p));
        if (!on_notes(track, p)) clear_movements(track, row, p);
    }
    if (track != kDrums) {                             // its note, back in the GAMME
        for (int k = 0; k < 8 && is_voice(track); k++) set_strip(track, kPadOwn + row * 8 + k, 0), clear_strip_movements(track, kPadOwn + row * 8 + k);
        perso_[live_][1 + track][row] = 0;
        pads_serial_ = pads_serial_ + 1;
        return;
    }
    for (int k = 0; k < kDrumSynth; k++) set_synth(kDrums, row, k, 0), clear_synth_movements(kDrums, row, k);
    for (int k : {kDrumFlange + row * 2, kDrumFlange + row * 2 + 1, kDrumRing + row * 2, kDrumRing + row * 2 + 1, kDrumBody + row * 2, kDrumBody + row * 2 + 1, kDrumCut + row * 2, kDrumCut + row * 2 + 1})
        set_strip(kDrums, k, strip_start(kDrums, k)), clear_strip_movements(kDrums, k);
}

void Groove::set_instrument(int track, int i) {
    if (track < 0 || track >= kTrackCount) return;
    instrument_[track] = uint8_t(i >= 0 && i < kInstrumentCount[kind(track)] ? i : 0);
    if (track == kDrums)
        for (int r = 0; r < kRows; r++) set_drum(r, instrument_[track], r);
    if (kind(track) == kBass) bass_[melodic_slot(track)].set_model(instrument_[track]);
}

void Groove::pick_instrument(int track, int i) {
    set_instrument(track, i);
    if (const int q = bow_slot(track); q >= 0) set_synth(track, 0, q, synth_start(track, q)), clear_synth_movements(track, 0, q);
}

void Groove::set_drum(int row, int kit, int sound) {
    if (row < 0 || row >= kRows) return;
    drum_kit_[row] = uint8_t(kit >= 0 && kit < kKitCount ? kit : 0);
    drum_sound_[row] = uint8_t(sound >= 0 && sound < kSoundCount ? sound : row);
    drums_[row].set_kit(drum_kit_[row]);
    drums_[row].set_sound(Sound(drum_sound_[row]));
}

bool Groove::arp_on(int track) const {
    if (track < 0 || track >= kTrackCount || (kind(track) != kPad && kind(track) != kPiano)) return false;
    return value(track, 0, kFx2, -1) > 0;
}

bool Groove::row_sounding(int track, int row) const {
    if (track < 0 || track >= kTrackCount || row < 0 || row >= kRows) return false;
    if (track == kDrums) return drums_[row].audible() || (rows_over_ >> row & 1u && drums_over_[row].audible());
    if (is_voice(track)) {
        const int vs = voice_slot(track), v = voice_of_row_[vs][row];
        return v >= 0 && v < kVoicePolyphony && row_of_voice_[vs][v] == row && voices_[vs][v].going();
    }
    const int m = melodic_slot(track);
    if (m < 0) return false;
    if (kind(track) == kBass) return bass_row_[m] == row && bass_[m].gate();
    for (int v = 0; v < kKeyVoices; v++)
        if (keys_live_[m] >> v & 1u && voice_note_[m][v] >= 0 && voice_note_[m][v] % kRows == row &&
            (pianos_[m][v].held() || pads_[m][v].held() || winds_[m][v].held())) return true;
    return false;
}

// What a track's instrument plays ends (it is about to be another).
void Groove::hush_instrument(int track) {
    const int m = melodic_slot(track);
    for (int n = 0; n < kMidiNotes && midi_live_[track]; n++) if (midi_left_[track][n] < 0) midi_off(track, n);   // (a pad's note, on the MIDI machine too)
    bass_[m].note_off();                               // what it played ends
    for (int v = 0; v < kKeyVoices; v++) pads_[m][v].note_off(), pianos_[m][v].note_off(), winds_[m][v].note_off();
    arp_seq_[m].frames = -1;
    arp_seq_[m].held = 0;
    for (int32_t &l : arp_seq_[m].row_left) l = 0;
    arp_seq_[m].count = 0;
    for (Strum &s : strums_[m]) s = Strum();
    bass_from_pad_[m] = false;
}
// An instrument heard before it is taken (the pencil, simon): the track's settings are those it starts with, and nothing else moves
// (its notes and automations are left alone); `was` holds the track's own, put back by try_back.
void Groove::try_instrument(Tried *was, int track, int k, int instrument) {
    if (melodic_slot(track) < 0 || melodic_slot(k) < 0) return;
    if (was->track < 0) {
        was->track = track, was->kind = kind_[track], was->instrument = instrument_[track];
        tried_values(was, true);
    }
    hush_instrument(track);
    turn_blocks(track, kind(track), k, -1, false);     // (its notes in their octaves; try_back turns them back)
    kind_[track] = uint8_t(k);
    set_instrument(track, instrument);
    for (int r = 0; r < kRows; r++)
        for (int p = 0; p < kParamCount; p++) param_[track][r][p] = int8_t(kParamStart[k][p]);
    for (int q = 0; q < kMelodicSynth; q++) set_synth(track, 0, q, chip(track) ? (q < kSoundSettings ? kSoundStart[k][q] : 0) : synth_start(track, q));
    for (int q = 0; q < kToneSettings; q++) set_tone(track, q, 0);
    strip_made(track, false);
    if (!chip(track)) return;
    for (int r = 0; r < kRows; r++) set_param(track, r, kEcho, 0), set_param(track, r, kReverb, 0);   // (8 BITS: dry, as when taken)
    chip_defaults(track, false);
}
void Groove::try_back(Tried *was) {
    if (was->track < 0) return;
    hush_instrument(was->track);
    turn_blocks(was->track, kind(was->track), was->kind, -1, false);
    kind_[was->track] = was->kind;
    set_instrument(was->track, was->instrument);
    tried_values(was, false);
    was->track = -1;
}
void Groove::tried_values(Tried *was, bool keep) {
    const int t = was->track;
    for (int r = 0; r < kRows; r++)
        for (int p = 0; p < kParamCount; p++) { if (keep) was->param[r][p] = param_[t][r][p]; else param_[t][r][p] = was->param[r][p]; }
    for (int q = 0; q < kMelodicSynth; q++) { if (keep) was->synth[q] = int8_t(synth_get(t, 0, q)); else set_synth(t, 0, q, was->synth[q]); }
    for (int q = 0; q < kToneSettings; q++) { if (keep) was->tone[q] = int8_t(tone(t, q)); else set_tone(t, q, was->tone[q]); }
    for (int k = 0; k < kStripAll; k++) { if (keep) was->strip[k] = int8_t(strip_get(t, k)); else set_strip(t, k, was->strip[k]); }
    for (int w = 0; w < kMixCount; w++) { if (keep) was->mix[w] = int8_t(mix(t, w)); else set_mix(t, w, was->mix[w]); }
}

// A free track's notes from one engine to another, in their octaves (simon, 28 Dec: they all came back to the main one). The pad and
// the piano keep an octave as a page, the bass in the note's HAUTEUR. A bass has one note a step of a line: the nearest to the line's
// own octave; what it can't say (the others, a pitch past its 2 octaves) stays in the pages, unheard, and is there again on a pad or a
// piano if the note hasn't changed meanwhile.
namespace {
int near_page(int mask) {
    for (int d = 0; d <= kPageMax; d++) for (int q : {-d, d}) if (mask >> (q + kPageMax) & 1) return q;
    return 0;
}
int within_bass(int v) {
    while (v > kParamMax[kPitch]) v -= 12;
    while (v < kParamMin[kPitch]) v += 12;
    return v;
}
int plain_pitch(int m) { return m == kNoMovement ? 0 : is_octave_mark_v28(m) ? 12 * (m - kOctaveMarkV28) : pitch_plain(m); }
}
void Groove::turn_notes(Pattern &p, int track, bool pages) {
    const int m = melodic_slot(track);
    constexpr int kOwn[3] = {kPitch, kLength, kVelocity};
    for (int r = 0; r < kRows; r++)
        for (int st = 0; st < kMaxSteps; st++) {
            auto &own = p.movement_[track][r];
            auto &page = p.page_mv_[m][r];
            const bool on = (p.rows_[track][r][st / kSteps] >> (st % kSteps)) & 1u;
            const int kept = page[0][st], mask = kept > 0 && kept < (1 << kNotePages) ? kept : 1 << kPageMax, q = near_page(mask);
            const int whole = 12 * q + plain_pitch(q ? page[page_lane(q, kPitch)][st] : own[kPitch][st]), heard = within_bass(whole);
            if (!pages) {
                if (!on) { page[0][st] = int8_t(kNoMovement); continue; }
                const bool keeps = mask != 1 << (q + kPageMax) || heard != whole || heard / 12 != q;
                if (q || heard != whole) own[kPitch][st] = int8_t(heard == 0 ? kNoMovement : heard);
                if (q) for (int k : {int(kLength), int(kVelocity)}) own[k][st] = int8_t(page[page_lane(q, k)][st]);
                if (q && !keeps) for (int k : kOwn) page[page_lane(q, k)][st] = int8_t(kNoMovement);
                page[0][st] = int8_t(keeps ? mask : kNoMovement);
                continue;
            }
            const int now = plain_pitch(own[kPitch][st]);
            if (on && kept == mask && heard == now) {  // (as the bass was given it: all its octaves back)
                if (q) for (int k : {int(kLength), int(kVelocity)}) page[page_lane(q, k)][st] = int8_t(own[k][st]);
                if (q) for (int k : kOwn) own[k][st] = int8_t(kNoMovement);
                if (mask == 1 << kPageMax) page[0][st] = int8_t(kNoMovement);
                continue;
            }
            for (int l = 0; l < kPageLanes; l++) page[l][st] = int8_t(kNoMovement);
            const int to = now / 12, rest = now - 12 * to;
            if (!on || to == 0) continue;
            page[0][st] = int8_t(1 << (to + kPageMax));
            page[page_lane(to, kPitch)][st] = int8_t(rest == 0 ? kNoMovement : rest);
            for (int k : {int(kLength), int(kVelocity)}) page[page_lane(to, k)][st] = int8_t(own[k][st]);
            for (int k : kOwn) own[k][st] = int8_t(kNoMovement);
        }
}
// Every block's but `except` (-1: none): the octaves; `lengths`, the notes as long, told the new instrument's way.
void Groove::turn_blocks(int track, int was, int k, int except, bool lengths) {
    const int m = melodic_slot(track);
    if (was == k || m < 0) return;
    const bool from = was != kBass, to = k != kBass;
    if (!lengths && from == to) return;
    for (int b = 0; b < kBlocks; b++) {
        if (b == except || (!mem_ && b != live_)) continue;
        Pattern &p = *pattern_of(b);
        const auto same = [&](volatile int8_t &v) { if (v != kNoMovement) v = int8_t(easydaw::note_code(k, note_quarters(was, v))); };
        for (int r = 0; r < kRows && lengths; r++)
            for (int st = 0; st < kMaxSteps; st++) {
                same(p.movement_[track][r][kLength][st]);
                for (int q = -kPageMax; q <= kPageMax; q++) if (q != 0) same(p.page_mv_[m][r][page_lane(q, kLength)][st]);
            }
        if (from != to) turn_notes(p, track, to);
        rest();
    }
    if (lengths) serial_ = serial_ + 1;                // (the blocks' file with it; an instrument only tried is put back)
    col_changed();
}

void Groove::set_kind(int track, int k) {
    const int m = melodic_slot(track);
    if (m < 0 || melodic_slot(k) < 0) return;
    hush_instrument(track);
    turn_blocks(track, kind(track), k, -1, true);
    kind_[track] = uint8_t(k);
    for (int r = 0; r < kRows; r++)                    // that engine's settings as made; the notes stay
        for (int p = 0; p < kParamCount; p++) {
            param_[track][r][p] = int8_t(kParamStart[k][p]);
            for (int st = 0; st < kMaxSteps; st++)
                if (p != kPitch || !step(track, r, st)) pat_->movement_[track][r][p][st] = int8_t(kNoMovement);   // (a note's pitch is the note)
        }
    for (int r = 0; r < kRows; r++)
        for (int q = -kPageMax; q <= kPageMax; q++)
            for (int st = 0; st < kMaxSteps && q; st++)
                for (int p : {int(kLength), int(kVelocity)}) pat_->page_mv_[m][r][page_lane(q, p)][st] = int8_t(kNoMovement);
    for (int q = 0; q < kSoundSettings; q++) sound_[track][q] = int8_t(kSoundStart[k][q]);
    for (int q = 0; q < kMelodicSynth; q++) {
        if (q >= kSoundSettings) set_synth(track, 0, q, 0);
        clear_synth_movements(track, 0, q);
    }
    for (int q = 0; q < kToneSettings; q++) set_tone(track, q, 0), clear_tone_movements(track, q);
    set_instrument(track, 0);
}

void Groove::clear_track(int track) {
    for (int r = 0; r < kRows; r++) clear_row(track, r);
}

int Groove::length(int track) const {
    int most = 1;
    for (int r = 0; r < kRows; r++)
        if (length(track, r) > most) most = length(track, r);
    return most;
}

void Groove::set_length(int track, int, int steps) {   // (version 22: the track's, every row the same)
    for (int r = 0; r < kRows; r++) pat_->length_[track][r] = uint8_t(steps < 1 ? 1 : steps > kMaxSteps ? kMaxSteps : steps);
}

void Groove::set_count(int track, int row, int bar, int n) {
    const int most = stretch(track, row, bar) < kSteps ? stretch(track, row, bar) : kSteps;
    pat_->count_[track][row][bar & (kBars - 1)] = uint8_t(n < 1 ? 1 : n > most ? most : n);
}

void Groove::set_count_page(int track, int row, int bar, int sub, int n) {
    if (sub == 0 || track != kDrums) { set_count(track, row, bar, n); return; }
    pat_->ext_count_[row][(bar & (kBars - 1)) * 3 + sub - 1] = uint8_t(n < 1 ? 1 : n > kSteps ? kSteps : n);
    ext_serial_ = ext_serial_ + 1;
}

void Groove::set_stretch(int track, int row, int bar, int n) {
    const int cap = track == kDrums ? kMaxStretch : 2 * kSteps;   // the drums 64, the others 32 (16 steps round twice)
    n = n < 1 ? 1 : n > cap ? cap : n;
    pat_->stretch_[track][row][bar & (kBars - 1)] = uint8_t(n);
    if (count(track, row, bar) > n) pat_->count_[track][row][bar & (kBars - 1)] = uint8_t(n);
}

int Groove::step_at(int track, int row, double tick) const {
    const double bar_ticks = double(enaga::clock::sixteenth_ticks) * kSteps;
    if (tick < 0.0) tick = 0.0;
    const uint32_t whole = uint32_t(tick / bar_ticks);
    const int bars_n = bars(track);
    const int b = int(whole % uint32_t(bars_n));
    const int s = stretch(track, row, b);
    int j = int((tick - double(whole) * bar_ticks) * double(s) / bar_ticks + 0.5);
    if (j >= s) return int((whole + 1) % uint32_t(bars_n)) * kSteps;   // rounded up into the next bar: its first step
    const int sub = track == kDrums ? j / kSteps : 0, n = count_page(track, row, b, sub);
    return step_id(b, sub, (j % kSteps) % (n < 1 ? 1 : n));
}

void Groove::set_length(int track, int steps) {
    for (int r = 0; r < kRows; r++) set_length(track, r, steps);
}

void Groove::set_steps_per_bar_only(int track, int row, int steps) {
    pat_->per_bar_[track][settings_row(track, row)] = uint8_t(steps < kMinPerBar ? kMinPerBar : steps > kMaxPerBar ? kMaxPerBar : steps);
}

void Groove::set_steps_per_bar(int track, int row, int steps) {
    const int was = steps_per_bar(track, row), length = this->length(track, row);
    set_steps_per_bar_only(track, row, steps);
    // A row a whole number of bars long stays so many bars long.
    const int now = steps_per_bar(track, row);
    if (length % was == 0) set_length(track, row, (length / was) * now);
    else if (length > now) set_length(track, row, now);
}

float Groove::step_frames(int track, int row) const {
    const float bar = 240.0f * float(ENAGA_SAMPLE_RATE) / enaga::dsp::clamp(song_tempo(), 20.0f, 300.0f);
    return bar / float(last_stretch_[track][row & (kRows - 1)]);
}

float Groove::step_span(int track, int row, int step, int page) const {
    const int k = kind(track);
    const float u = length_units(track, row, step, page);
    // Drums, SPLIT: the sound plays its own length, DUREE shortens or lengthens it around 16 (as made). Drawn as if
    // that were a step (simon: a shorter drum should look shorter, even if it never really lasts a step).
    if (k == kDrums || k == kVoice) return u * (1.0f / 16.0f);
    if (k == kBass) return u * 0.25f;
    if (k == kPiano) return u * 0.5f;
    return u;                        // pad, KEY, LOOPER: steps
}

int Groove::roll_at(int track, int row, int step) const {
    if (!is_voice(track)) return value(track, row, kRoll, step);
    const int own = track == kVoice ? movement(track, row, kOwnA, step) : kNoMovement;   // (SPLIT's alone)
    return own == kNoMovement ? 0 : own;
}
int Groove::roll_length_at(int track, int row, int step) const {   // DUREE ROUL, in whole steps: 1 = within its own
    return is_voice(track) ? own_steps(movement(track, row, kOwnB, step)) : roll_steps(value(track, row, kShape, step));
}
int Groove::roll_slope_at(int track, int row, int step) const {
    return is_voice(track) ? own_slope(movement(track, row, kOwnB, step)) * kSlopeMax / kOwnSlopes : value(track, row, kReverse, step);
}

int Groove::step_hits(int track, int row, int step) const { return roll_hits(roll_at(track, row, step)); }

float Groove::step_roll_steps(int track, int row, int step) const { return float(roll_length_at(track, row, step)); }

// ACCELERE: each gap by the one before; from the first to the last, 8 times shorter at most (or longer).
static float rush_ratio(int hits, int rush) { return rush == 0 ? 1.0f : enaga::dsp::exp2(float(rush) * (-3.0f / float(kRushMax)) / float(hits - 1)); }
static float rush_first(int hits, float ratio) {       // the first gap, of the roll's whole length
    float all = 0.0f, gap = 1.0f;
    for (int h = 0; h < hits; h++) all += gap, gap *= ratio;
    return 1.0f / all;
}

float Groove::step_hit_at(int track, int row, int step, int hit) const {
    const int roll = roll_at(track, row, step), hits = roll_hits(roll);
    const float ratio = hits < 2 ? 1.0f : rush_ratio(hits, roll_rush(roll));
    float at = 0.0f, gap = rush_first(hits, ratio);
    for (int h = 0; h < hit; h++) at += gap, gap *= ratio;
    return at * step_roll_steps(track, row, step);
}

void Groove::start_roll(int track, int row, int step, float *velocity) {
    Later &l = rolls_[track * kRows + row];
    l.frames = -1;
    const int roll = roll_at(track, row, step);        // ROULE: 1 (none) to 8 hits
    if (roll == 0) return;
    const int hits = roll_hits(roll);
    if (hits < 2) return;
    // DUREE ROULEMENT: 0 = within the step; up, the roll lasts longer, to a whole bar (16 steps).
    const float steps = float(roll_length_at(track, row, step));   // in whole steps
    l.track = track;
    // PENTE (the drum's own, 0: flat): down, each hit of every roll softer than the one before; up, louder.
    // A swell ends on the note's own force.
    const float factor = enaga::dsp::exp2(float(roll_slope_at(track, row, step)) * (0.6f / float(kSlopeMax)));
    float first = *velocity;
    for (int h = 1; h < hits && factor > 1.0f; h++) first /= factor;
    first = first < 0.05f ? 0.05f : first;
    *velocity = first;
    l.rush = rush_ratio(hits, roll_rush(roll));
    l.every = int32_t(step_frames(track, row) * steps * (l.rush == 1.0f ? 1.0f / float(hits) : rush_first(hits, l.rush)));
    if (l.every < 48) l.every = 48;
    l.frames = l.every;
    rolls_any_ = true;
    l.left = hits - 1;
    l.step = step;
    l.factor = factor;
    l.velocity = first * factor;
}

// ARPEGE (MODE) and RYTHME ARP: the notes held together (a step's chord, the pads held) played one after the other,
// round and round while they're held (a step: for its DUREE), each with its own release. RYTHME ARP: the time from one to the
// next (arp_steps), two beats at 0, faster turned up. A single note repeats (and climbs its octaves). Its top: STRUM.
int32_t Groove::arp_every(int track, int step) const {
    return int32_t(arp_steps(strip_at(track, kArpSpeed, step < 0 ? master_head_ : step)) * step_frames(track, 0));
}

void Groove::arp_rows(Arp &a) {
    a.count = 0;
    for (int n = 0; n < kRows * kNotePages; n++) if (a.row_left[n] != 0) a.rows[a.count++] = int8_t(n);
}

// STRUM (simon): a chord swept once, like a guitar's, by the way ARPEGE says (HAUT, BAS, one then the other from chord to
// chord, HASARD), its own notes only, each for its own DUREE, a little silence from one to the next; then nothing more.
void Groove::strum_add(Strum &s, int mode, int v) {
    if (s.count == 0 && s.rest <= 0) {                // a new sweep (pads pressed one after the other: the same one)
        s.down = mode == 2 ? true : mode == 1 ? false : s.mode == mode ? !s.down : mode == 4;
        s.mode = uint8_t(mode);
        s.frames = 0;
    }
    s.gap = strum_ms(v) * (ENAGA_SAMPLE_RATE / 1000);
    s.rest = kStrumRest;
}

void Groove::strum_note(int track, Strum &s) {
    int row = -1, page = 0, skip = 0;
    if (s.mode == 5) {
        s.seed = s.seed * 1664525u + 1013904223u;
        skip = int((s.seed >> 16) % uint32_t(s.count));
    }
    for (int n = 0; n < kRows * kNotePages; n++) {
        const int code = s.down ? kRows * kNotePages - 1 - n : n, r = code % kRows, q = code / kRows;
        if (!(s.left[r] >> q & 1u)) continue;
        row = r, page = q;
        if (skip-- <= 0) break;
    }
    if (row < 0) { s.count = 0; return; }
    s.left[row] = uint8_t(s.left[row] & ~(1u << page));
    s.count--;
    arp_page_ = page - kPageMax;
    if (s.step == kSongStep) arp_gate_ = s.gate[row];
    else if (s.step < 0 && (s.gone >> row & 1u)) arp_gate_ = ENAGA_SAMPLE_RATE / 10;   // (its pad let go already: a short note)
    s.gone = uint8_t(s.gone & ~(1u << row));
    start_varied(track, row, s.velocity[row], s.step, vary_at(track, s.step));
    arp_page_ = kAnyPage;
    arp_gate_ = 0;
    s.frames += s.gap;
}

// Every note on joins the round (simon: it left some out): a step's notes stay in for their DUREE, a pad's while held,
// whichever started it, so notes on different steps or rows of different lengths, and pads with steps, all play.
void Groove::start_arp(int track, const bool *rows, int step, float velocity) {
    // MUET / SOLO: the sequencer's notes stay out of the round (simon: a muted track still plays by hand, its pads'
    // arpeggio too; a step joining it made the whole round the step's, silent).
    if (step >= 0 && silent(track)) return;
    const int mode = arp_mode(value(track, 0, kFx2, step));   // (GLOBAL's ARPEGE is gone: REPETE in its place)
    int count = 0;
    for (int r = 0; r < kRows; r++) count += rows[r] ? 1 : 0;
    if (count == 0) return;                         // no note on this step: an arpeggio going goes on
    if (mode <= 0) {                                // off: the chord, all at once
        const Vary v = vary_at(track, step);
        for (int r = 0; r < kRows; r++) if (rows[r]) start_varied(track, r, velocity, step, v);
        return;
    }
    const int v = strip_at(track, kArpSpeed, step < 0 ? master_head_ : step);
    if (strumming(v)) {
        const int m = melodic_slot(track);
        Strum &s = strums_[m][step < 0];
        if (step >= 0) while (s.count > 0) strum_note(track, s);   // the chord before, not over: its last notes now, none left out
        if (step >= 0) s.rest = 0;
        strum_add(s, mode, v);
        s.step = int16_t(step);
        for (int r = 0; r < kRows; r++) {
            if (!rows[r]) continue;
            uint32_t pages = step < 0 ? 1u << (octave(track) + kPageMax) : note_pages(track, r, step);
            if (step >= 0 && hush_[m][r] && hush_step_[m][r] == step) pages &= ~uint32_t(hush_[m][r]), hush_[m][r] = 0;   // (just recorded by a pad: heard already)
            s.left[r] = uint8_t(s.left[r] | pages);
            s.gone = uint8_t(s.gone & ~(1u << r));
            s.velocity[r] = velocity;
        }
        s.count = 0;
        for (uint8_t l : s.left) for (uint32_t b = l; b; b &= b - 1) s.count++;
        if (step >= 0 && s.count > 0) s.frames = 0, strum_note(track, s);   // (a pad's: run_later, just after, the pads of this block together)
        return;
    }
    Arp &a = arp_seq_[melodic_slot(track)];
    const bool going = a.frames >= 0 && a.count > 0;
    if (!going) for (int32_t &l : a.row_left) l = 0;
    for (int r = 0; r < kRows; r++) {
        if (!rows[r]) continue;
        if (step < 0) { a.row_left[note_code(r, a.held_page[r])] = -1; continue; }
        const uint32_t pages = note_pages(track, r, step);
        for (int q = -kPageMax; q <= kPageMax; q++) {   // (each octave's note its own place in the round)
            if (!(pages >> (q + kPageMax) & 1u)) continue;
            int32_t &left = a.row_left[note_code(r, q)];
            if (left < 0) continue;                 // (a pad holds it: until let go)
            const int32_t gate = gate_frames(track, step, r, q);
            left = gate > 0 ? gate : 1;
        }
    }
    arp_rows(a);
    a.mode = mode;
    a.velocity = velocity;
    if (step >= 0) a.step = step;
    else if (!going) a.step = kPadArpStep;
    if (going) return;                              // in the round from its next note
    a.at = 0;
    a.again = false;
    a.frames = 0;
    run_arp(track, a);
}

// A pad on a pad or piano track with ARPEGE on: the notes held make the chord, the arpeggio runs while one is held.
void Groove::arp_hold(int track, int row, bool down, float velocity) {
    const int m = melodic_slot(track);
    if (m < 0) return;
    Arp &a = arp_seq_[m];
    if (down && strumming(strip_at(track, kArpSpeed, master_head_))) {   // STRUM: the pad's note, once, held as any pad's
        bool rows[kRows] = {};
        rows[row] = true;
        start_arp(track, rows, -1, velocity);
        return;
    }
    if (!down) {
        a.held &= ~(1u << row);
        int32_t &left = a.row_left[note_code(row, a.held_page[row])];
        if (left < 0) left = 0;
        arp_rows(a);
        if (a.count == 0) a.frames = -1;            // the last let go: it stops (the notes ring out)
        return;
    }
    if ((a.held >> row & 1u) && a.held_page[row] != octave(track)) a.row_left[note_code(row, a.held_page[row])] = 0;
    a.held |= 1u << row;
    a.held_page[row] = int8_t(octave(track));
    bool rows[kRows] = {};
    rows[row] = true;
    start_arp(track, rows, -1, velocity);
}

// The next note: its place on the ladder of the notes held (each octave up: 12 semitones more), by the mode.
void Groove::run_arp(int track, Arp &a) {
    const int n = a.count > 0 ? a.count : 1, kind = a.mode;   // 1 HAUT 2 BAS 3 HAUT-BAS 4 BAS-HAUT 5 HASARD
    const int octaves = arp_octaves(synth_at(track, 0, 3, a.step));   // OCTAVE ARP (its movement on the step too)
    const int ladder = n * octaves;
    int j;
    if (kind == 5) {
        a.seed = a.seed * 1664525u + 1013904223u;
        j = int((a.seed >> 16) % uint32_t(ladder));
    } else if (kind == 1 || kind == 2 || ladder < 3) {
        j = a.at % ladder;
    } else {                                          // there and back, the ends once
        const int period = 2 * ladder - 2, p = a.at % period;
        j = p < ladder ? p : period - p;
    }
    if (kind == 2 || kind == 4) j = ladder - 1 - j;   // (once, after both: in each branch GCC lost the return of the call to `%`, see lost_returns in tools/build.py)
    const int from = a.step == kPadArpStep ? -1 : a.step;
    if (strumming(strip_at(track, kArpSpeed, from < 0 ? master_head_ : from))) { a.frames = 480; return; }   // (turned up to STRUM: no round there; back down, it goes on)
    const int32_t every = arp_every(track, from);
    const int32_t gap = every > 0 ? every : 240;
    // The ladder centred on the chord (simon: it only went up): as much below as above, not by whole octaves (3 notes,
    // OCTAVE ARP 2: the top note an octave down, the chord, its two lowest an octave up).
    const int jj = j - (ladder - n) / 2, up = jj >= 0 ? jj / n : -((n - 1 - jj) / n);
    // HUMAIN (simon: another variation of the arpeggio): each note its own force and length; past half way, the accidents
    // of the old arpeggiators too: a note left out, played twice in its time, or an octave off. The first one always plays.
    const int human = strip_at(track, kHuman, from < 0 ? master_head_ : from);
    const float wild = human > 64 ? float(human - 64) * (1.0f / 63.0f) : 0.0f, dice = wild > 0.0f && a.at > 0 && !a.again ? roll_dice() : 1.0f;
    const bool rest = dice < 0.22f * wild, twice = !rest && dice < 0.44f * wild, off = !rest && !twice && dice < 0.66f * wild;
    const int32_t time = twice ? gap / 2 : a.again ? gap - gap / 2 : gap;
    if (!rest) {
        arp_shift_ = 12 * (up + (off ? (octaves > 1 && up > 0 ? -1 : 1) : 0));
        arp_gate_ = time;                             // each note as long as the gap (its release after)
        const int code = a.rows[jj - up * n];
        arp_page_ = code / kRows - kPageMax;
        start_varied(track, code % kRows, a.velocity, a.step, {0, 0, 0, human, 0});
        arp_page_ = kAnyPage;
        arp_shift_ = 0;
        arp_gate_ = 0;
    }
    a.again = twice;
    if (!twice) a.at++;                               // (twice: the same one again, half a time later)
    a.frames = a.count > 0 ? a.frames + time : -1;    // (from when it was due: no drift from the beat)
}

// ECHO MIDI (every track but the LOOPER, whose loops go round already): the step's notes again REPETITIONS times (1-8), every TEMPS steps (1-16), each one
// softer (the last at about an eighth). Four at once a track, the oldest taken again: echoes go on over the next notes.
void Groove::start_echo(int track, uint32_t rows, int step, float velocity, int32_t gate) {
    if (track == kVoice3 || rows == 0) return;
    const int repeats = strip_at(track, kEchoRepeats, step);
    if (repeats <= 0) return;
    Echo &e = echoes_[track][echo_next_[track]];
    echo_next_[track] = uint8_t((echo_next_[track] + 1) & 3);
    echoing_ |= 1u << track;
    e.every = int32_t(step_frames(track, 0) * echo_every(strip_at(track, kEchoSteps, step)));
    e.frames = e.every;
    e.left = 1 + repeats * 8 / (kSoundMax + 1);
    // Softer each time, the last at about an eighth; FAIBLIT moves it both ways (echo_fall).
    e.factor = enaga::dsp::exp2(-3.0f / float(e.left) * echo_fall(strip_at(track, kEchoFall, step)));
    e.step = step;
    e.rows = rows;
    e.velocity = velocity * e.factor;
    e.gate = gate;
}

void Groove::run_later(uint32_t frames) {
    for (int track = 0; echoing_ >> track; track++) {
        if (!(echoing_ >> track & 1u)) continue;       // (none to come: not read at all)
        bool more = false;
        for (Echo &e : echoes_[track]) {
            if (e.frames < 0) continue;
            more = true;
            e.frames -= int32_t(frames);
            if (e.frames > 0) continue;
            if (e.step == kSongStep) arp_shift_ = e.shift, arp_page_ = e.page;
            if (e.step < 0 && kind(track) != kBass && e.gate > 0) arp_gate_ = e.gate;   // a pad's echo: a note of its own length
            repeat_ = true, left_out_ = false;
            for (int r = 0; r < kRows; r++)
                if (e.rows & (1u << r)) start(track, r, e.velocity, e.step);
            arp_gate_ = 0, arp_shift_ = 0, arp_page_ = kAnyPage, repeat_ = false;
            if (kind(track) == kBass && !left_out_) set_bass_gate(track, e.gate);
            e.velocity *= e.factor;
            e.frames = --e.left > 0 && e.velocity > 0.02f ? e.frames + e.every : -1;
        }
        if (!more) echoing_ &= ~(1u << track);
    }
    bool rolling = false;                              // (no roll under way: the table is not read at all)
    for (int i = 0; rolls_any_ && i < kTrackCount * kRows; i++) {
        Later &l = rolls_[i];
        if (l.frames < 0) continue;
        rolling = true;
        l.frames -= int32_t(frames);
        if (l.frames > 0) continue;
        start(l.track, i % kRows, l.velocity, l.step);
        // FORME: each hit of the roll softer, the same, or louder.
        l.velocity *= l.factor;
        if (l.velocity > 1.3f) l.velocity = 1.3f;
        if (l.rush != 1.0f) l.every = int32_t(float(l.every) * l.rush), l.every = l.every < 48 ? 48 : l.every;
        l.frames = --l.left > 0 ? l.frames + l.every : -1;
    }
    rolls_any_ = rolling;
    for (int k = 0; k < kMelodicCount; k++) {
        for (Strum &s : strums_[k]) {
            if (s.rest <= 0 && s.count == 0) continue;
            s.rest -= int32_t(frames);
            s.frames -= int32_t(frames);
            while (s.count > 0 && s.frames <= 0) strum_note(kMelodic[k], s);
            if (s.count == 0 && s.frames < 0) s.frames = 0;
        }
        Arp &a = arp_seq_[k];
        if (a.frames < 0) continue;
        bool out = false;                              // a step's note over (its DUREE): out of the round
        for (int k = 0; k < a.count; k++) {
            int32_t &left = a.row_left[a.rows[k]];
            if (left > 0 && (left -= int32_t(frames)) <= 0) left = 0, out = true;
        }
        if (out) {
            arp_rows(a);
            if (a.count == 0) { a.frames = -1; continue; }
        }
        a.frames -= int32_t(frames);
        if (a.frames <= 0) run_arp(kMelodic[k], a);
    }
}

int32_t Groove::gate_frames(int track, int step, int row, int page) const {
    const float steps = length_units(track, row, step, page) * (kind(track) == kPiano ? 0.5f : 1.0f);   // piano: half steps (the note's own)
    return int32_t(steps * step_frames(track, row) * note_long_);
}

bool Groove::duplicate(int track) {
    for (int r = 0; r < kRows; r++)
        if (2 * length(track, r) > kMaxSteps) return false;
    for (int r = 0; r < kRows; r++) {
        const int n = length(track, r);
        for (int st = 0; st < n; st++) set_step(track, r, n + st, step(track, r, st));
        for (int p = 0; p < kParamCount; p++) {         // the bass's and the voice's movements are on row 0
            if (r != move_row(track, r, p)) continue;
            for (int st = 0; st < n; st++) pat_->movement_[track][r][p][n + st] = pat_->movement_[track][r][p][st];
        }
        for (int l = 0; l < kPageLanes; l++)
            for (int st = 0; st < n; st++) put_page_movement(track, r, l, n + st, page_movement(track, r, l, st));
    }
    const int bars_now = bars(track);
    for (int r = 0; r < kRows; r++)
        for (int b = 0; b < bars_now && b + bars_now < kBars; b++) {
            pat_->stretch_[track][r][b + bars_now] = pat_->stretch_[track][r][b];
            pat_->count_[track][r][b + bars_now] = pat_->count_[track][r][b];
        }
    if (track == kDrums)                                   // the drums' extra pages of each bar go with it
        for (int r = 0; r < kRows; r++)
            for (int b = 0; b < bars_now && b + bars_now < kBars; b++)
                for (int k = 0; k < 3; k++) {
                    const int from = b * 3 + k, to = (b + bars_now) * 3 + k;
                    pat_->ext_rows_[r][to] = pat_->ext_rows_[r][from];
                    pat_->ext_count_[r][to] = pat_->ext_count_[r][from];
                    for (int p = 0; p < kParamCount; p++)
                        for (int st = 0; st < kSteps; st++) pat_->ext_move_[r][p][to * kSteps + st] = pat_->ext_move_[r][p][from * kSteps + st];
                }
    for (int r = 0; r < kRows; r++) pat_->length_[track][r] = uint8_t(2 * pat_->length_[track][r]);   // last: the copy is there first
    return true;
}

void Groove::reset_track(int track) {
    clear_track(track);
    set_length(track, kSteps);
    for (int r = 0; r < kRows; r++) {
        set_steps_per_bar_only(track, r, kSteps);
        for (int b = 0; b < kBars; b++) { pat_->count_[track][r][b] = kSteps; pat_->stretch_[track][r][b] = kSteps; }   // 16 again
    }
    if (track == kDrums) for (int p = 0; p < kParamCount; p++) kit_[p] = 0;
    for (int r = 0; r < kRows; r++)
        for (int p = 0; p < kParamCount; p++) {
            param_[track][r][p] = int8_t(kParamStart[kind(track)][p]);
            for (int st = 0; st < kMaxSteps; st++) pat_->movement_[track][r][p][st] = int8_t(kNoMovement);
        }
    for (int r = 0; r < kRows; r++) clear_pages(track, r);
    if (track == kDrums) reset_ext();
    for (int r = 0; r < (track == kDrums ? kRows : 1); r++)     // the synthesis settings and their movements
        for (int k = 0; k < (track == kDrums ? kDrumSynth : melodic_slot(track) >= 0 ? kMelodicSynth : 0); k++) {
            if (track == kDrums || k >= kSoundSettings) set_synth(track, r, k, 0);
            clear_synth_movements(track, r, k);
        }
    track_volume_[track] = kTrackVolumeStart;
    track_pan_[track] = 0;
    octave_[track] = 0;
    eq_[0][track] = 0;
    eq_[1][track] = 0;
    for (int k = 0; k < kSoundSettings; k++) sound_[track][k] = int8_t(kSoundStart[kind(track)][k]);   // SON (HASARD...)
    for (int k = 0; k < kToneSettings; k++) set_tone(track, k, 0), clear_tone_movements(track, k);
    for (int w = 0; w < kMixCount; w++) clear_mix_movements(track, w);
    clear_mute_movements(track);
    for (int k = 0; k < strip_count(track); k++) set_strip(track, k, k < kDrumCut ? 0 : strip_start(track, k)), clear_strip_movements(track, k);
}

// The track's settings as made (the knobs), its notes and every movement kept; its instrument stays.
void Groove::reset_settings(int track) {
    if (track < 0 || track >= kTrackCount) return;
    for (int r = 0; r < kRows; r++)
        for (int p = 0; p < kParamCount; p++) param_[track][r][p] = int8_t(kParamStart[kind(track)][p]);
    if (track == kDrums) for (int p = 0; p < kParamCount; p++) kit_[p] = 0;   // (the kit's knobs too)
    for (int r = 0; r < (track == kDrums ? kRows : 1); r++)
        for (int k = 0; k < (track == kDrums ? kDrumSynth : melodic_slot(track) >= 0 ? kMelodicSynth : 0); k++)
            if (track == kDrums || k >= kSoundSettings) set_synth(track, r, k, 0);
    track_volume_[track] = kTrackVolumeStart;
    track_pan_[track] = 0;
    eq_[0][track] = 0;
    eq_[1][track] = 0;
    for (int k = 0; k < kSoundSettings; k++) sound_[track][k] = int8_t(kSoundStart[kind(track)][k]);
    for (int k = 0; k < kToneSettings; k++) set_tone(track, k, 0);
    for (int k = 0; k < strip_count(track); k++) set_strip(track, k, k < kDrumCut ? 0 : strip_start(track, k));
}

void Groove::set_step(int track, int row, int step, bool on) {
    if (step >= kMaxSteps && step < kStepIds && track == kDrums) {
        const int page = (step - kMaxSteps) / kSteps;
        const uint16_t bit = uint16_t(1u << (step % kSteps));
        pat_->ext_rows_[row][page] = on ? uint16_t(pat_->ext_rows_[row][page] | bit) : uint16_t(pat_->ext_rows_[row][page] & ~bit);
        ext_serial_ = ext_serial_ + 1;
        return;
    }
    if (step < 0 || step >= kMaxSteps) return;
    const int bar = step / kSteps;
    const uint16_t bit = uint16_t(1u << (step % kSteps));
    if (melodic_slot(track) >= 0 && !(on && this->step(track, row, step))) pat_->page_mv_[page_slot(track)][row][0][step] = int8_t(kNoMovement);   // (page 0 alone)
    if (on && kind(track) == kBass)                     // one bass note on a step
        for (int r = 0; r < kRows; r++)
            if (r != row) pat_->rows_[track][r][bar] = uint16_t(pat_->rows_[track][r][bar] & ~bit);
    pat_->rows_[track][row][bar] = on ? uint16_t(pat_->rows_[track][row][bar] | bit) : uint16_t(pat_->rows_[track][row][bar] & ~bit);
}

void Groove::set_note(int track, int row, int step, int page, bool on) {
    if (!paged(track) || step < 0 || step >= kMaxSteps || page < -kPageMax || page > kPageMax) { set_step(track, row, step, on); return; }
    const uint32_t was = note_pages(track, row, step), bit = 1u << (page + kPageMax), now = on ? was | bit : was & ~bit;
    if (now == was) return;
    if (now == 0) { set_step(track, row, step, false); return; }
    if (was == 0) set_step(track, row, step, true);
    pat_->page_mv_[page_slot(track)][row][0][step] = int8_t(now == 1u << kPageMax ? kNoMovement : int(now));
}

void Groove::record_note(int track, int row, int p, int step, int page, int value) {
    page = the_page(track, row, step, page);
    if (page != 0) pat_->page_mv_[page_slot(track)][row][page_lane(page, p)][step] =
                       value == kNoMovement ? int8_t(kNoMovement) : clamp_param(p, p == kLength ? own_length(kind(track), value) : value);
    else if (value == kNoMovement) clear_movement(track, row, p, step);
    else record_movement(track, row, p, step, value);
}

bool Groove::move_note(int track, int row, int step, int page, int by) {
    const int to = page + by;
    if (!paged(track) || step >= kMaxSteps || to < -kPageMax || to > kPageMax || !note_on(track, row, step, page) || note_on(track, row, step, to)) return false;
    for (int p : {int(kPitch), int(kLength), int(kVelocity)}) {
        record_note(track, row, p, step, to, note_movement(track, row, p, step, page));
        record_note(track, row, p, step, page, kNoMovement);
    }
    set_note(track, row, step, to, true);
    set_note(track, row, step, page, false);
    return true;
}

int Groove::whole_pitch(int track, int row, int step) const {
    const int m = pitch_movement(track, row, step);
    return m == kNoMovement ? 0 : is_octave_mark_v28(m) ? 12 * (m - kOctaveMarkV28) : pitch_plain(m);
}
uint32_t Groove::shown_pages(int track, int row, int step) const {
    if (paged(track) || !by_pages(track) || !this->step(track, row, step)) return note_pages(track, row, step);
    const int page = whole_pitch(track, row, step) / 12;   // (within an octave of the line's own note: its page)
    return 1u << ((page < -kPageMax ? -kPageMax : page > kPageMax ? kPageMax : page) + kPageMax);
}
int Groove::shown_note(int track, int row, int p, int step, int page) const {
    if (p != kPitch || page == kAnyPage || paged(track) || !by_pages(track)) return note_movement(track, row, p, step, page);
    const int own = this->step(track, row, step) ? whole_pitch(track, row, step) - 12 * page : 0;
    return own == 0 || own < kParamMin[kPitch] || own > kParamMax[kPitch] ? kNoMovement : own;
}
void Groove::record_shown(int track, int row, int p, int step, int page, int value) {
    if (p != kPitch || page == kAnyPage || paged(track) || !by_pages(track)) { record_note(track, row, p, step, page, value); return; }
    const int whole = (value == kNoMovement ? 0 : value) + 12 * page;
    record_note(track, row, kPitch, step, 0, whole == 0 ? kNoMovement : whole);
}
void Groove::set_shown(int track, int row, int step, int page, bool on) {
    if (paged(track) || !by_pages(track)) { set_note(track, row, step, page, on); return; }
    const bool was = this->step(track, row, step);
    if (!on) { if (was && shown_on(track, row, step, page)) set_step(track, row, step, false); return; }
    if (was && shown_on(track, row, step, page)) return;
    set_step(track, row, step, true);
    if (was) record_note(track, row, kLength, step, 0, kNoMovement), record_note(track, row, kVelocity, step, 0, kNoMovement);
    if (!shown_on(track, row, step, page) || was) record_shown(track, row, kPitch, step, page, kNoMovement);
}
bool Groove::can_shift(int track, int row, int step, int octaves) const {
    if (paged(track) || !by_pages(track)) return true;
    const int to = whole_pitch(track, row, step) + 12 * octaves;
    return to >= kParamMin[kPitch] && to <= kParamMax[kPitch];
}
bool Groove::move_shown(int track, int row, int step, int page, int by) {
    if (paged(track) || !by_pages(track)) return move_note(track, row, step, page, by);
    if (!shown_on(track, row, step, page) || !can_shift(track, row, step, by)) return false;
    const int own = shown_note(track, row, kPitch, step, page);
    record_shown(track, row, kPitch, step, page + by, own);
    return true;
}

void Groove::hit(int track, int row, int velocity) {
    request_shift_[track][row] = 0;
    request_velocity_[track][row] = uint8_t(velocity);
    requests_[track][row] = requests_[track][row] + 1;   // written last: audio sees the velocity with it
}

void Groove::hit_shifted(int track, int row, int velocity, int shift) {
    request_shift_[track][row] = int8_t(shift < -60 ? -60 : shift > 60 ? 60 : shift);
    request_velocity_[track][row] = uint8_t(velocity);
    requests_[track][row] = requests_[track][row] + 1;
}

// MIDI OUT: the note on (the row's last one off first), and how long it lasts: a step's note its DUREE, a drum
// 50 ms, a pad played until let go (the arpeggio's notes their own gate).
void Groove::midi_on(int track, int row, int step, float velocity, int page) {
    const int ch = strip_now(track, kMidiOut);
    if (ch <= 0 || midi_hold_ || (step >= 0 && (silent(track) || row_paused(track, row)))) return;   // (muted since it was sequenced; a LOOPER's loop unheard)
    const int code = note_code(row, paged(track) ? page : 0);
    midi_off(track, code);
    const bool pads = track == kDrums || track == kVoice || track == kVoice3;
    const int n = pads ? 36 + row : note(track, row) + pitch(track, row, step, page) + (paged(track) ? arp_shift_ : 0);
    if (n < 0 || n > 127) return;
    const int v = int(velocity * 127.0f + 0.5f);
    wire(0x90 | (ch - 1), n, v < 1 ? 1 : v > 127 ? 127 : v);
    midi_note_[track][code] = int8_t(n), midi_chan_[track][code] = uint8_t((ch - 1) | (step >= 0 ? kMidiStep : 0));
    midi_left_[track][code] = track == kDrums ? int32_t(ENAGA_SAMPLE_RATE / 20) : arp_gate_ > 0 ? arp_gate_
                           : step < 0 ? -1 : gate_frames(track, step, row, page);
    midi_live_[track] = uint8_t(midi_live_[track] + 1);
}

void Groove::wire(int status, int note, int velocity) {
    uint32_t due = wire_base_ + wire_half_;
    bool wait = wired_ && wire_timed_;
    if (wired_ && !wait)                               // (at once, but never before what waits for the same note)
        for (uint32_t i = wires_out_; i != wires_in_; i++) {
            const Wire &w = wires_[i % kWires];
            if (w.note == note && ((w.status ^ status) & 15) == 0) wait = true, due = w.due;
        }
    if (!wait || wires_in_ - wires_out_ >= kWires) {
        const uint8_t m[3] = {uint8_t(status), uint8_t(note), uint8_t(velocity)};
        enaga::midi::send(m, 3);
        return;
    }
    wires_[wires_in_ % kWires] = {due, uint8_t(status), uint8_t(note), uint8_t(velocity)};
    __asm__ __volatile__("" ::: "memory");
    wires_in_ = wires_in_ + 1;
}
void Groove::send_wires(uint32_t block) {
    while (wires_out_ != wires_in_) {
        const Wire w = wires_[wires_out_ % kWires];
        if (int32_t(block - w.due) < 0) return;
        const uint8_t m[3] = {w.status, w.note, w.velocity};
        enaga::midi::send(m, 3);
        wires_out_ = wires_out_ + 1;
    }
}

void Groove::midi_off(int track, int code) {
    if (midi_live_[track] == 0 || midi_note_[track][code] < 0) return;
    wire(0x80 | (midi_chan_[track][code] & 15), midi_note_[track][code], 0);
    midi_note_[track][code] = -1;
    midi_live_[track] = uint8_t(midi_live_[track] - 1);
}

void Groove::midi_tick(uint32_t frames) {
    for (int t = 0; t < kTrackCount; t++) {
        if (!midi_live_[t]) continue;
        for (int r = 0; r < kMidiNotes; r++) {
            if (midi_note_[t][r] < 0) continue;
            // The track muted (or in the shadow of a solo), the note paused: what the steps play there ends at once on the other machine, a
            // pad's note goes on (simon).
            if ((midi_chan_[t][r] & kMidiStep) && (silent(t) || row_paused(t, r % kRows))) { midi_off(t, r); continue; }
            if (midi_left_[t][r] < 0) continue;
            midi_left_[t][r] -= int32_t(frames);
            if (midi_left_[t][r] <= 0) midi_off(t, r);
        }
    }
}

void Groove::hush_all() {
    filed_count_ = midi_late_count_ = 0;
    midi_all_off();
    for (int m = 0; m < kMelodicCount; m++) {
        bass_[m].note_off();
        for (int v = 0; v < kKeyVoices; v++) pads_[m][v].note_off(), pianos_[m][v].note_off(), winds_[m][v].note_off();
        arp_seq_[m] = Arp();
        for (Strum &s : strums_[m]) s = Strum();
    }
    for (int v = 0; v < kVoiceTracks; v++)
        for (int k = 0; k < kVoicePolyphony; k++) voices_[v][k].release(), voice_pad_row_[v][k] = -1;
    for (auto &track : echoes_) for (Echo &e : track) e = Echo();
    echoing_ = 0;
    for (Later &l : rolls_) l = Later();
    rolls_any_ = false;
    for (StemPlay &s : stem_play_) s = StemPlay();
}

void Groove::midi_all_off() {
    for (int t = 0; t < kTrackCount; t++)
        for (int n = 0; n < kMidiNotes; n++) midi_off(t, n);
}

void Groove::lift(int track, int row, int velocity) {
    lift_velocity_[track][row] = uint8_t(velocity);
    lifts_[track][row] = lifts_[track][row] + 1;
}

void Groove::release(int track, int row) {
    if (track != kDrums) releases_[track][row] = releases_[track][row] + 1;
}

void Groove::skip_next(int track, int row, int step, int page) {
    skip_page_[track][row] = int8_t(page);
    skip_step_[track][row] = uint8_t(step);
    skips_[track][row] = skips_[track][row] + 1;
}

// Audio context: a skip asked for is for the next step played, this one, or none.
bool Groove::skipped(int track, int row, uint32_t index) {
    const uint32_t skips = skips_[track][row];
    if (skips == skips_heard_[track][row]) return false;
    skips_heard_[track][row] = skips;
    if (skip_step_[track][row] != index) return false;
    const int page = skip_page_[track][row];
    if (page == kAnyPage || !paged(track)) return true;
    const uint32_t bit = 1u << (page + kPageMax);
    if (!(note_pages(track, row, int(index)) & ~bit)) return true;
    hush_[melodic_slot(track)][row] = uint8_t(bit), hush_step_[melodic_slot(track)][row] = uint8_t(index);   // (its other octaves play)
    return false;
}

// A pad played by hand sounds as its note will once recorded: the hit, times the track's FORCE as a multiplier. On a
// step, the note's own FORCE, the track's a multiplier over it (a note set apart keeps its own, scaled by it: 1 as made).
EASYDAW_STEP_CODE float Groove::note_force(int track, int row, int step, int page) const {
    const float all = float(drum_param(track, row, kVelocity)) / float(kParamStart[kind(track)][kVelocity]);
    if (step < 0) return all;
    const float own = float(value(track, row, kVelocity, step, page)) * (1.0f / float(kAmountMax));
    return note_movement(track, row, kVelocity, step, page) != kNoMovement ? own * all : own;
}

EASYDAW_STEP_CODE void Groove::send_midi(int track, int row, int step, float velocity, int page) {
    if (chains_ && int32_t(starting_at_ - playing_) >= int32_t(kJobHalves) && midi_late_count_ < kLateMidi)   // (ahead: in its job, next_job)
        midi_late_[midi_late_count_++] = {uint8_t(track), uint8_t(row), int16_t(step), starting_at_, velocity, arp_gate_, -2, arp_shift_, page, note_long_, false, 0};
    else {                                             // (the track open: in its job already; a pad's: now)
        const int32_t in = int32_t(starting_at_ - playing_);
        wire_timed_ = chains_ && (step >= 0 || step == kSongStep), wire_half_ = wire_timed_ && in > 0 ? uint32_t(in) : 0;
        midi_on(track, row, step, velocity, page);     // (CANAL OUT: off, nothing)
        wire_timed_ = false, wire_half_ = 0;
    }
}

EASYDAW_STEP_CODE int Groove::voice_for(int m, int code) const {
    const auto on = [&](int v) { return (keys_live_[m] >> v & 1u) && (winds_[m][v].active() || pads_[m][v].active() || pianos_[m][v].active()); };
    for (int v = 0; v < kKeyVoices; v++) if (voice_note_[m][v] == code && on(v)) return v;
    if (!on(code % kRows)) return code % kRows;
    for (int v = kKeyVoices - 1; v >= 0; v--) if (!on(v)) return v;   // (the two past the lines first)
    int old = code % kRows;                             // (none silent: the one longest on its way out)
    for (int v = 0; v < kKeyVoices; v++)
        if (hurried_[m] >> v & 1u && (!(hurried_[m] >> old & 1u) || int32_t(key_order_[m][v] - key_order_[m][old]) < 0)) old = v;
    return old;
}

// ECHO MIDI's repeats come after everything played (simon). One of a note still sounding always plays: it takes that note's
// own voice, so no more voices sound. Another note's only in the hollows: while few enough sound on all the tracks (the
// LOOPER's loops aside), never taking a voice from another note, nor the bass from a note held.
EASYDAW_STEP_CODE bool Groove::repeat_room(int track, int row, int code) const {
    const int own = melodic_slot(track), slot = is_voice(track) ? voice_slot(track) : -1;
    if (track == kDrums && drums_[row].active()) return true;
    if (kind(track) == kBass && own >= 0 && bass_[own].active()) return bass_row_[own] == row || !bass_[own].gate();
    if (slot < 0 && code != kNoCode)
        for (int v = 0; v < kKeyVoices; v++)
            if (voice_note_[own][v] == code && (keys_live_[own] & ~uint32_t(hurried_[own])) >> v & 1u) return true;
    int n = 0;
    for (int s = 0; s < 2; s++) {
        int here = 0;
        for (int v = 0; v < kVoicePolyphony; v++) {
            if (!(voice_live_[s] >> v & 1u)) continue;
            if (s == slot && voice_pad_[s][v] == code) return true;
            here++;
        }
        if (s == slot && here >= kVoicePlayers) return false;
        n += here;
    }
    for (int r = 0; r < kRows; r++) n += drums_[r].active();
    for (int m = 0; m < kMelodicCount; m++) {
        for (uint32_t b = keys_live_[m] & ~uint32_t(hurried_[m]); b; b &= b - 1) n++;
        n += bass_[m].active();
    }
    return n < kRepeatVoices;
}

EASYDAW_STEP_CODE void Groove::start(int track, int row, float velocity, int step) {
    if (uint32_t(track) >= uint32_t(kTrackCount) || uint32_t(row) >= uint32_t(kRows)) return;
    if (filing_ && filed_count_ < kFiledNotes) {        // (not its moment yet: when the track gets there)
        filed_[filed_count_++] = {uint8_t(track), uint8_t(row), int16_t(step), filing_at_, velocity, arp_gate_, -2, arp_shift_, arp_page_, note_long_, repeat_, shade_};
        return;
    }
    if (track == kVoice3 && stem_[row].frames > 0) {    // (muted too: it goes round silent)
        start_stem(row, step, velocity > 0.0f);
        if (velocity > 0.0f && !(step >= 0 && row_paused(track, row))) fired_[track][row] = fired_[track][row] + 1;
        return;
    }
    // MUET / SOLO: the sequencer only (the pads still play). A LOOPER's loop goes round all the same, unheard (loop_settings):
    // heard again, it is where it would have been.
    const bool unheard = step >= 0 && (silent(track) || (track == kVoice3 && row_paused(track, row)));
    if (unheard && (track != kVoice3 || loop_length_[row] < 2 || arp_gate_ > 0)) return;   // (nor a ghost)
    if (paged(track)) {                                 // the pad and the piano: the step's note on each octave page
        played_step_[track][settings_row(track, row)] = int16_t(step);
        track_hits_[track] = track_hits_[track] + 1;
        uint32_t pages = arp_page_ != kAnyPage || step < 0 ? 0u : note_pages(track, row, step);
        uint8_t &hush = hush_[melodic_slot(track)][row];
        if (hush && pages && hush_step_[melodic_slot(track)][row] == step) {
            pages &= ~uint32_t(hush), hush = 0;
            if (pages == 0) return;
        }
        if (pages == 0) start_key(track, row, arp_page_ != kAnyPage ? arp_page_ : step < 0 ? octave(track) : 0, velocity, step);
        else for (int q = -kPageMax; q <= kPageMax; q++)
            if (pages >> (q + kPageMax) & 1u) start_key(track, row, q, velocity, step);
        return;
    }
    velocity *= note_force(track, row, step, 0);
    if (repeat_ && !repeat_room(track, row, is_voice(track) ? voice_code(track, row, step) : kNoCode)) {          // (out by MIDI all the same: the other machine has its own voices)
        left_out_ = true;
        send_midi(track, row, step, velocity, 0);
        return;
    }
    played_step_[track][settings_row(track, row)] = int16_t(step);
    track_hits_[track] = track_hits_[track] + 1;        // (PISTE's ENV FILTRE on the drums and voices: each note)
    if (track == kDrums) {
        const bool by_hand = step < 0;
        if (cuts_open_hat(row))
            for (int r = 0; r < kRows; r++) {
                if (drum_sound_[r] != kHatOpen) continue;
                drums_[r].choke();
                if (by_hand && rows_over_ >> r & 1u) drums_over_[r].choke();
            }
        bool over = false;                              // (an open hat by hand, with a closed one that would cut it)
        for (int r = 0; r < kRows && by_hand && !over && drum_sound_[row] == kHatOpen; r++) over = cuts_open_hat(r);
        if (over) {
            drums_over_[row].set_kit(drum_kit_[row]), drums_over_[row].set_sound(kHatOpen);
            rows_over_ = uint8_t(rows_over_ | 1u << row);
        }
        if (by_hand) hand_over_ = uint8_t((hand_over_ & ~(1u << row)) | uint32_t(over) << row);
        // (its own HASARD: this hit up to 4 semitones off, never none, and its TIMBRE up to half its range)
        const int off = int(shade_ & 7u) - 4, tint = shade_ ? int(shade_ >> 3) * 4 - 64 : 0;
        (over ? drums_over_ : drums_)[row].trigger(velocity, enaga::dsp::semitones(float(pitch(kDrums, row, step) + (shade_ == 0 ? 0 : off < 0 ? off : off + 1))),
                            length_units(kDrums, row, step) * 0.0625f * note_long_,
                            float(value(kDrums, row, kFilter, step)) * 0.01f, amount(kDrums, row, kFx2, step),   // ENVELOPPE
                            float(drum_synth(row, 0, step) + tint) * (1.0f / 127.0f), float(drum_synth(row, 1, step)) * (1.0f / 64.0f),
                            float(drum_synth(row, 2, step)) * (1.0f / 127.0f), float(drum_synth(row, 3, step)) * (1.0f / 127.0f),
                            float(drum_synth(row, 4, step)) * (1.0f / 64.0f), float(tension_notch(drum_synth(row, 5, step))) * (1.0f / 24.0f),
                            float(drum_body(row, 0, step)) * (1.0f / 127.0f), float(drum_body(row, 1, step)) * (1.0f / 127.0f),   // FORME, TENUE
                            sample_length_[row] > 1 ? drum_cut(row, 0, step) : 0.0f, sample_length_[row] > 1 ? drum_cut(row, 1, step) : 1.0f);   // DEBUT, FIN
    } else if (is_voice(track)) {
        start_voice(track, row, velocity, step);
    } else {
        const int m = melodic_slot(track);
        bass_settings(track);
        bass_[m].note_on(note_hz(note(track, row) + pitch(track, row, step)), velocity);   // (the old TON, a transpose, is gone: HAUTEUR does it)
        note_hz_[m] = note_hz(note(track, row) + pitch(track, row, step));
        note_starts_[m] = note_starts_[m] + 1;
        note_age_[m] = 0;                              // (the vibrato counts from here)
        bass_row_[m] = row;
        bass_gate_left_[m] = -1;
    }
    if (unheard) return;
    send_midi(track, row, step, velocity, 0);
    fired_[track][row] = fired_[track][row] + 1;
}

// A pad's or a piano's note: its line, its octave page, on one of its track's voices.
EASYDAW_STEP_CODE void Groove::start_key(int track, int row, int page, float velocity, int step) {
    const int m = melodic_slot(track), code = note_code(row, page);
    velocity *= note_force(track, row, step, page);
    int voice = voice_for(m, code);
    const bool pad = kind(track) == kPad;
    if (pad && !repeat_ && (arp_gate_ <= 0 || step == kSongStep)) {
        // One breath from note to note: the note goes on in the voice of the one before when that one, alone on its track, is over or
        // about to be. Any note still held keeps its own voice, so a chord is never robbed.
        int alone = -1, others = 0;
        const int wind = kPadWinds[instrument_[track]];
        for (int v = 0; v < kKeyVoices; v++)
            if ((keys_live_[m] >> v & 1u) && winds_[m][v].singing() && !(hurried_[m] >> v & 1u)) alone = v, others++;
        if (others == 1 && winds_[m][alone].model() == wind && (winds_[m][alone].ending() || (winds_[m][alone].can_link() && voice_note_[m][alone] == code))) {
            winds_[m][alone].set_link(voice_note_[m][alone] == code ? WindVoice::kAgain : WindVoice::kSlur);
            voice = alone, voice_note_[m][alone] = int8_t(code);
        }
    }
    bool pressed = false;
    // The budget, always (not only when the processor is already full: the guard that measures comes after the
    // fact, a peak has clicked by then): at most kMelodicBudget notes sounding on the three free tracks together
    // (three NAPPE tracks are the heaviest), and each track its own cap. With the processor near full, fewer (lean_).
    {
        // simon (20 Dec): rather fewer notes than clicks. A pad track (NAPPE, winds) plays at most kPadVoices notes
        // at once, a piano kPianoVoices, tails of RELACHE included: over it, the oldest tail goes (in 3 ms, no
        // click), then if all are held the oldest held note. A voice hurried away no longer counts.
        const auto on = [&](int s, int r) {
            return !(hurried_[s] & (1u << r)) && (keys_live_[s] & (1u << r)) && (winds_[s][r].active() || pads_[s][r].active() || pianos_[s][r].active());
        };
        const auto held = [&](int s, int r) { return winds_[s][r].held() || pads_[s][r].held() || pianos_[s][r].held(); };
        const auto away = [&](int s, int r) {
            if (winds_[s][r].active()) winds_[s][r].hurry();
            if (pads_[s][r].active()) pads_[s][r].hurry();
            if (pianos_[s][r].active()) pianos_[s][r].hurry();
            hurried_[s] = uint16_t(hurried_[s] | (1u << r));
        };
        int sounding = 0, all = 0;
        for (int s = 0; s < kMelodicCount; s++)
            for (int r = 0; r < kKeyVoices; r++) {
                if (s == m && r == voice && voice_note_[m][r] == code) continue;   // (struck again)
                const bool o = on(s, r);
                all += o;
                if (s == m) sounding += o;
            }
        const int cap = pad ? kPadVoices : kPianoVoices, lean = lean_ == 0 ? kRows : lean_ == 1 ? 7 : 5;
        const int own = cap < lean ? cap : lean, every = lean_ > 1 ? 12 : kMelodicBudget;
        const int over = sounding + 1 - own, over_all = all + 1 - every;
        const bool hand = step == -1 && !repeat_;
        int gone = 0;
        // While this track is played by hand, what was recorded on it comes last (simon, 26 Dec): over kBehind notes in all, its own
        // go at once, the oldest first, and one that finds no room isn't begun. The hand's notes keep the whole cap. (Computed when due,
        // a track with his notes over its own took audio() past its block: three blocks silent.)
        const bool behind = !hand && !repeat_ && (arp_gate_ <= 0 || step == kSongStep);
        const int crowd = touched_[track] > 0 && (hand || behind) ? sounding + 1 - (cap - kBehind) : 0;
        if (crowd > 0) {
            int by_hand = 0;
            for (int r = 0; r < kKeyVoices; r++) by_hand += on(m, r) && (live_keys_[m] >> r & 1u);
            if (behind && by_hand >= cap - kBehind) { send_midi(track, row, step, velocity, page); return; }   // (the other machine has its own voices)
        }
        if (repeat_ && (over > 0 || over_all > 0) && sounding < cap && all < kMelodicBudget) lean_echoes_[track] = lean_echoes_[track] + 1;
        if (repeat_ && (over > 0 || over_all > 0 || !repeat_room(track, row, code))) { send_midi(track, row, step, velocity, page); return; }
        const int full = sounding + 1 - cap, full_all = all + 1 - kMelodicBudget;   // (lean_ takes tails only, never a held note)
        const auto live = [&](int s, int r) { return (live_keys_[s] >> r & 1u) != 0; };
        // The hand before everything (simon, 23 Dec): this track's oldest first, the sequencer's tails, its held notes (for its own
        // cap only), then the tails of the notes played on the pads; a held one only for another played by hand.
        // A sequencer's note never takes a live one still held: with the cap full of those, it isn't played.
        for (int pass = 0; pass < (step == -1 ? 4 : 3); pass++) {
            const bool held_ok = pass & 1, live_ok = pass >= 2;
            const int most = held_ok ? full : over;
            while ((!live_ok && crowd > most ? crowd : most) > gone) {
                int pick = -1;
                for (int r = 0; r < kKeyVoices; r++)
                    if ((r != voice || voice_note_[m][r] != code) && on(m, r) && (held_ok || !held(m, r)) && live(m, r) == live_ok &&
                        (pick < 0 || int32_t(key_order_[m][r] - key_order_[m][pick]) < 0)) pick = r;
                if (pick < 0) break;
                away(m, pick);
                if (++gone > full) lean_tails_[track] = lean_tails_[track] + 1;
            }
        }
        if (full > gone) return;
        // Then the three tracks' budget: the others' tails, for a note by hand the sequencer's held ones too (this track's last).
        for (int pass = 0; pass < 3; pass++) {
            if (pass == 1 && !hand) continue;
            for (int k = 1; k <= kMelodicCount; k++) {
                const int s = (m + k) % kMelodicCount;
                if (s == m && pass != 1) continue;
                for (int r = 0; r < kKeyVoices && (pass == 1 ? full_all : over_all) > gone; r++)
                    if ((s != m || r != voice || voice_note_[m][r] != code) && on(s, r) && held(s, r) == (pass == 1) && live(s, r) == (pass == 2)) {
                        away(s, r);
                        if (++gone > full_all) lean_tails_[s] = lean_tails_[s] + 1;
                    }
            }
        }
        if (full_all > gone && !hand && arp_gate_ == 0) return;   // (an arpeggio's note: one at a time, the last let go: never left out)
        if (voice_note_[m][voice] != code) voice = voice_for(m, code);   // (now that there is room)
        voice_note_[m][voice] = int8_t(code);
        hurried_[m] = uint16_t(hurried_[m] & ~(1u << voice));
        pressed = step != -1 && voice_note_[m][voice] == code && live(m, voice) && on(m, voice) && held(m, voice);   // (the note a pad holds: struck again, still the hand's)
        live_keys_[m] = uint16_t(step == -1 || pressed ? live_keys_[m] | (1u << voice) : live_keys_[m] & ~(1u << voice));
        key_order_[m][voice] = ++key_clock_;
    }
    const float hz = note_hz(note(track, row) + pitch(track, row, step, page) + arp_shift_);
    note_age_[m] = 0;                               // (RETARD VIB counts from here)
    note_hz_[m] = hz;
    sub_dt_[m][voice] = hz * (0.5f / float(ENAGA_SAMPLE_RATE));   // (SUB)
    note_starts_[m] = note_starts_[m] + 1;
    const float a = enaga::dsp::exp2(float(son(track, 0) - 5) * 0.6f), b = enaga::dsp::exp2(float(son(track, 1) - 5) * 0.5f);
    const int32_t gate = pressed ? -1 : arp_gate_ > 0 ? arp_gate_ : step == -1 ? -1 : gate_frames(track, step, row, page);   // a pad held: until it's let go
    const float filter = kMadeFilter[kind(track)];   // (FILTRE: the track's analog filter, after the instrument)
    const float length = 0.4f;   // how long it rings: RELACHE's alone (a note's DUREE only says when it's let go, simon)
    const int model = instrument_[track];
    if (chip(track)) chip_settings(track);         // (8 BITS: the knobs at this step)
    keys_live_[m] = uint16_t(keys_live_[m] | 1u << voice);   // (mix_keys looks only at the voices that may sound)
    if (pad) {                                                              // its length is the gate
        pads_[m][voice].set_breath(mod_of(track, 8, step)), winds_[m][voice].set_breath(mod_of(track, 8, step));
        if (model == kPadChip) pads_[m][voice].start_chip(&chip_set_[m], hz, velocity, gate);   // 8B NAPPE (chip.hpp)
        else if (model == kPadPad) pads_[m][voice].start(hz, velocity, gate, filter, 1.0f, a, b);
        else {
            bool tied = false;                                                      // (another note still sings: slurred, no tongue)
            for (int v = 0; v < kKeyVoices; v++) tied = tied || (v != voice && winds_[m][v].singing());
            winds_[m][voice].set_tied(tied);
            if (model == kPadCello) { const float s = float(synth_at(track, 0, kSoundSettings + 6, step)); winds_[m][voice].set_stroke(s <= 64.0f ? s * (1.0f / 128.0f) : 0.5f + (s - 64.0f) * (1.0f / 126.0f)); }   // ARCHET
            winds_[m][voice].start(kPadWinds[model], hz, velocity, gate, filter, 1.0f, b, a);
        }
    } else {
        pianos_[m][voice].set_chip(&chip_set_[m]);                                  // (8B PIANO: its own knobs, chip.hpp)
        pianos_[m][voice].set_touch(mod_of(track, 3, step), mod_of(track, 5, step));      // ATTAQUE, INHARMONIE
        pianos_[m][voice].set_shape(mod_of(track, 8, step), mod_of(track, 9, step), mod_of(track, 10, step));   // MARTEAU CORPS AMORTI
        pianos_[m][voice].set_mallet(mod_of(track, 0, step));                      // DURETE (CYMBALUM)
        pianos_[m][voice].start(hz, velocity, gate, filter, length * b * (1.0f + 3.0f * mod_of(track, 4, step)),   // BRILLANT, RELACHE, DECLIN
                            model == kPianoCymbalum ? a : a * (1.0f + 2.0f * mod_of(track, 0, step)), model);                              // DURETE
    }
    send_midi(track, row, step, velocity, page);
    fired_[track][row] = fired_[track][row] + 1;
}

// A piece of a voice's recording, as its track plays it (VoiceMode). All three alike (version 25): each pad its own
// DEBUT and FIN (fine, 254 steps), VOLUME, HAUTEUR, ENVERS; SON A ATTAQUE and B RELACHE (the volume's envelope).
//   - SPLIT (voice 1): the row's slice (cut where the sounds start), DEBUT and FIN moving its ends (anywhere: they
//     may overlap others'); played once (DUREE: how much of it); HASARD: now and then another slice; BEGAIE, ROBOT.
//   - KEY (voice 2): DEBUT to FIN at the row's note, held as a pad is (round and round while the note lasts: DUREE
//     steps, or the pad held), then RELACHE; GRAIN (held there, the more the stiller) and NUAGE.
//   - LOOPER (voice 3): the row's own sound, DEBUT to FIN, round and round while the note lasts (DUREE steps, up to 4
//     bars, or the pad held), then RELACHE; a step starts it again from DEBUT. ROBOT, BEGAIE (a shorter loop).
EASYDAW_STEP_CODE float Groove::roll_dice() {
    dice_ = dice_ * 1664525u + 1013904223u;
    return float(dice_ >> 16) * (1.0f / 65536.0f);
}

EASYDAW_STEP_CODE int Groove::voice_setting(int track, int k, int step) const { return step < 0 ? strip_now(track, k) : strip_at(track, k, step); }

EASYDAW_STEP_CODE void Groove::start_voice(int track, int row, float velocity, int step) {
    const int slot = voice_slot(track), mode = voice_mode(slot);
    const int sound = mode == kLoop ? kRows + kVoiceTracks + row : kRows + slot;
    const float *data = worn_[sound];
    const volatile uint32_t *length_of = mode == kLoop ? &loop_length_[row] : &voice_length_[slot];
    const uint32_t length = *length_of;
    if (length < 2) return;
    const bool taped = tape_free_ && mode == kLoop && step >= 0 && arp_gate_ <= 0;
    if (taped && tape_loop(row) >= 0) return;            // (a free tape: it goes round, no step starts it again)
    float from = 0.0f, to = float(length - 1);
    float semitones = float(pitch(track, row, step)) + own_tune(value(track, row, kDrumPan, step));   // the pad's own HAUTEUR too (a correction: +-4 semitones)
    const auto with = [&](int k, int v, int least = 0, int most = kSoundMax) { return pad_with(track, row, k, step, v, least, most); };   // (this pad's own over the track's)
    const int cuts = with(mode == kMelody ? kPadGrain : kPadStutter, value(track, row, kFx1, step));   // (the LOOPER's two: loop_settings)
    const float fx1 = float(cuts) * (1.0f / float(kAmountMax));
    const float fx2 = float(with(mode == kMelody ? kPadCloud : kPadRobot, value(track, row, kFx2, step))) * (1.0f / float(kAmountMax));
    const float attack = float(with(kPadAttack, voice_son(track, 0))) * (1.0f / float(kSoundMax)), loose = float(with(kPadRelease, voice_son(track, 1))) * (1.0f / float(kSoundMax));
    const bool reverse = value(track, row, kReverse, step) > 0;                 // ENVERS
    float mine[kSoundSettings];
    for (int k = 0; k < kSoundSettings; k++) mine[k] = son(track, k);
    VoiceShape shape;
    shape.pitch = heard_pitch_[sound], shape.pitch_count = heard_pitches_[sound];   // ROBOT: the sound's own pitch
    shape.attack = voice_attack(attack);                                       // ATTAQUE
    shape.release = voice_release(loose);                                     // RELACHE
    shape.soft = 0.0f;
    const float units = length_units(track, row, step) * note_long_;
    const bool ghost = step >= 0 && arp_gate_ > 0;     // (FANTOMES)
    const int32_t gate = arp_gate_ > 0 ? arp_gate_ : step < 0 ? -1 :   // (a pad held; its echoes and the ghosts: a length of their own)
                         int32_t((track == kVoice && units > 16.0f ? 16.0f + (units - 16.0f) * 3.0f : units) * step_frames(track, 0));
    float grain = 0.0f, cloud = 0.0f, robot = 0.0f;
    Slowing slowed;
    if (mode == kChop) {
        const float tail = 4.0f * loose * loose;   // RELACHE: 0 none, to 4 s
        int piece = row;
        dice_ = dice_ * 1664525u + 1013904223u;
        if (float((dice_ >> 16) % 1000u) * 0.01f < mine[3]) piece = int((dice_ >> 8) % uint32_t(kRows));   // HASARD
        const float whole = float(length - 1), unit = whole * (1.0f / float(2 * kFineMax));
        from = float(slices_[slot][piece]) + float(value(track, piece, kStart, step)) * unit;   // DEBUT, FIN: moved
        to = (piece + 1 < kRows ? float(slices_[slot][piece + 1]) : whole) + float(value(track, piece, kEnd, step)) * unit;
        from = from < 0.0f ? 0.0f : from > whole - 240.0f ? whole - 240.0f : from;
        to = to > whole ? whole : to < from + 240.0f ? from + 240.0f : to;
        shape.robot_hz = enaga::dsp::exp2(float(with(kPadVoice, strip_at(track, kRobotVoice, step < 0 ? master_head_ : step), -64, 64)) * (1.5f / 64.0f));   // VOIX ROBOT: above or below the sound's pitch
        robot = fx2;                                                        // ROBOT
        const int slow = with(kPadSlow, voice_setting(track, kSplitSlow, step), -kSoundMax);
        if (fx1 > 0.0f || slow != 0) {           // BEGAIE: its start over and over, as long as the slice lasts
            const float keep = enaga::dsp::clamp(units * 0.0625f, 0.0f, 1.0f);
            const float span = (to - from) * keep;
            const int cut = choice_of(cuts, kStutterChoices);   // a half to a 32nd of it
            const float more = float(slow) * (5.0f / float(kSoundMax));                  // ACCELERE's left: up to 5 halvings more at first, gone by the end; right (under 0): none at first, all at the end (as the LOOPER's)
            slowed = {from, span, float(cut), more, span / enaga::dsp::semitones(semitones)};
            to = from + span / enaga::dsp::exp2(float(cut) + (more > 0.0f ? more : 0.0f));
            if (to - from < 480.0f) to = from + 480.0f;
            shape.loop = true;
            shape.seam = 0.003f;
            shape.gate = int32_t(span / enaga::dsp::semitones(semitones));
            if (step == kSongStep && arp_gate_ < shape.gate) shape.gate = arp_gate_;   // (its pad let go then)
            shape.release = 0.01f + tail;
        } else {                                // played once: DUREE, how much of it
            const float keep = enaga::dsp::clamp(units * 0.0625f, 0.0f, 1.0f);
            to = from + (to - from) * keep;
            if (to - from < 240.0f) to = from + 240.0f;
            if (tail > 0.0f) {                  // RELACHE: past its end (DUREE's too) the sound goes on, fading
                const float rate = enaga::dsp::semitones(semitones), more = (tail + 0.01f) * float(ENAGA_SAMPLE_RATE) * rate;
                shape.once = int32_t((to - from) / rate);
                shape.release = tail;
                if (reverse) from = from > more ? from - more : 0.0f;
                else to = to + more < whole ? to + more : whole;
            }
        }
    } else if (mode == kMelody) {
        semitones += float(note(track, row));
        fine_span(track, row, step, length, &from, &to);
        for (int k = 2; k < 4; k++) mine[k] = float(with(k == 2 ? kPadSize : kPadTune, sound_now(track, k))) * (10.0f / float(kSoundMax));
        shape.size = enaga::dsp::exp2(float(mine[2] - 5) * 0.4f);          // TAILLE (of the grains)
        shape.scatter = mine[3] * mine[3] * 0.04f;                   // HAUTEUR: 1 semitone at 5, 4 at 10
        if (mine[3] > 0 && shape.scatter < 0.2f) shape.scatter = 0.2f;
        const int a = step < 0 ? kNoMovement : movement(track, row, kOwnA, step), b = step < 0 ? kNoMovement : movement(track, row, kOwnB, step);
        grain = a == kNoMovement ? fx1 : float(a) * (1.0f / float(kAmountMax));   // GRAIN (MATIERE: the note's own)
        cloud = b == kNoMovement ? fx2 : float(b) * (1.0f / float(kAmountMax));   // NUAGE
        shape.loop = grain <= 0.0f;                                         // (grains: they wait, held)
        shape.seam = 0.01f;
        shape.gate = gate;
    }
    const float g = float(value(track, row, kDrumGain, step)) * (1.0f / float(kDrumGainStart));   // VOLUME
    float loop_base = 0.0f, loop_ratio = 1.0f;
    if (mode == kLoop) {
        LoopSettings l;
        loop_settings(row, step, length, &l, 0.0f, this_turn_);
        from = l.from;
        to = l.to;
        shape.loop = true;
        shape.seam = l.seam;
        if (attack == 0.0f && loop_clean(row, length, l)) shape.attack = 0.0005f;
        shape.gate = gate;
        robot = l.robot;
        shape.robot_hz = enaga::dsp::exp2(float(with(kPadVoice, strip_now(track, kRobotVoice), -64, 64)) * (1.5f / 64.0f));   // VOIX ROBOT (A2, as SPLIT's)
        loop_base = velocity, loop_ratio = l.ratio;     // (SUIT TEMPO: right from its first frame)
        velocity *= l.level;
        for (int v = 0; v < kVoicePolyphony; v++)           // this sound again: from its start (the last one gone quickly)
            if (loop_row_[v] == row && !ghost) voices_[slot][v].choke();   // (a ghost: over it, soft)
    } else {
        velocity *= g * g;
    }
    // VARIATION (SPLIT, KEY): each hit a little late in the sound, off its pitch and softer, never twice the same.
    const int vary = mode == kLoop ? 0 : with(kPadVary, voice_setting(track, kVoiceVary, step));
    if (vary > 0) {
        const float v = float(vary) * (1.0f / float(kSoundMax)), late = 960.0f * v * roll_dice();   // (20 ms at most)
        semitones += (mode == kChop ? 0.8f : 0.4f) * v * (roll_dice() - 0.5f);
        velocity *= 1.0f - 0.35f * v * roll_dice();
        if (to - from > late + 960.0f) { if (reverse) to -= late; else from += late; }
    }
    // A free voice, or else the one playing longest: 6 at most (grains cost), the LOOPER's 8 sounds 8. The hand first (simon): the
    // sequencer's go before those played on the pads, let go before held; those it never takes (this note is left out).
    int pick = 0;
    SliceVoice *voices = voices_[slot];
    const int players = mode == kLoop ? kVoicePolyphony : kVoicePlayers;
    const bool hand = step < 0 && !repeat_;
    const auto worth = [&](int v) { return !voices[v].active() ? 0 : !(voice_hand_[slot] >> v & 1u) ? 1 : voices[v].going() ? 3 : 2; };
    for (int v = 1; v < players; v++) {
        const int a = worth(v), b = worth(pick);
        if (a < b || (a == b && a > 0 && voices[v].age() > voices[pick].age())) pick = v;
    }
    if (lean_ > 0 && mode != kLoop && !repeat_) {                    // the processor near full: past 3 at once (2), a tail makes room, never a held one
        int sounding = 0, tail = -1;
        for (int v = 0; v < players; v++)
            if (voices[v].active()) {
                sounding++;
                if (!voices[v].going() && (tail < 0 || worth(v) < worth(tail) || (worth(v) == worth(tail) && voices[v].age() > voices[tail].age()))) tail = v;
            }
        if (tail >= 0 && tail != pick && sounding >= (lean_ > 1 ? 2 : 3)) { pick = tail; lean_tails_[track] = lean_tails_[track] + 1; }
    }
    // A note is two voices at most (simon): the new one and the one before it, ringing on; what is older goes in 10 ms. A pad
    // held is the one kept. With no voice free, the note's own are taken before another note's.
    if (mode != kLoop) {
        const int own = voice_code(track, row, step);
        const auto same = [&](int v) { return voices[v].active() && voice_pad_[slot][v] == own; };
        const auto by_hand = [&](int v) { return voice_pad_row_[slot][v] >= 0 && voices[v].going(); };
        int kept = -1, old = -1;
        for (int v = 0; v < players; v++)
            if (same(v) && (kept < 0 || (by_hand(v) != by_hand(kept) ? by_hand(v) : voices[v].age() < voices[kept].age()))) kept = v;
        for (int v = 0; v < players; v++)
            if (same(v) && v != kept) voices[v].choke(), old = v;
        if (voices[pick].active() && kept >= 0) pick = old >= 0 ? old : hand || !by_hand(kept) ? kept : pick;
        if (!hand && worth(pick) == 3) return;           // (every one of them held by a pad)
        voice_pad_[slot][pick] = int8_t(own);
    }
    voice_hand_[slot] = uint8_t((voice_hand_[slot] & ~(1u << pick)) | uint32_t(hand) << pick);
    voice_live_[slot] |= uint8_t(1u << pick);            // (mix_voice and update_loops look only at these)
    voices[pick].start(data, length_of, from, to, mode == kLoop ? loop_ratio : enaga::dsp::semitones(semitones),
                       velocity, float(value(track, row, kFilter, step)) * 0.01f, grain, cloud, reverse, robot, shape);
    if (mode == kChop && (slowed.more != 0.0f || slowing_any_)) slowing_[pick] = slowed, slowing_any_ = true;
    if (mode == kLoop) voices[pick].set_brake(with(kPadFrom, voice_setting(track, kVoiceFrom, step)));   // ARRET BANDE
    if (mode == kChop) {                                 // CHUTE HAUTEUR: up to two octaves off at the start, back on its note in 0.1 s
        const int fall = with(kPadFrom, voice_setting(track, kVoiceFrom, step), -64, 64);
        if (fall != 0) voices[pick].come_from(float(fall) * (24.0f / 64.0f), 0.04f);
    } else if (mode == kMelody) {                        // GLISSE: from the note before (a chord's: all from the one before it)
        const int last = glide_voice_[slot], glide = with(kPadFrom, voice_setting(track, kVoiceFrom, step));
        const bool chord = last >= 0 && last != pick && voices[last].active() && voices[last].age() < 1440;
        if (!chord) glide_from_[slot] = last < 0 ? semitones : glide_last_[slot];
        glide_last_[slot] = semitones, glide_voice_[slot] = int8_t(pick);
        const float off = glide_from_[slot] - semitones;
        if (glide > 0 && off != 0.0f)
            voices[pick].come_from(enaga::dsp::clamp(off, -36.0f, 36.0f), 0.01f * enaga::dsp::exp2(float(glide) * (5.0f / float(kSoundMax))));
    }
    if (mode != kLoop) for (int k = 0; k < 2; k++) voice_set_[slot][pick][k] = int16_t(voice_raw(track, row, k));
    voice_turned_[slot] = uint8_t(voice_turned_[slot] & ~(1u << pick));
    voice_row_[slot] = row;
    voice_of_row_[slot][row] = int8_t(pick);
    row_of_voice_[slot][pick] = int8_t(row);
    voice_pad_row_[slot][pick] = int8_t(step < 0 && mode != kLoop && arp_gate_ == 0 ? row : -1);   // held by a pad: let go with it (render)
    if (mode == kLoop) {
        loop_row_[pick] = int8_t(ghost ? -1 : row);    // (a ghost: nobody's loop)
        loop_step_[pick] = int8_t(step);
        loop_turn_[pick] = this_turn_;
        loop_held_[pick] = step < 0 && step != kSongStep;
        loop_velocity_[pick] = loop_base;
        loop_ratio_[pick] = tape_free_ ? loop_ratio / tape_rate_ : loop_ratio;
        tape_loops_ = uint8_t(tape_loops_ & ~(1u << pick));
        if (taped) {                                    // where the tape is by now
            const float whole = float(length - 2), back = float(int32_t(tape_edge_ - starting_at_) * int32_t(kHalfFrames)) * tape_rate_;
            if (tape_fresh_ > 0) tape_at_ = back / tape_frames_, tape_fresh_ = 0;   // (PLAY: from its very start, its attack whole)
            float place = tape_at_ * tape_frames_ - back;
            while (place < 0.0f) place += whole;
            while (place >= whole) place -= whole;
            tape_loops_ = uint8_t(tape_loops_ | 1u << pick);
            voices[pick].hold(), voices[pick].go_to(place);
        }
    }
}

// KEY, LOOPER: DEBUT to FIN of the whole sound (each 0 to 254 steps of it; FIN before DEBUT: swapped).
void Groove::fine_span(int track, int row, int step, uint32_t length, float *from, float *to) const {
    int a = value(track, row, kStart, step) + kFineMax, b = value(track, row, kEnd, step) + kFineMax;
    if (b < a) { const int c = a; a = b; b = c; }
    const float whole = float(length - 1), unit = whole * (1.0f / float(2 * kFineMax));
    *from = float(a) * unit;
    *to = float(b) * unit;
    if (*to - *from < 480.0f) {
        *to = *from + 480.0f < whole ? *from + 480.0f : whole;
        *from = *to - 480.0f > 0.0f ? *to - 480.0f : 0.0f;
    }
}

// LOOPER: a sound's settings as they are now (the knobs, its step's movements): read when it starts and again each
// block while it goes round, so turning a knob is heard at once. Each sound its own DEBUT, FIN, VOLUME, HAUTEUR and
// ENVERS; BEGAIE (FUNC + D) halves what goes round up to five times.
void Groove::loop_settings(int row, int step, uint32_t length, LoopSettings *l, float progress, int turn) const {
    const int t = kVoice3;
    fine_span(t, row, step, length, &l->from, &l->to);
    // BEGAIE: the loop's start over and over (a half down to a 32nd). ACCELERE: up to 5 halvings more (almost a ring),
    // coming as the note goes, or at first and gone as it goes (its left, kept over 0). progress 0 to 1: its length, or 2 s held.
    const int a = step < 0 ? kNoMovement : movement(t, row, kOwnA, step), b = step < 0 ? kNoMovement : movement(t, row, kOwnB, step);   // (LECTURE: the note's own)
    const int cut = turn >> 1 ? turn >> 1 : a == kNoMovement ? choice_of(pad_with(t, row, kPadStutter, step, value(t, row, kFx2, step)), kStutterChoices) : a;
    const int slow = pad_with(t, row, kPadSlow, step, voice_son(t, 3), -kSoundMax);
    const float gone = progress < 1.0f ? progress : 1.0f, more = float(slow) * (5.0f / float(kSoundMax)) * (slow > 0 ? 1.0f - gone : -gone);
    if (cut > 0 || more > 0.0f) {
        float span = (l->to - l->from) / enaga::dsp::exp2(float(cut) + more);
        if (span < 480.0f) span = 480.0f;
        l->to = l->from + span < float(length - 1) ? l->from + span : float(length - 1);
    }
    l->ratio = enaga::dsp::semitones(float(pitch(t, row, step)) + own_tune(value(t, row, kDrumPan, step)));   // + its HAUTEUR (+-4 semitones)
    if (tape_free_) l->ratio *= tape_rate_;                     // (its own speed, away from the song's)
    else if (const float base = loop_base_[row]; base > 0.0f) {      // SUIT TEMPO: the song's against its own (at once: eased, it would come late until its next note)
        const float bent = (outside_ && stem_beat_ > 0.0f ? stem_beat_ : beat_step_) * (60.0f * float(ENAGA_SAMPLE_RATE)) / base;
        if (bent > 0.0f && (bent > 1.00001f || bent < 0.99999f)) l->ratio *= enaga::dsp::clamp(bent, 0.25f, 4.0f);
    }
    l->filter = float(value(t, row, kFilter, step)) * 0.01f;
    l->robot = b == kNoMovement ? float(pad_with(t, row, kPadRobot, step, value(t, row, kFx1, step))) * (1.0f / float(kAmountMax)) : float(b) * (1.0f / float(kAmountMax));   // ROBOT
    l->reverse = (value(t, row, kReverse, step) > 0) != ((turn & 1) != 0);   // ENVERS (VARIATION's turn: the other way)
    l->soft = 0.0f;
    // ENVELOPPE (SON 3): the dip where it goes round. 64: 10 ms as always, lower down to 3 ms, higher up to half the
    // piece (each repeat a swell: a tremolo, with a short BEGAIE almost a ring).
    const int env = pad_with(t, row, kPadVary, step, voice_son(t, 2));
    const float piece = (l->to - l->from) / (l->ratio * float(ENAGA_SAMPLE_RATE));
    l->seam = env <= 64 ? 0.003f + 0.007f * float(env) * (1.0f / 64.0f)
                        : enaga::dsp::clamp(0.01f + float(env - 64) * (1.0f / 63.0f) * (0.5f * piece - 0.01f), 0.01f, 0.5f);
    // As recorded here, whole: it begins and ends at 0 by itself, its first beat keeps all its attack.
    if (env == 64 && loop_clean(row, length, *l)) l->seam = 0.001f;
    if (l->seam > 0.5f * piece && piece > 0.0f) l->seam = 0.5f * piece;
    if (l->seam < 0.001f) l->seam = 0.001f;
    const float g = float(value(t, row, kDrumGain, step)) * (1.0f / float(kDrumGainStart));   // VOLUME: 103 as recorded
    l->level = g * g;
    // Muted (its pad held + STOP, the track, a solo) or being recorded over: it goes round unheard. (Not 0: set_level glides to
    // it by parts of itself, never a click.)
    if (step >= 0 && (row_paused(t, row) || silent(t))) l->level = kLoopUnheard;
    if (loop_hush_ >> row & 1u) l->level = kLoopUnheard;
}

// SPLIT's ACCELERE: what goes round grows back, a stutter that slows down, or shrinks, one that speeds up (every 4 blocks, each
// piece in its turn; none of them: not looked at).
void Groove::slow_down() {
    const int slot = voice_slot(kVoice);
    slowing_turn_++;
    bool any = false;
    for (int v = 0; v < kVoicePlayers; v++) {
        Slowing &s = slowing_[v];
        if (s.more == 0.0f) continue;
        if (!(voice_live_[slot] & (1u << v)) || !voices_[slot][v].going()) { s.more = 0.0f; continue; }
        any = true;
        if (((v ^ slowing_turn_) & 3) != 0) continue;
        const float at = float(voices_[slot][v].age()) / (s.frames > 1.0f ? s.frames : 1.0f), gone = at < 1.0f ? at : 1.0f;
        const float size = s.span / enaga::dsp::exp2(s.cut + s.more * (s.more > 0.0f ? 1.0f - gone : -gone));
        voices_[slot][v].loop_to(s.from + (size < 480.0f ? 480.0f : size));
    }
    slowing_any_ = any;
}

// SPLIT's ROBOT, KEY's GRAIN and NUAGE turned while a note sounds: heard at once (simon, 24 Dec), not from the next note on. Only what the hand
// moved since the note began: its own step's settings and movements stay as it was played with.
EASYDAW_SMALL_CODE int Groove::voice_raw(int track, int row, int which) const {   // the setting as the knob has it, the pad's own over it
    const int pad = track == kVoice ? kPadRobot : which ? kPadCloud : kPadGrain, p = track == kVoice || which ? kFx2 : kFx1;
    const int v = param(track, row, p) + strip_get(track, kPadOwn + row * 8 + pad);
    return v < 0 ? 0 : v > kAmountMax ? kAmountMax : v;
}
EASYDAW_SMALL_CODE void Groove::follow_voices(int track, uint32_t frames) {
    const int slot = voice_slot(track);
    for (int v = 0; v < kVoicePlayers; v++) {
        if (!(voice_live_[slot] >> v & 1u)) continue;
        const int row = row_of_voice_[slot][v];
        if (row < 0 || row >= kRows) continue;
        const int a = voice_raw(track, row, 0), b = track == kVoice ? a : voice_raw(track, row, 1);
        int16_t *const set = voice_set_[slot][v];
        if (a != set[0] || b != set[1]) set[0] = int16_t(a), set[1] = int16_t(b), voice_turned_[slot] = uint8_t(voice_turned_[slot] | 1u << v);
        if (!(voice_turned_[slot] >> v & 1u)) continue;
        if (track == kVoice) voices_[slot][v].robot_to(float(a) * (1.0f / float(kAmountMax)), frames);
        else voices_[slot][v].grains_to(float(a) * (1.0f / float(kAmountMax)), float(b) * (1.0f / float(kAmountMax)));
    }
}

void Groove::update_loops() {
    const int slot = voice_slot(kVoice3);
    loops_turn_++;
    for (int v = 0; v < kVoicePolyphony; v++) {
        // (each loop's every other job, heard within 11 ms as the drums' (drum_now): 8 loops read 48 lines of the
        // song's tables a block; ACCELERE moves with the note's age: every block then)
        if (!(voice_live_[slot] & (1u << v))) continue;
        SliceVoice &voice = voices_[slot][v];
        const int row = loop_row_[v];
        if (row < 0 || row >= kRows || (((v ^ loops_turn_) & 1) != 0 && pad_with(kVoice3, row, kPadSlow, loop_step_[v], voice_son(kVoice3, 3), -kSoundMax) == 0) || !voice.going()) continue;
        const uint32_t length = loop_length_[row];
        if (length < 2) continue;
        LoopSettings l;
        const int step = loop_step_[v];
        const float span = step < 0 ? 96000.0f : length_units(kVoice3, row, step) * step_frames(kVoice3, 0);
        loop_settings(row, step, length, &l, float(voice.age()) / (span > 1.0f ? span : 1.0f), loop_turn_[v]);
        voice.set_level(l.level * loop_velocity_[v]);
        voice.set_brake(pad_with(kVoice3, row, kPadFrom, step, voice_setting(kVoice3, kVoiceFrom, step)));
        voice.retune(l.from, l.to, l.ratio, l.filter, l.robot, l.reverse, l.soft, l.seam);
        loop_ratio_[v] = tape_free_ ? l.ratio / tape_rate_ : l.ratio;
    }
}

// ---- the LOOPER as a free tape ----
EASYDAW_SMALL_CODE int Groove::tape_loop(int row) const {
    for (int v = 0; v < kVoicePolyphony; v++)
        if (tape_loops_ >> v & 1u && loop_row_[v] == row && voices_[voice_slot(kVoice3)][v].going()) return v;
    return -1;
}
// Before the LOOPER's frames from `at` on: the tape's speed, eased as a motor (about 60 ms: a jump clicked, a glide is a tape's),
// the same for all its loops, so they stay together to the frame.
EASYDAW_SMALL_CODE void Groove::run_tape(uint32_t at, uint32_t frames) {
    SliceVoice *const voices = voices_[voice_slot(kVoice3)];
    const bool free = tape_mode() == kTapeFree;
    const auto turning = [&](int v) { return loop_row_[v] >= 0 && loop_step_[v] >= 0 && voices[v].going(); };
    if (free && !tape_free_) {                         // let loose while it plays: from where its loops are, none cut
        tape_free_ = true, tape_rate_ = 1.0f;
        tape_frames_ = 4.0f * float(tape_bars()) / beat_step_;
        const float along = (chains_ ? beats_[at / kJobHalves % (2 * kRingJobs)] : beat_block_) * 0.25f / float(tape_bars());
        tape_at_ = along - float(int(along));
        tape_loops_ = 0;
        for (int v = 0; v < kVoicePolyphony; v++)
            if (turning(v)) voices[v].hold(), tape_loops_ = uint8_t(tape_loops_ | 1u << v);
    } else if (!free && tape_free_) {                  // back on the bars (join puts each in its place): at their speed again
        tape_free_ = false, tape_rate_ = 1.0f;
    }
    if (!free) return;
    const float frames_now = 4.0f * float(tape_bars()) / beat_step_;
    if (frames_now > tape_frames_ * 1.001f || frames_now < tape_frames_ * 0.999f) {   // (longer, shorter, another tempo: the head stays there)
        float place = tape_at_ * tape_frames_ / frames_now;
        tape_at_ = place - float(int(place)), tape_frames_ = frames_now;
    }
    const int far = strip_now(kVoice3, kTapeSpeed);
    const float to = enaga::dsp::semitones(float(far < -kTapeFar ? -kTapeFar : far > kTapeFar ? kTapeFar : far)), was = tape_rate_, off = to - was;
    if (off != 0.0f) {
        const float k = float(frames) * (1.0f / 2900.0f);
        tape_rate_ = off < 0.0005f * to && off > -0.0005f * to ? to : was + off * (k < 1.0f ? k : 1.0f);
        for (int v = 0; v < kVoicePolyphony; v++)
            if (tape_loops_ >> v & 1u) voices[v].set_ratio(loop_ratio_[v] * tape_rate_);
    }
}
// Then where each pad was read (a pad with nothing going round: the tape itself), and the tape moved on.
EASYDAW_SMALL_CODE void Groove::log_tape(uint32_t at, uint32_t frames) {
    if (!tape_log_) return;
    const float by = tape_rate_ / tape_frames_;
    TapePlace now[kRows];
    for (int r = 0; r < kRows; r++) now[r] = {tape_at_, by};
    const SliceVoice *const voices = voices_[voice_slot(kVoice3)];
    for (int v = 0; v < kVoicePolyphony; v++) {
        const int row = loop_row_[v];
        if (!(tape_loops_ >> v & 1u) || row < 0 || !voices[v].going()) continue;
        const float whole = 1.0f / float(loop_length_[row] > 1 ? loop_length_[row] : 2u);
        if (voices[v].span() * whole > 0.6f) { now[row] = {voices[v].place() * whole, voices[v].a_frame() * whole}; continue; }
        // Only a piece of it heard, over and over (BEGAIE, ACCELERE): the tape goes on under it, so that what is sung over it is all there.
        const float under = tape_at_ * tape_frames_ * whole, on = under - float(int(under));
        if (voices[v].a_frame() < 0.0f) now[row] = {1.0f - on, -tape_rate_ * whole};   // (ENVERS)
        else now[row] = {on, tape_rate_ * whole};
    }
    for (uint32_t k = 0; k < frames; k += kJobFrames) {
        TapePlace *const to = tape_log_ + (((at / kJobHalves + k / kJobFrames) & (kTapeJobs - 1)) * kRows);
        for (int r = 0; r < kRows; r++) to[r] = {now[r].at + now[r].by * float(k), now[r].by};
    }
    tape_at_ += by * float(frames);
    while (tape_at_ >= 1.0f) tape_at_ -= 1.0f;
    tape_edge_ = at + frames / kHalfFrames;
    tape_fresh_ -= int32_t(frames);
}

// LOOPER, a pad: its loop stops if it is going round, else starts (until the pad again).
bool Groove::loop_playing(int row) const {
    for (int v = 0; v < kVoicePolyphony; v++)
        if (loop_row_[v] == row && voices_[voice_slot(kVoice3)][v].going()) return true;
    return false;
}
bool Groove::loop_plain(int row) const {
    const uint32_t length = loop_length_[row];
    if (length < 2 || stem_[row].frames > 0 || loop_worn(row) || wear_on_[kRows + kVoiceTracks + row]) return false;
    LoopSettings l;
    loop_settings(row, -1, length, &l, 1.0f);
    return l.from < 1.0f && l.to >= float(length) - 2.0f && l.ratio > 0.998f && l.ratio < 1.002f && !l.reverse;   // (a master clock wavers a little)
}
bool Groove::loop_turning(int row) const {
    const StemPlay &p = stem_play_[row];
    if (stem_[row].frames > 0) return !p.held && p.step >= 0 && p.head[p.now].on && !p.head[p.now].gone;
    for (int v = 0; v < kVoicePolyphony; v++)
        if (loop_row_[v] == row && loop_step_[v] >= 0 && voices_[voice_slot(kVoice3)][v].going()) return true;
    return false;
}

// A loop whose note has gone by (just recorded, REC pressed after the bar; or changed whole by undo): on from where it would
// be, had its step started it. false: that note is still to come.
bool Groove::join_loop(int row) {
    if (!was_running_ || loop_length_[row] < 2 || stem_[row].frames > 0 || !step(kVoice3, row, join_step_[row])) return true;
    const uint32_t at = int32_t(done_[kVoice3] - playing_) > 0 ? done_[kVoice3] : playing_;   // (computed ahead: from there)
    const float now = chains_ ? beats_[at / kJobHalves % (2 * kRingJobs)] : beat_block_;       // (its beat; round every 64)
    float since = now - float(join_tick_[row] % (64u * ENAGA_CLOCK_PPQN)) * (1.0f / float(ENAGA_CLOCK_PPQN));
    since = since < 0.0f ? since + 64.0f : since;
    const float frames = since / beat_step_ - float(kStepBlocksLate[kVoice3] * kHalfFrames);
    if (since >= 32.0f || frames < 0.0f) return false;  // (not yet)
    if (loop_turning(row) && (tape_free_ || tape_loop(row) < 0)) return true;   // (its step did; a tape no longer free: put back in its place)
    starting_at_ = at;
    start_voice(kVoice3, row, note_force(kVoice3, row, join_step_[row], 0), join_step_[row]);
    starting_at_ = playing_;
    if (!tape_free_) voices_[voice_slot(kVoice3)][voice_of_row_[voice_slot(kVoice3)][row]].go_on(frames);
    return true;
}

// ---- the tracks of a bounced song on the LOOPER's pads (set_stem) ----

float Groove::stem_at(int row) const {
    const StemPlay &p = stem_play_[row];
    const StemHead &h = p.head[p.now];
    const uint32_t frames = stem_[row].frames;
    return !frames || !h.on || h.gone || h.at >= frames ? -1.0f : float(h.at) / float(frames);
}

Groove::StemWant Groove::stem_want(int row) const {
    StemWant want;
    const StemPlay &p = stem_play_[row];
    const uint32_t split = stem_[row].split;
    for (int k = 0; k < kStemHeads; k++) {
        const StemHead &h = p.head[k];
        if (!h.on) continue;
        if (k == p.now && !h.gone) want.at = h.at;
        if (h.at >= split && !(h.late && h.gain == 0.0f) && h.at < want.keep) want.keep = h.at;
    }
    return want;
}

bool Groove::stems_ready() const {
    for (int row = 0; row < kRows; row++) {
        const Stem &s = stem_[row];
        if (s.frames == 0 || s.ring == 0 || s.leave) continue;
        const float rate = stem_rate(row);
        for (const StemHead &h : stem_play_[row].head) {
            if (!h.on || h.gone) continue;
            const uint32_t far = h.at + uint32_t(float(2u * kStemFade + 4u * kJobFrames) * rate), end = far < s.length ? far : s.length;
            if (end > s.split && ((h.at > s.split + 1 ? h.at - 1 : s.split) < s.lo || end > s.hi)) return false;
        }
    }
    return true;
}

uint32_t Groove::longest_stem(float tempo) const {
    uint32_t most = 0;
    for (int row = 0; row < kRows; row++) {
        const Stem &s = stem_[row];
        if (s.frames == 0 || s.leave) continue;
        bool there = false;
        for (int b = 0; b < kBlocks; b++)
            for (int bar = 0; bar < kBars && block_enabled(b); bar++) there = there || pattern_of(b)->rows_[kVoice3][row][bar] != 0;
        const float k = (s.base > 0.0f && tempo > 1.0f ? s.base / tempo : 1.0f) / s.speed;
        const uint32_t n = uint32_t(double(s.frames) * double(k));
        if (there && n > most) most = n;
    }
    return most;
}

void Groove::lay_stem(int row) {
    flush_block();
    for (int b = 0; b < kBlocks; b++) {
        if (b != live_ && !block_enabled(b)) continue;
        Pattern *const p = pattern_of(b);
        for (int bar = 0; bar < kBars; bar++) p->rows_[kVoice3][row][bar] = bar == 0 ? 1 : 0;
    }
    serial_ = serial_ + 1;
}

// Its step (on: a note there) or its pad (step < 0). The same step again while it plays: it goes on.
EASYDAW_STEP_CODE void Groove::start_stem(int row, int step, bool on) {
    StemPlay &p = stem_play_[row];
    StemHead &h = p.head[p.now];
    const uint32_t frames = stem_[row].frames;
    if (stem_[row].leave) return;
    // (one that follows the tempo, its end nearer than half a round of the pattern: the next round starts here, on the beat; the
    // others are always heard to their end)
    const float round = stem_[row].base > 0.0f ? 0.5f * float(length(kVoice3, row)) * step_frames(kVoice3, row) * stem_rate(row) : 0.0f;
    const uint32_t slack = round > float(kStemSlack) ? uint32_t(round) : kStemSlack;
    const auto playing = [=](const StemPlay &q, uint32_t whole) {
        const StemHead &x = q.head[q.now];
        return x.on && !x.gone && x.at + slack < whole;
    };
    if (step >= 0) {
        if (p.held) return;                             // (a pad holds it: it wins)
        if (!on) { if (p.step == step) stop_stem(row); return; }
        if (p.step == step && playing(p, frames)) return;
    }
    if (h.on && h.at + kStemSlack < frames) h.gone = true;   // (else what rings after it stays)
    const int pick = (p.now + 1) % kStemHeads;         // (each in turn: the oldest tail makes room)
    StemHead &fresh = p.head[pick];
    fresh = StemHead();
    fresh.gain = -1.0f;                                // (-1: from its first frame, no fade in)
    fresh.beat = beat_now_, fresh.base = stem_[row].base;
    if (step >= 0)                                     // the others of its song on their way: with them
        for (int r = 0; r < kRows; r++) {
            const StemPlay &q = stem_play_[r];         // (a reference first: GCC bumped the address twice, tools/build.py)
            const StemHead &x = q.head[q.now];
            const int other = q.step;
            const float base = stem_[r].base;
            if (r == row || other != step || q.held || stem_[r].frames != frames || base != fresh.base || x.at == 0 || !playing(q, frames)) continue;
            fresh.at = x.at, fresh.frac = x.frac, fresh.beat = x.beat, fresh.gain = 0.0f;
            break;
        }
    fresh.on = true;
    p.now = int8_t(pick), p.step = int16_t(step), p.held = step < 0;
    if (step == kSongStep) stem_song_ = uint8_t(stem_song_ | 1u << row), stem_to_[row] = halves_ + uint32_t(arp_gate_) / kHalfFrames;
    else stem_song_ = uint8_t(stem_song_ & ~(1u << row));
}

// It ends (a short fade); past its song, what rings goes on.
void Groove::stop_stem(int row) {
    StemPlay &p = stem_play_[row];
    const uint32_t frames = stem_[row].frames;
    for (StemHead &h : p.head) if (h.on && h.at + kStemSlack / 4 < frames) h.gone = true;
    p.held = false, p.step = -1;
}

// The rows of a track that play step i now (bit r for row r), the j-th of `stretch` in their bar.
// Step warming. The code a step runs (the notes started, their settings read: tools/hot_text.txt's [step]) runs
// once every 125 ms or so, and between two steps the audio's own blocks push it out of the cache: a step's block
// then fetched it all from memory, 300 cycles a line, on top of its notes (the peak). tools/build.py links that
// code in one piece between these two empty functions, and in the blocks before a 16th the engine reads one word
// of each of its lines: read as data it comes back at half the price, spread over blocks that have the time.
// Reads only. With Enaga's own build_app.py the two are not around that code and nothing is read.
extern "C" {
__attribute__((noinline, used)) void easydaw_step_first() { __asm__ __volatile__(""); }
__attribute__((noinline, used)) void easydaw_step_last() { __asm__ __volatile__(""); }
}

void Groove::warm_steps(const enaga::clock::Tick *ticks, uint32_t tick_count) {
#if defined(__TMS320C6X__)
    static constexpr uint32_t kLine = 128, kAhead = 2, kBlocks = 3;   // L2's line; ticks before the step; blocks a pass takes
    const uintptr_t begin = reinterpret_cast<uintptr_t>(&easydaw_step_first), end = reinterpret_cast<uintptr_t>(&easydaw_step_last);
    if (end <= begin || end - begin > 96u * 1024u) return;   // not linked around the step code (Enaga's own link)
    const uint32_t lines = uint32_t(end - begin + kLine - 1) / kLine;
    uint32_t next;
    for (uint32_t k = 0; k < tick_count; k++) if (steps_.starts(ticks[k].tick + kAhead, &next)) warm_at_ = 0;   // the next 16th: a pass starts
    if (warm_at_ >= lines) return;
    uint32_t n = (lines + kBlocks - 1) / kBlocks;
    if (n > lines - warm_at_) n = lines - warm_at_;
    const volatile uint32_t *p = reinterpret_cast<const volatile uint32_t *>(begin + uintptr_t(warm_at_) * kLine);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; i++) sum += p[i * (kLine / 4)];
    warm_sum_ = sum;
    warm_at_ += n;
#else
    (void)ticks, (void)tick_count;
#endif
}

// The drums' own lanes at rest (at_rest): 8 a block until all are seen.
void Groove::look_own() {
    const uint32_t now = own_serial_;
    if (own_pass_ != now) own_pass_ = now, own_at_ = 0;
    for (int k = 0; k < 8 && own_at_ < kOwnLanes; k++, own_at_++)
        own_[own_at_] = strip_val_[kVaryLane + own_at_] != 0 || (lane_slot_[kColAll + own_at_] != kNotOwn ? lane_slot_[kColAll + own_at_] != kNoSlot : any_moved(pat_->strip_mv_[kVaryLane + own_at_], kMaxSteps));
    if (own_at_ >= kOwnLanes) own_seen_ = now;
}

// The swing for the beat that starts (from 0) or its second half (from its middle), so that one turned while playing neither
// skips a step nor plays it twice. Swung (simon: more human, one knob), each late 16th is placed again, a tick (about 5 ms at
// 120) early or late one time in four each way, so no two are quite the same; softer too (play_steps). Straight: on the grid.
EASYDAW_STEP_CODE void Groove::place_steps(uint32_t from) {
    if (from == 0) steps_swing_ = int(swing_) - kSwingStraight, steps_.set(float(steps_swing_));
    if (steps_swing_ == 0) return;
    for (int k = from == 0 ? 1 : 3; k < (from == 0 ? steps_swing_ < 0 ? 3 : 2 : 4); k++) {
        swing_seed_ = swing_seed_ * 1664525u + 1013904223u;
        const uint32_t dice = swing_seed_ >> 30;       // 0-3: one early, two on, one late
        steps_.place(k, float(steps_swing_), dice == 0 ? -1 : dice == 3 ? 1 : 0);
    }
}

void Groove::play_steps_spread(int track, uint32_t rows, int i, int j, int stretch) {
    if (stems_any_ && track == kVoice3) {              // (on time, as the song they come from; no note there: it ends)
        volatile int *const heads = playhead_[track];
        for (int r = 0; r < kRows; r++) {
            if (!(rows >> r & 1u) || stem_[r].frames == 0) continue;
            rows &= ~(1u << r);
            heads[r] = i;
            const bool on = step(track, r, i);
            if (on || stem_play_[r].step == i) start(track, r, on ? 1.0f : 0.0f, i);
        }
        if (!rows) return;
    }
    const int late = kStepBlocksLate[track];
    const bool drums = track == kDrums && stretch == kSteps && (j & 3);   // (their own SWING: on time on the beat)
    if ((nudges_any_ || drums) && i < kMaxSteps) {     // DECALE, SWING: a note late waits its moment; one early played already
        const int8_t (*const n)[kMaxSteps] = nudge_store_[live_][track];
        volatile int *const heads = playhead_[track];
        int (*const fired)[2] = prefired_[track];
        const int odd = j & 1;
        for (int r = 0; r < kRows; r++) {
            const uint32_t bit = 1u << r;
            if (!(rows & bit)) continue;
            if (fired[r][odd] == i + 1) { rows &= ~bit; fired[r][odd] = 0; heads[r] = i; continue; }   // (whatever a knob turned since)
            const int v = n[r][i] + (drums ? drum_late(r, i, j) : 0);
            if (v <= 0) continue;
            const int wait = int(step_frames(track, r) * float(v) * (1.0f / (128.0f * float(ENAGA_BLOCK_FRAMES))) + 0.5f);
            if (file_late(track, bit, i, j, stretch, late + wait)) rows &= ~bit;
        }
        if (!rows) return;
    }
    if (file_late(track, rows, i, j, stretch, late)) return;
    play_steps(track, rows, i, j, stretch);            // the drums, or no room left: now
}
bool Groove::file_late(int track, uint32_t rows, int i, int j, int stretch, int blocks) {
    if (blocks <= 0) return false;
    if (track == kDrums && late_waiting_ > 0)          // (the kit's together, as on the step: one place, one pass)
        for (LateStep &l : late_steps_)
            if (l.blocks == blocks && l.track == track && l.step == i && l.j == j && l.stretch == stretch) {
                l.rows |= rows;
                return true;
            }
    for (LateStep &l : late_steps_)
        if (l.blocks < 0) {
            l.blocks = int16_t(blocks > 30000 ? 30000 : blocks), l.track = uint8_t(track), l.j = uint8_t(j), l.stretch = uint8_t(stretch);
            l.step = uint16_t(i), l.rows = rows;
            late_waiting_++;
            return true;
        }
    return false;
}
// The drums' SWING on a step, theirs over the song's; and how late that puts it after the song's, in DECALE's 128ths of a step.
EASYDAW_STEP_CODE float Groove::drum_swing(int row, int step) const {
    int add = strip_at(kDrums, kDrumSwing + row, step) + strip_at(kDrums, kKitSwing, step);
    if (knobs_any_ && swing_knob_ >= 0 && step < kMaxSteps) add += offset_dosed(knob_store_[live_][kDrums][swing_knob_][step] * 128 / kKnobMax);   // (STEP + A-D)
    return swung_over(float(steps_swing_), add);
}
EASYDAW_STEP_CODE int Groove::drum_late(int row, int step, int j) const {
    const float own = drum_swing(row, step), song = float(steps_swing_);
    return own == song ? 0 : int((swing_late(j, own) - swing_late(j, song)) * 128.0f + 256.5f) - 256;
}
// A row's next step with its note early (DECALE < 0, the drums' SWING before the song's): started from this step, as far
// ahead of the next as it says.
void Groove::prefire(int track, int row, int next, int j) {
    if (next < 0 || next >= kMaxSteps || (track == kVoice3 && stem_[row].frames > 0)) return;
    if (prefired_[track][row][j & 1] == next + 1 || !step(track, row, next)) return;
    const int v = nudge_store_[live_][track][row][next] + (track == kDrums && (j & 3) ? drum_late(row, next, j) : 0);
    if (v >= 0) return;
    // (from this step to the next, as the song's swing sets them)
    const float w = float(steps_swing_), apart = 1.0f + swing_late(j, w) - swing_late((j + 3) & 3, w) + float(v) * (1.0f / 128.0f);
    const float frames = step_frames(track, row) * (apart < 0.02f ? 0.02f : apart);
    const int blocks = kStepBlocksLate[track] + int(frames * (1.0f / float(ENAGA_BLOCK_FRAMES)) + 0.5f);
    if (file_late(track, 1u << row, next, j, kSteps, blocks)) prefired_[track][row][j & 1] = next + 1;
}

// The movements under the playhead, kept side by side (see col_). The playhead on a step (or stopped, or the tables
// changed): its column, the one read ahead when it is whole, else out of the tables at once (PLAY, another block).
void Groove::col_turn(int head) {
    static_assert(__builtin_offsetof(Pattern, master_movement_) - __builtin_offsetof(Pattern, volume_movement_) == size_t(kColMaster) * kMaxSteps
                  && __builtin_offsetof(Pattern, synth_mv_) - __builtin_offsetof(Pattern, volume_movement_) == size_t(kColSynth) * kMaxSteps
                  && __builtin_offsetof(Pattern, mute_set_) - __builtin_offsetof(Pattern, volume_movement_) == size_t(kColMuteSet) * kMaxSteps,
                  "the movement lanes one after the other, as col_ counts them");
    const Pattern *const pat = pat_;
    const bool drop = col_drop_;
    if (head < 0 || head >= kMaxSteps) {
        if (!drop && col_pat_ == nullptr) return;      // (already so)
        col_drop_ = false;
        col_head_ = -1;
        col_since_ = playing_ / kJobHalves;
        next_step_ = -1;
        col_pat_ = nullptr;
        __builtin_memset(col_, kNoMovement, sizeof col_);
        col_[kColMuteSet] = col_[kColMuteOn] = 0;
        __builtin_memcpy(col_was_, col_, sizeof col_);
        __builtin_memset(&knob_now_[0][0], 0, sizeof knob_now_);   // (stopped: the offsets end)
        knob_live_ = false;
        return;
    }
    if (!drop && col_head_ == head && col_pat_ == pat) return;
    if (chains_ && !drop) __builtin_memcpy(col_was_, col_, sizeof col_), col_block_was_ = col_block_, col_since_ = halves_ / kJobHalves;   // (heard later: look_from)
    else if (!drop) col_since_ = playing_ / kJobHalves;   // (one chain: heard at once)
    if (drop) col_since_ = playing_ / kJobHalves;       // (the tables changed: at once)
    if (!drop && next_step_ == head && next_pat_ == pat && next_fill_ >= kColAll) __builtin_memcpy(col_, next_, sizeof col_);
    else for (int l = 0; l < kColAll; l++) col_[l] = col_lane(pat, l)[head];
    col_block_ = live_;
    if (autos_.halves) __builtin_memcpy(col_ + kColMaster, autos_.mv[master_step()], kMasterAll);   // (GLOBAL's on their own loop)
    if (const uint32_t apart = autos_.halves ? auto_apart_ : 0u; apart)
        for (int p = 0; p < kMasterAll; p++) if (apart >> p & 1u) col_[kColMaster + p] = autos_.mv[master_step(p)][p];   // (each its own)
    if (special_) dose_column();                       // (the tracks' on theirs; AMPLITUDE AUTO)
    song_fresh_ = true;
    col_drop_ = false;
    col_head_ = head;
    col_pat_ = pat;
    next_step_ = head + 1 < song_steps() ? head + 1 : 0;
    next_pat_ = pat;
    next_fill_ = 0;
}
// Each block: the next step's column read ahead, kColAhead lanes at a time; then both checked again in turn.
void Groove::sync_column() {
    constexpr int kColAhead = 16, kColChecked = 4, kDoseStep = 12;   // (dose_: all of it in 50 ms)
    if (const int d = dose_to_ - dose_; d != 0 && middles_on_) {
        dose_ = int16_t(dose_ + (d > kDoseStep ? kDoseStep : d < -kDoseStep ? -kDoseStep : d));
        be_special();
        col_drop_ = true;
    }
    col_turn(master_head_);
    const int head = col_head_, ahead = next_step_;
    if (head < 0) return;
    const Pattern *const pat = col_pat_;
    if (next_fill_ < kColAll) {
        const int to = next_fill_ + kColAhead < kColAll ? next_fill_ + kColAhead : kColAll;
        for (int l = next_fill_; l < to; l++) next_[l] = col_lane(pat, l)[ahead];
        next_fill_ = to;
        if (knobs_any_) knob_patch();
        if (song_on_) line_patch();
        return;
    }
    for (int k = 0; k < kColChecked; k++) {
        const int l = col_check_ >> 1;
        if (col_check_ & 1) next_[l] = col_lane(pat, l)[ahead];
        else if ((!autos_.halves || uint32_t(l - kColMaster) >= uint32_t(kMasterAll)) && !special_) col_[l] = col_lane(pat, l)[head];
        col_check_ = col_check_ + 1 < 2 * kColAll ? col_check_ + 1 : 0;
    }
    if (knobs_any_) knob_patch();                      // (STEP + A-D)
    if (song_on_) line_patch();
}

// ---- The song's lines over the settings (mode song, simon): a difference, over the morceau's own, which goes on moving under it.
EASYDAW_SMALL_CODE int Groove::line_value(int l, int own) const {
    const chain::Aim &a = song_aim_[l];
    if (a.fixed()) return song_val_[l];
    const auto turned = [&](int v) { return a.how & chain::Aim::kFolded ? unfold(v) : a.how & chain::Aim::kNegated ? -v : v; };   // (as shown, or back)
    if (a.kind == kKnobMaster && a.what == kMasterDub) {
        const int was = Dub::from_byte(own), most = a.how & chain::Aim::kFar ? Dub::kMost : was > a.high ? was : int(a.high), v = was + a.by(song_val_[l]);
        return Dub::byte_of(v < a.low ? a.low : v > most ? most : v);
    }
    const int v = turned(own) + song_val_[l];
    return turned(v < a.low ? a.low : v > a.high ? a.high : v);
}
EASYDAW_SMALL_CODE int Groove::line_base(int l) const {
    const int t = l / chain::kKnobs, k = song_aim_[l].what;
    switch (song_aim_[l].kind) {
    case kKnobSynth: return synth_get(t, 0, k);
    case kKnobStrip: return strip_get(t, k);
    case kKnobTone: return tone(t, k);
    case kKnobMix: return mix(t, k);
    case kKnobMaster: return master_[k];
    default: return 0;
    }
}
EASYDAW_SMALL_CODE void Groove::line_patch() {
    if (col_head_ < 0) return;
    for (int l = 0; l < chain::kTrackLanes; l++) {
        if (!(song_on_ >> l & 1u) || song_at_[l] >= kParamLine) continue;
        const int at = song_at_[l], t = l / chain::kKnobs;
        bool fresh = song_fresh_;
        for (int k = 0; k < 4 && !fresh && knobs_any_ && t < kTrackCount; k++) fresh = knob_target_[t][k].lane == at;   // (knob_patch has just put it there again)
        if (fresh) song_raw_[l] = col_[at];
        col_[at] = int8_t(line_value(l, song_raw_[l] != kNoMovement ? int(song_raw_[l]) : line_base(l)));
    }
    song_fresh_ = false;
}
EASYDAW_STEP_CODE int Groove::line_over(int lane, int own) const {
    for (int l = 0; l < chain::kTrackLanes; l++) if ((song_on_ >> l & 1u) && song_at_[l] == lane) return line_value(l, own);
    return own;
}
EASYDAW_STEP_CODE int Groove::song_param(int track, int p, int v) const {
    const int by = song_v_[track][p];
    if (song_fixed_[track] >> p & 1u) return by;
    if (p >= kParamCount) {                            // a voice's own four (the LOOPER's ACCELERE: both ways)
        const int least = track == kVoice3 && p == kParamCount + 3 ? -kSoundMax : 0, to = v + by;
        return to < least ? least : to > kSoundMax ? kSoundMax : to;
    }
    if (track == kDrums) { const int to = v + by, most = kit_most(p); return to < -most ? -most : to > most ? most : to; }
    if (p == kLength) { const int to = v + by, most = length_add_most(kind(track)); return to < -most ? -most : to > most ? most : to; }
    return clamp_param(p, v + by, param_min(track, p), param_max(track, p));
}
EASYDAW_SMALL_CODE int Groove::line_at(int track, int kind, int what) const {
    switch (kind) {
    case kKnobParam: return what < kParamCount ? kParamLine + what : -1;
    case kKnobSynth: { const int l = synth_lane(track, 0, what); return track == kDrums || l < 0 ? -1 : kColSynth + l; }
    case kKnobStrip: { const int l = strip_lane(track, what); return l < 0 || l >= kVaryLane ? -1 : kColStrip + l; }
    case kKnobTone: return tone_slot(track) < 0 || what >= kToneSettings ? -1 : kColTone + tone_slot(track) * kToneSettings + what;
    case kKnobVoice: return is_voice(track) && what < kSoundSettings ? kParamLine + kParamCount + what : -1;
    case kKnobMix: return what < kMixCount ? mix_col(track, what) : -1;
    case kKnobMaster: return what < kMasterAll ? kColMaster + what : -1;
    default: return -1;
    }
}
EASYDAW_SMALL_CODE void Groove::put_line(int l, int at, const chain::Aim &a, int v) {
    const int t = l / chain::kKnobs, was = song_on_ >> l & 1u ? int(song_at_[l]) : -1;
    const uint64_t bit = uint64_t(1) << l;
    if (was >= 0 && was != at) {                       // what it moved: as the morceau has it
        song_on_ &= ~bit;
        if (was >= kParamLine) {
            song_v_[t][was - kParamLine] = int8_t(kNoMovement), song_params_--;
            if (t == kDrums) drum_stale_ = ~0u;
        } else if (col_head_ >= 0) col_[was] = song_raw_[l];
    }
    if (at < 0) return;
    song_aim_[l] = a;
    if (at >= kParamLine) {
        const int p = at - kParamLine;
        if (was != at) song_params_++;
        if (a.fixed()) song_fixed_[t] |= 1u << p; else song_fixed_[t] &= ~(1u << p), v = a.how & chain::Aim::kNegated ? -v : v;
        if (v == kNoMovement) v++;
        if (song_v_[t][p] != v && t == kDrums) drum_stale_ = ~0u;
        song_v_[t][p] = int8_t(v);
    } else if (was != at && col_head_ >= 0) song_raw_[l] = col_[at];
    song_at_[l] = int16_t(at), song_val_[l] = int8_t(v);
    song_on_ |= bit;
}
// Each job: what the song's lines, or the hand over them (live), do there. Without any, nothing but this look.
EASYDAW_SMALL_CODE void Groove::song_lines(const chain::Tracks *lines, int place, float along, const chain::Live *live) {
    const uint64_t hand = live ? live->on : 0u, on = (lines ? lines->used[place] : 0u) | hand;
    if (on == 0 && !song_any_) return;
    song_any_ = on != 0;
    bool filters = false;
    for (int l = 0; l < chain::kTrackLanes; l++) {
        const int k = l % chain::kKnobs, t = l / chain::kKnobs;
        int at = -1;
        float x = 0.0f;
        bool none = true;
        chain::Aim a;
        if (on >> l & 1u) {
            if (hand >> l & 1u) a = live->aim[l], x = float(live->value[l]), none = false;
            else if (const chain::Line *n = lines->line(l, place)) a = n->aim, x = chain::line_at(*n, along, &none);
        }
        if (k == chain::kLoud) {                       // VALUE: a percentage, 0 as it is
            song_gain_[t] = none ? 1.0f : 1.0f + 0.01f * x;
            continue;
        }
        const bool filter = a.kind == kKnobMaster && a.what == kMasterFilter;   // (it glides on its own: filter_now)
        if (filter && !none) filters = true, song_filter_ = x, song_filter_fixed_ = a.fixed();
        if (!none && !filter && (a.kind == kKnobMaster) == (t == chain::kGlobal)) at = line_at(t, a.kind, a.what);
        if (at >= 0 || (song_on_ >> l & 1u)) put_line(l, at, a, int(x < 0.0f ? x - 0.5f : x + 0.5f));
    }
    song_filters_ = filters;
}

void Groove::run_late_steps() {
    if (late_waiting_ == 0) return;
    for (LateStep &l : late_steps_) {
        if (l.blocks < 0 || --l.blocks > 0) continue;
        l.blocks = -1;
        late_waiting_--;
        play_steps(l.track, l.rows, l.step, l.j, l.stretch);
    }
}

// ---- VARIATION MIDI: the sequencer's own hand on the steps, never the pads' (simon: what a finger plays is heard as played).

EASYDAW_STEP_CODE Groove::Vary Groove::vary_at(int track, int step) const {
    const int at = step < 0 ? int(master_head_) : step;
    return {strip_at(track, kGhost, at), strip_at(track, kHoles, at), strip_at(track, kOther, at), strip_at(track, kHuman, at), 0};
}
// Each drum's own (a pad held, simon), the kit's added to it; HASARD aside: the kit's swaps the drums, a drum's own stays on it.
EASYDAW_STEP_CODE Groove::Vary Groove::drum_vary(int row, int step, const Vary &kit) const {
    const int at = step < 0 ? int(master_head_) : step, k = kDrumVary + row * kVarySettings;
    const auto both = [&](int own, int over) { return own + over > kSoundMax ? kSoundMax : own + over; };
    return {both(strip_at(kDrums, k, at), kit.ghost), both(strip_at(kDrums, k + 1, at), kit.holes), kit.other,
            both(strip_at(kDrums, k + 3, at), kit.human), strip_at(kDrums, k + 2, at)};
}

// TROUS: each note left out now and then, up to six times in ten; the bar's first beat four times less, so that it still stands.
EASYDAW_STEP_CODE uint32_t Groove::left_out(int track, uint32_t rows, int j, const Vary *by, int each) {
    const float chance = (0.6f / float(kSoundMax)) * (j == 0 && track != kVoice3 ? 0.25f : 1.0f);   // (a loop starts on the 1: as often)
    for (int r = 0; r < kRows; r++)
        if ((rows >> r & 1u) && by[r * each].holes > 0 && !(track == kVoice3 && stem_[r].frames > 0) && roll_dice() < float(by[r * each].holes) * chance) rows &= ~(1u << r);
    return rows;
}

// A drum with notes in what plays: HASARD never brings in a sound the pattern does without (simon: a long hat out of nowhere
// changes the whole rhythm), nor a muted one.
EASYDAW_STEP_CODE bool Groove::drum_used(int row) const {
    if (row_paused(kDrums, row)) return false;
    for (int b = 0; b < bars(kDrums); b++) {
        const int subs = (stretch(kDrums, row, b) + kSteps - 1) / kSteps;
        for (int sub = 0; sub < subs; sub++) {
            const uint32_t on = sub == 0 ? pat_->rows_[kDrums][row][b] : pat_->ext_rows_[row][b * 3 + sub - 1];
            if (on & ((1u << count_page(kDrums, row, b, sub)) - 1u)) return true;
        }
    }
    return false;
}

// HASARD: another pad in place of this one, as SPLIT's another slice. The drums: one that has notes too, of the same family
// if there is one (a hat for a hat, a snare, a clap or a rim, a tom for a tom), never the kick; the bass and KEY: a pad one or two away, so a note of the
// scale; the LOOPER: another loop there is. One the step already plays: this one stays.
EASYDAW_STEP_CODE int Groove::other_row(int track, int row, uint32_t rows, int amount) {
    if (roll_dice() * float(kSoundMax) >= float(amount)) return row;
    int other = row;
    if (track == kDrums || track == kVoice3) {
        static const int8_t kFamily[kSoundCount] = {0, 1, 1, 2, 2, 3, 3, 1};   // kick snare clap hat hat tom tom rim
        const int from = int(roll_dice() * float(kRows)), mine = kFamily[drum_sound_[row]];
        if (track == kDrums && mine == 0) return row;
        for (int k = 0; k < (track == kDrums ? 2 * kRows : int(kRows)) && other == row; k++) {   // (the drums: the family first)
            const int r = (from + k) & (kRows - 1);
            if (r == row || (rows >> r & 1u)) continue;
            if (track == kDrums ? kFamily[drum_sound_[r]] > 0 && (k >= kRows || kFamily[drum_sound_[r]] == mine) && drum_used(r)
                                : loop_length_[r] >= 2 && stem_[r].frames == 0 && stem_[row].frames == 0) other = r;
        }
        return other;
    }
    static const int8_t kAway[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    other = row + kAway[int(roll_dice() * 8.0f) & 7];
    if (other < 0 || other >= kRows) other = 2 * row - other;   // (past the end: the other way)
    return other < 0 || other >= kRows || (rows >> other & 1u) ? row : other;
}

// FANTOMES: on a step a line leaves empty, right beside one of its notes (half as likely two steps away), its sound again,
// very soft and short, as a drummer's left hand. A kick's half as often; the bass: only once the note before is
// over, never cutting it; the voices: over what plays.
EASYDAW_STEP_CODE uint32_t Groove::ghost_rows(int track, uint32_t rows, uint32_t played, int i, const Vary *by, int each) {
    const int at = i & (kSteps - 1);
    uint32_t out = 0;
    int left = kind(track) == kBass ? 1 : track == kDrums ? 3 : 2;
    if (kind(track) == kBass && played) return 0;
    for (int r = 0; r < kRows && left > 0; r++) {
        const float all = float(by[r * each].ghost) * (0.65f / float(kSoundMax));
        if (all <= 0.0f || !(rows >> r & 1u) || (played >> r & 1u) || row_paused(track, r) || step(track, r, i)) continue;
        const auto note_at = [&](int d) { return at + d >= 0 && at + d < kSteps && step(track, r, i + d); };
        float chance = note_at(-1) || note_at(1) ? all : note_at(-2) || note_at(2) ? 0.5f * all : 0.0f;
        if (chance <= 0.0f) continue;
        if (track == kDrums && drum_sound_[r] == kKick) chance *= 0.5f;
        if (track == kVoice3 && (stem_[r].frames > 0 || loop_length_[r] < 2)) continue;
        if (kind(track) == kBass && int32_t(halves_ + uint32_t(step_frames(track, r) * (0.25f / float(kHalfFrames))) - busy_[track]) < 0) return 0;
        if (roll_dice() < chance) out |= 1u << r, left--;
    }
    return out;
}

EASYDAW_STEP_CODE void Groove::start_ghosts(int track, uint32_t rows, float velocity, int i) {
    for (int r = 0; r < kRows; r++) {
        if (!(rows >> r & 1u)) continue;
        const float one = step_frames(track, r);
        if (track == kDrums) note_long_ = 0.6f;
        else arp_gate_ = int32_t(0.5f * one);         // (short, whatever DUREE says)
        start(track, r, velocity * (0.22f + 0.2f * roll_dice()), i);
        if (kind(track) == kBass) set_bass_gate(track, int32_t(0.4f * one));
        note_long_ = 1.0f, arp_gate_ = 0;
    }
}

// HUMAIN: the note a little softer or louder (up to 45 %), shorter or longer (up to half or twice): "un leger randomiseur".
// The LOOPER's loops keep their length and force: a turn backwards or stuttering instead.
EASYDAW_STEP_CODE void Groove::start_varied(int track, int row, float velocity, int step, const Vary &v) {
    last_long_ = 1.0f;
    if (track == kVoice3) {                            // the LOOPER's long loops (simon): in FANTOMES' and HUMAIN's place, a turn backwards or stuttering
        this_turn_ = uint8_t((roll_dice() * float(kSoundMax) < float(v.ghost) ? 1 : 0) | (roll_dice() * float(kSoundMax) < float(v.human) ? 2 + 2 * (int(roll_dice() * 3.0f) & 3) : 0));
        start(track, row, velocity, step);
        this_turn_ = 0;
        return;
    }
    if (v.human > 0) {
        const float h = float(v.human) * (1.0f / float(kSoundMax));
        velocity *= 1.0f + 0.45f * h * (2.0f * roll_dice() - 1.0f);
        if (velocity > 1.15f) velocity = 1.15f;
        last_long_ = enaga::dsp::exp2(h * (2.0f * roll_dice() - 1.0f));
    }
    if (v.shade > 0 && roll_dice() * float(kSoundMax) < float(v.shade)) shade_ = uint8_t(1 + int(roll_dice() * 254.9f));
    note_long_ = last_long_;
    const int32_t gate = arp_gate_;
    if (gate > 0) arp_gate_ = int32_t(float(gate) * last_long_);
    start(track, row, velocity, step);
    arp_gate_ = gate;
    note_long_ = 1.0f, shade_ = 0;
}

EASYDAW_STEP_CODE void Groove::play_steps(int track, uint32_t rows, int i, int j, int stretch) {
    const float beat = (j * 4) % stretch == 0 ? 1.0f : 0.85f;   // on the beat
    // Swung, the late 16ths softer (up to a fifth at the most swing), as a drummer plays them: every note, its own
    // FORCE too (the feel of the swing, simon: more human).
    const float swung = stretch == kSteps ? swing_soft(j, float(steps_swing_)) : 1.0f;
    // A note with its own FORCE (played and recorded, or put on a step after playing) sounds as it was played:
    // the accent off the beat is only for the steps left as made.
    auto accent_of = [&](int r) { return (note_movement(track, r, kVelocity, i, kAnyPage) != kNoMovement ? 1.0f : beat) * (track == kDrums && stretch == kSteps && (j & 3) ? swing_soft(j, drum_swing(r, i)) : swung); };
    // (The two tables through pointers taken before the loop: written as playhead_[track][r] = i, GCC 13 for the
    // unit bumped the address twice here in one build of three, the step number landing one row on, and track 7's
    // last row is the next table: a pad "pressed" on the kick at every step. tools/build.py now looks for it.)
    volatile int *const heads = playhead_[track];
    uint8_t *const stretches = last_stretch_[track];
    for (int r = 0; r < kRows; r++)
        if (rows & (1u << r)) heads[r] = i, stretches[r] = uint8_t(stretch);
    if (paused(track)) return;                          // (paused: the playhead goes on, nothing plays)
    uint32_t played = 0;                                // (looked at once: a skip is heard once)
    for (int r = 0; r < kRows; r++)
        if ((rows >> r & 1u) && (track == kVoice3 || !row_paused(track, r)) && !skipped(track, r, uint32_t(i)) && step(track, r, i)) played |= 1u << r;
    const Vary vary = vary_at(track, i);
    Vary own[kRows];                                    // (the drums': each its own)
    const Vary *by = &vary;
    const int each = track == kDrums ? 1 : 0;
    bool ghost = vary.ghost > 0 && track != kVoice3, holes = vary.holes > 0;
    if (track == kDrums) {
        by = own;
        for (int r = 0; r < kRows; r++)
            if (rows >> r & 1u) own[r] = drum_vary(r, i, vary), ghost = ghost || own[r].ghost > 0, holes = holes || own[r].holes > 0;
            else own[r] = vary;
    }
    const uint32_t ghosts = ghost ? ghost_rows(track, rows, played, i, by, each) : 0;
    if (holes) played = left_out(track, played, j, by, each);
    auto on = [&](int r) { return (played >> r & 1u) != 0; };
    if (knobs_any_ || knob_live_) {                     // STEP + A-D: a note here, its offsets (none: the last ones end)
        if (played) knob_step(track, i);
    }
    if (track == kDrums) {
        for (int r = 0; r < kRows; r++)
            if (on(r)) {
                float velocity = accent_of(r);
                const int row = vary.other > 0 ? other_row(kDrums, r, played, vary.other) : r;
                start_roll(kDrums, r, i, &velocity);
                if (row != r) rolls_[kDrums * kRows + r].frames = -1;   // (another drum: this once, no roll of the first)
                start_varied(kDrums, row, velocity, i, row == r ? own[r] : vary);
            }
        if (ghosts) start_ghosts(track, ghosts, beat * swung, i);
        start_echo(kDrums, played, i, beat * swung, -1);
        return;
    }
    if (is_voice(track)) {
        for (int r = 0; r < kRows; r++)
            if (on(r)) {
                float velocity = accent_of(r);
                const int row = vary.other > 0 ? other_row(track, r, played, vary.other) : r;
                if (track == kVoice) {                  // REPETE on SPLIT (another slice: this once, no roll of the first)
                    start_roll(track, r, i, &velocity);
                    if (row != r) rolls_[kVoice * kRows + r].frames = -1;
                }
                start_varied(track, row, velocity, i, vary);
            }
        if (ghosts) start_ghosts(track, ghosts, beat * swung, i);
        start_echo(track, played, i, beat * swung, -1);
        return;
    }
    if (kind(track) == kPad || kind(track) == kPiano) {   // chords, or ARPEGE
        bool chord[kRows] = {};
        uint32_t mask = 0;
        int first = -1;
        for (int r = 0; r < kRows; r++) {
            chord[r] = on(r), mask |= chord[r] ? 1u << r : 0u;
            if (chord[r] && first < 0) first = r;
        }
        const float accent = accent_of(first < 0 ? 0 : first);   // (each note's own FORCE: start() reads it on its line)
        start_arp(track, chord, i, accent);
        start_echo(track, mask, i, accent, -1);
        return;
    }
    // The bass: the step's note, or the note before ends. A note held on a pad wins.
    const int m = melodic_slot(track);
    if (m < 0) return;
    int note_row = -1;
    for (int r = 0; r < kRows; r++)
        if (on(r)) note_row = r;
    if (note_row < 0 && bass_row_[m] >= 0 && !(rows & (1u << bass_row_[m]))) return;   // another row's note goes on
    bass_step_[m] = i;                                  // this step's movements, for the note sounding now
    if (bass_from_pad_[m] || song_holds(m, halves_)) return;
    if (ghosts && note_row < 0) { start_ghosts(track, ghosts, beat * swung, i); return; }
    if (note_row >= 0) {
        float velocity = accent_of(note_row);
        const int as_written = note_row;
        if (vary.other > 0) note_row = other_row(track, note_row, played, vary.other);
        if (note_row == as_written) start_roll(track, note_row, i, &velocity);
        start_varied(track, note_row, velocity, i, vary);
        // Its length, in quarter steps, at the tempo (swing aside).
        const float bar = 240.0f * float(ENAGA_SAMPLE_RATE) / enaga::dsp::clamp(song_tempo(), 20.0f, 300.0f);
        const int32_t gate = int32_t(length_units(track, as_written, i) * 0.25f * bar / float(stretch) * last_long_);
        set_bass_gate(track, gate);
        busy_[track] = halves_ + uint32_t(gate) / kHalfFrames;
        start_echo(track, 1u << note_row, i, velocity, gate);
    }
}

// A track's VOLUME (0 silent, 8 as made, 10 louder) and PAN (-5 left to 5 right), the step's movement or the
// setting, as gains for each side.
int Groove::track_volume_now(int t) const {
    const int m = moved_now(kColVol + t);
    return m != kNoMovement ? m : track_volume_[t];
}
int Groove::track_pan_now(int t) const {
    const int m = moved_now(kColPan + t);
    return m != kNoMovement ? m : track_pan_[t];
}
void Groove::track_gains(int t, float *left, float *right) const {
    *left = gain_l_[t];
    *right = gain_r_[t];
}
// Each track's VOLUME and PAN glide to where the step says, in about 5 ms: a recorded movement never clicks.
void Groove::smooth_gain(int t, uint32_t frames) {
    const float k = gains_set_ & (1u << t) ? enaga::dsp::clamp(float(frames) * (1.0f / 240.0f), 0.0f, 1.0f) : 1.0f;
    gains_set_ |= 1u << t;
    float l, r;
    target_gains(t, &l, &r);
    gain_l_[t] += (l - gain_l_[t]) * k;
    gain_r_[t] += (r - gain_r_[t]) * k;
}
// The sounds as made, soft into the mix and about as loud as each other (simon: room to push their settings; the
// saturation comes from the effects made for it). Measured: a bass's note, three notes of the others, at the same
// loudness (K-weighted, 400 ms); the drums and the recorded sounds 3 dB down with them. After the track's own effects,
// so none of them changes.
static float soft_level(int kind, int model) {
    // BASSE ACIDE DOUCE PINCEE CONTREBAS TUBA 8B
    static const float kBasses[kBassModelCount] = {0.80f, 0.29f, 0.46f, 0.83f, 0.75f, 0.73f, 1.61f};
    // PIANO RHODES CYMBALUM METAL MARIMBA KALIMBA GUITARE 8B
    static const float kPianos[kPianoModelCount] = {0.28f, 0.38f, 0.28f, 0.31f, 0.52f, 0.51f, 0.30f, 0.62f};
    // NAPPE CORDES VIOLONCELLE ORGUE CHOEUR FLUTE SHAKU CLARINET HAUTBOIS SAXO 8B
    static const float kPads[kPadModelCount] = {0.28f, 0.59f, 0.59f, 0.85f, 1.37f, 0.71f, 0.64f, 0.48f, 0.50f, 0.88f, 1.14f};
    return kind == kBass ? kBasses[model] : kind == kPiano ? kPianos[model] : kind == kPad ? kPads[model] : 0.7f;
}
void Groove::target_gains(int t, float *left, float *right) const {
    const float v = float(track_volume_now(t)) * (1.0f / float(kTrackVolumeStart)), g = v * v * soft_level(kind(t), instrument_[t]) * song_gain_[t];   // (80 as made, simon 21 Dec: up to +8 dB of room above it at 127)
    const float p = enaga::dsp::clamp(float(track_pan_now(t)) * (1.0f / float(kPanMax)) + autopan(t), -1.0f, 1.0f);   // (+ AUTOPAN)
    *left = g * (p > 0.0f ? 1.0f - p : 1.0f);
    *right = g * (p < 0.0f ? 1.0f + p : 1.0f);
}

int Groove::tone_now(int t, int k) const {
    const int slot = tone_slot(t), m = slot < 0 ? kNoMovement : moved_now(kColTone + slot * kToneSettings + k);
    return m != kNoMovement ? m : tone(t, k);
}

int Groove::mix_now(int t, int w) const {
    const int m = moved_now(mix_col(t, w));
    return m != kNoMovement ? m : mix(t, w);
}

// GRAVE and AIGU: the sound split at 250 Hz and 2.5 kHz (one-pole low-passes), each side made louder or softer.
// a where mask is all ones, b where it is zero (a float chosen without a branch: the mask hidden from GCC by the caller).
// 24 kHz frames brought to 48 kHz (the drums, the voices): each frame followed by the half way from the one before
// (as HalfReverb: a gentle cut of what lies above, no hard edge). n frames out from (n - owed + 1) / 2 in; owed: the last
// frame of the range before still to give (a range ended between the two), given first. True when this range owes one.
static bool up2(const float *__restrict in, float *__restrict out, uint32_t n, float *last_io, bool owed) {
    float last = *last_io;
    uint32_t i = 0;
    if (owed && n > 0) out[i++] = last;
    const uint32_t pairs = (n - i) / 2;
    if (pairs > 0) {
        last = easydaw_up2_pairs(in, out + i, pairs, last);   // (loops.ti.c)
    }
    const bool odd = ((n - i) & 1u) != 0;
    if (odd) out[n - 1] = 0.5f * (last + in[pairs]), last = in[pairs];
    *last_io = last;
    return odd;
}

// The kit's and the voices' way from 24 kHz to 48: a filter that keeps the highs up2 took away (2.5 dB at 8 kHz, 5 at 12) and
// mirrors some of them above 12 kHz (simon, by ear: air again). As up2 otherwise.
static bool airy(Airy &k, const float *in, float *out, uint32_t n, bool owed) {
    const uint32_t made = (n - (owed ? 1u : 0u) + 1) / 2;
    float x[7 + kRenderFrames / 2 + 1], y[kRenderFrames + 2];
    for (int i = 0; i < 7; i++) x[i] = k.in[i];
    copy_sound(x + 7, in, int(made));
    y[0] = k.owed;
    const uint32_t at = owed ? 1 : 0;
    easydaw_up2_noise(x, y + at, made);
    if (made > 0) k.owed = y[at + 2 * made - 1];
    copy_sound(out, y, int(n));
    for (int i = 0; i < 7; i++) k.in[i] = x[made + uint32_t(i)];
    return ((n - at) & 1u) != 0;
}

// A pad track's 24 kHz frames brought to 48, n out. The reeds, the cello, the organ, the CHOEUR (fine): by the long filter, then their
// highs made again (simon, by ear: as at 48 kHz); the RHODES by up2, as before. From one to the other, faded over the range.
void Groove::raise(int m, const float *in, float *out, uint32_t n, bool owed, bool fine) {
    Raise &k = raise_[m];
    const uint32_t made = (n - (owed ? 1u : 0u) + 1) / 2;
    const bool turned = fine != k.fine;
    float x[7 + kRenderFrames / 2 + 1], old[kRenderFrames];
    for (int i = 0; i < 7; i++) x[i] = k.in[i];
    copy_sound(x + 7, in, int(made));
    if (!fine || turned) {
        float last = k.in[6];
        up2(in, fine ? old : out, n, &last, owed);
        k.fine = false;
    }
    if (fine || turned) {
        float *const to = fine ? out : old;
        float y[4 + kRenderFrames + 2];                // (4 frames from before, then the new, one of them maybe owed to the next)
        for (int i = 0; i < 4; i++) y[i] = k.out[i];
        uint32_t at = 4;
        if (owed) y[at++] = k.owed;
        easydaw_up2_clean(x, y + at, made);
        k.owed = y[at + 2 * made - 1];
        copy_sound(to, y + 4, int(n));
        easydaw_new_highs(y, to, n, 0.13f);
        for (int i = 0; i < 4; i++) k.out[i] = y[n + uint32_t(i)];
    }
    if (turned) cross_in(out, old, n, true);
    k.fine = fine;
    float left = 0.0f;
    for (int i = 0; i < 7; i++) {
        const float v = x[made + uint32_t(i)], size = v < 0.0f ? -v : v;
        k.in[i] = v;
        left = size > left ? size : left;
    }
    keys_last_[m] = left < 1e-6f ? 0.0f : left;
    keys_owed_[m] = ((n - (owed ? 1u : 0u)) & 1u) != 0;
}

void Groove::equalize(int t, int sub, float *mono, uint32_t n, bool half, const TrackTone *tt) {
    Eq &e = eq_state_[t][sub];
    int lo = tt ? tt->low : mix_now(t, kMixLow), hi = tt ? tt->high : mix_now(t, kMixHigh);
    if (t == kDrums) {                                  // and the drum's own
        const int16_t *dv = drum_now(sub);
        lo += dv[kNowLow];
        hi += dv[kNowHigh];
        lo = lo < -kEqMax ? -kEqMax : lo > kEqMax ? kEqMax : lo;
        hi = hi < -kEqMax ? -kEqMax : hi > kEqMax ? kEqMax : hi;
    }
    // The gains glide across the block from where the last one left them: a recorded GRAVE or AIGU never jumps.
    const float to_l = lo == 0 ? 0.0f : enaga::dsp::exp2(float(lo) * (1.0f / 6.02f)) - 1.0f;
    const float to_h = hi == 0 ? 0.0f : enaga::dsp::exp2(float(hi) * (1.0f / 6.02f)) - 1.0f;
    if (to_l == 0.0f && to_h == 0.0f && e.gl == 0.0f && e.gh == 0.0f) { e.low = e.high = 0.0f; return; }
    const float inv = 1.0f / float(n), sl = (to_l - e.gl) * inv, sh = (to_h - e.gh) * inv;
    float st[4] = {e.gl, e.gh, e.low, e.high};
    // 1 - e^(-2 pi f / rate), f = 250 Hz and 2.5 kHz, at 48 kHz (or 24: half)
    const float kLowG = half ? 0.06335f : 0.0322f, kHighG = half ? 0.4803f : 0.279f;
    easydaw_eq(mono, n, st, sl, sh, kLowG, kHighG);   // (loops.ti.c)
    e.low = st[2], e.high = st[3], e.gl = to_l, e.gh = to_h;
}

// SON's second block: COMPRESSE (louder quiet parts, punch), DISTO (driven), ECRASE (fewer samples and steps: an old
// toy's), RADIO (the lows and the highs cut away: a small radio). Each off at 0, a short loop of its own when on.
// The track's settings equalize() and shape() read: once for the 8 drums (they were read for each, a block).
Groove::TrackTone Groove::track_tone(int t) const {
    TrackTone x;
    x.low = mix_now(t, kMixLow), x.high = mix_now(t, kMixHigh), x.lofi = strip_now(t, kLofi);
    x.comp = tone_now(t, kToneComp), x.drive = tone_now(t, kToneDrive), x.crush = tone_now(t, kToneCrush);
    return x;
}

// COMPRESSE at an amount, a block; env: the level it follows. Under 0 (the knob's left) an expander: what is under the level of the
// sound's loud parts (top, forgotten in about 2 s) goes further down, the more the softer: tails, breath and room go, the attacks stay.
static __attribute__((noinline)) float squeezed(float *x, uint32_t n, float amount, float env, float *top, bool half) {
    if (amount < 0.0f) {
        float state[3] = {env, top[0], top[1]};
        easydaw_expand(x, n, state, half ? 0.0396f : 0.02f, half ? 0.0006f : 0.0003f, half ? 0.99998f : 0.99999f, -6.0f * amount);
        top[0] = state[1], top[1] = state[2];
        return state[0];
    }
    const float squeeze = 12.0f * amount, makeup = 1.0f + 2.5f * amount;
    // Past half way it gets dirty: it lets go faster (pumps: 70 ms down to 12 ms) and drives a tube-like curve.
    const float grit = amount > 0.5f ? 2.0f * amount - 1.0f : 0.0f, fall_48 = 0.0003f + 0.0015f * grit;
    const float fall = half ? fall_48 * (2.0f - fall_48) : fall_48;   // (half: at 24 kHz, two frames' worth)
    const float up = half ? 0.0396f : 0.02f;           // quick up (1 ms), slower down (loops.ti.c)
    env = easydaw_compress(x, n, env, up, fall, squeeze, makeup);
    if (grit > 0.0f) {
        const float drive = 1.0f + 3.0f * grit, back = 1.0f / (1.0f + 1.4f * grit);
        enaga_soft_clip_buffer(x, int(n), drive);      // (Enaga's, prebuilt for the unit: the same curve)
        enaga_scale(x, int(n), back);
    }
    return env;
}

// DISTO's curve at one amount, its gain moving by dg a sample (shape, below).
static __attribute__((noinline)) void overdrive(float *x, uint32_t n, float *mem, float *sums, float amount, float drive, float gain, float dg, bool half) {
    const float set[7] = {drive, amount < 0.125f ? 8.0f * amount : 1.0f, 0.03f, 0.95f - 0.25f * amount, half ? 0.0460f : 0.0233f, gain, dg};
    easydaw_overdrive(x, n, mem, set, sums);           // (loops.ti.c)
}

// (the knob moves: the last block's curve, its state left alone)
static __attribute__((noinline)) void overdrive_was(float *x, uint32_t n, const float *mem_now, float amount, float drive, float gain, bool half) {
    float mem[2] = {mem_now[0], mem_now[1]}, spare[2] = {0.0f, 0.0f};
    overdrive(x, n, mem, spare, amount, drive, gain, 0.0f, half);
}

void Groove::shape(int t, int sub, float *mono, uint32_t n, bool half, const TrackTone *tt, int parts) {
    const int slot = tone_slot(t);
    if (slot < 0) return;
    const int lofi = tt ? tt->lofi : strip_now(t, kLofi), r = lofi > 64 ? (lofi - 64) * kSoundMax / 63 : 0;   // RADIO: LOFI's second half
    const int c = tt ? tt->comp : tone_now(t, kToneComp), d = tt ? tt->drive : tone_now(t, kToneDrive);
    const int e = parts & kFxCrush ? (tt ? tt->crush : tone_now(t, kToneCrush)) : 0;
    ToneState &st = tone_state_[slot][sub];
    // COMPRESSE, DISTO and RADIO glide to a new amount over a few blocks (about 5 ms): a recorded one never jumps.
    const uint32_t n48 = half ? 2 * n : n;
    const float quick = eased(0.35f, n48), slow = eased(0.05f, n48), level = eased(0.3f, n48);
    auto glide = [quick](float &now, int to) {
        const float want = float(to) * (1.0f / float(kSoundMax));
        now += quick * (want - now);
        if (to == 0 && now < 0.002f && now > -0.002f) now = 0.0f;
        return now;
    };
    // (each glides once a block: only in the call that runs it, track_fx calling the parts in its order)
    const float comp_was = st.comp;
    const float ca = parts & kFxComp ? glide(st.comp, c) : 0.0f, da = parts & kFxDrive ? glide(st.drive, d) : 0.0f;
    const float ra = parts & kFxRadio ? glide(st.radio, r) : 0.0f;
    // DISTO measured against the sound's own level (simon: on the softer tracks, the Rhodes, the basses, it was hardly heard):
    // a soft sound driven harder, up to 6 times; a loud one as before. The level measured in the first of the two calls
    // (ECRASE's, before the filter), DISTO's later one using it. ECRASE goes by a level of its own, below.
    if ((parts & kFxCrush) && d > 0)
        st.lvl += slow * (enaga::dsp::sqrt(easydaw_energy(mono, n) / float(n ? n : 1)) - st.lvl);
    if (ca == 0.0f && da == 0.0f && e == 0 && ra == 0.0f) {   // (ECRASE just turned off: its last block below)
        if (parts & kFxDrive) st.d_gain = -1.0f, st.d_mem[0] = st.d_mem[1] = 0.0f;
        if (!(parts & kFxCrush) || st.crushed == 0) return;
    }
    float lift = 1.0f;
    if (da > 0.0f) {
        lift = st.lvl > 0.3f / 6.0f ? 0.3f / st.lvl : 6.0f;
        lift = lift < 1.0f ? 1.0f : lift;
    }
    if (ca != 0.0f) {
        const float moved = ca - comp_was;
        const bool moving = moved > 0.0005f || moved < -0.0005f;   // (the knob moves: faded from the last amount to this one)
        float before[kRenderFrames];
        if (moving) {
            copy_sound(before, mono, n);
            float top[2] = {st.top[0], st.top[1]};
            if (comp_was != 0.0f) squeezed(before, n, comp_was, st.env, top, half);
        }
        if (comp_was >= 0.0f && ca < 0.0f) st.top[0] = st.env, st.top[1] = 1.0f;   // (just turned to the left)
        st.env = squeezed(mono, n, ca, st.env, st.top, half);
        if (moving) cross_in(mono, before, n, true);
    }
    if (da > 0.0f) {
        // An overdrive pedal (simon): the lows under 180 Hz pass clean and in phase, the rest is rounded, both sides the same,
        // softly (it follows the playing: a soft note cleaner), its top a little darker as it is pushed, a little clean in it,
        // brought back to the level that came in.
        const bool fresh = st.d_gain < 0.0f;           // (coming in: from the sound as it was)
        const float drive = (1.0f + 24.0f * da * da + 5.0f * da) * lift, inv = 1.0f / float(n ? n : 1);
        const float moved = da - st.d_amt;
        const bool moving = !fresh && (moved > 0.002f || moved < -0.002f);   // (the knob moves: faded from the last block's curve to this one's)
        float before[kRenderFrames], sums[2] = {0.0f, 0.0f};
        if (fresh) st.d_gain = 1.0f / drive, st.d_in = st.d_out = 0.0f;
        if (fresh || moving) copy_sound(before, mono, n);
        if (moving) {
            overdrive_was(before, n, st.d_mem, st.d_amt, st.d_drive, st.d_gain, half);
            if (drive > st.d_drive) st.d_gain *= st.d_drive / drive;   // (pushed harder: not louder while its level is measured again)
        }
        float want = st.d_out > 1e-6f ? st.d_in / st.d_out : 1.0f / drive;
        want = (want > 1.0f ? 1.0f : want) * (1.0f + 0.25f * da);
        if (moving && want > st.d_gain) want = st.d_gain;
        overdrive(mono, n, st.d_mem, sums, da, drive, st.d_gain, (want - st.d_gain) * inv, half);
        const float follow = moving ? 1.0f : level;
        st.d_in += follow * (sums[0] - st.d_in), st.d_out += follow * (sums[1] - st.d_out);
        st.d_gain = want, st.d_amt = da, st.d_drive = drive;
        if (fresh || moving) cross_in(mono, before, n, true);
        if (!(st.d_mem[0] - st.d_mem[0] == 0.0f) || !(st.d_mem[1] - st.d_mem[1] == 0.0f)) st.d_mem[0] = st.d_mem[1] = 0.0f;
    } else if (parts & kFxDrive) {
        st.d_gain = -1.0f, st.d_mem[0] = st.d_mem[1] = 0.0f;
    }
    if (e > 0 || ((parts & kFxCrush) && st.crushed > 0)) {   // (turned off: one block more as it was, faded out)
        const bool turning = (e > 0) != (st.crushed > 0);
        float dry[kRenderFrames];
        if (turning) copy_sound(dry, mono, n);
        const float amount = float(e > 0 ? e : st.crushed) * (1.0f / float(kSoundMax)), cube = amount * amount * amount;
        // Past the middle, far dirtier (simon): down to about 1.6 kHz at the top, what that folds back let through.
        const float late = amount > 0.5f ? 2.0f * amount - 1.0f : 0.0f, dirt = late * (2.0f - late);
        const float hold = 1.0f + (half ? 6.0f + 8.0f * dirt : 13.0f + 16.0f * dirt) * cube, open = amount < 0.125f ? 1.0f - 8.0f * amount : 0.8f * dirt;
        // Only above about 150 Hz (simon: on the bass it reacted to the lows, strangely): the lows kept clean, and a fifth of the
        // rest (a twentieth at the top). The steps go by the sound's own level, a soft one crushed as a loud one, no more: a set size cut a soft sound to
        // nothing past the middle (simon). 64 steps to the level, down to less than one.
        const float loud = st.c_lvl > 0.0005f ? st.c_lvl : 0.0005f;
        float steps = enaga::dsp::exp2(6.0f - 6.0f * amount - 0.6f * dirt) / loud;
        steps = steps > 4096.0f ? 4096.0f : steps;
        const float clean = 0.2f - 0.15f * dirt;
        const float inv = 1.0f / float(n ? n : 1);
        if (st.crushed == 0) st.c_gain = 1.0f - clean, st.c_in = st.c_out = 0.0f;
        // Its level kept: what is held as loud as what came in, measured block after block, gliding.
        float want = st.c_out > 1e-9f ? enaga::dsp::sqrt(st.c_in / st.c_out) : 1.0f;
        want = (1.0f - clean) * (want < 0.7f ? 0.7f : want > 2.5f ? 2.5f : want);
        const float set[7] = {half ? 0.0385f : 0.0194f, 1.0f - (1.0f - open) * enaga::dsp::exp2(-3.6f / hold), steps, 1.0f / steps, clean, st.c_gain, (want - st.c_gain) * inv};
        float mem[3] = {st.c_low, st.c_dark, st.held}, sums[2];
        int32_t count = st.count;
        easydaw_crush(mono, n, mem, &count, int32_t(hold * 4096.0f), set, sums);   // (loops.ti.c)
        st.c_gain = want;
        const bool good = mem[0] - mem[0] == 0.0f && mem[1] - mem[1] == 0.0f && sums[0] - sums[0] == 0.0f && sums[1] - sums[1] == 0.0f;
        st.c_low = good ? mem[0] : 0.0f, st.c_dark = good ? mem[1] : 0.0f, st.held = good ? mem[2] : 0.0f, st.count = count;
        if (good) {
            st.c_lvl += slow * (enaga::dsp::sqrt(sums[0] * inv) - st.c_lvl);
            st.c_in += slow * (sums[0] - st.c_in), st.c_out += slow * (sums[1] - st.c_out);
        }
        if (turning) cross_in(mono, dry, n, e > 0);
        st.crushed = int16_t(e);
    }
    if (ra > 0.0f) {
        const float amount = ra;
        const float rate = float(ENAGA_SAMPLE_RATE) * (half ? 0.5f : 1.0f);
        const float g = 1.0f - enaga::dsp::exp(-6.2831853f * 40.0f * enaga::dsp::exp2(5.6f * amount) / rate);
        // and the highs too (12 kHz down to 2.5 kHz): a narrow band, as a small loudspeaker
        const float h = 1.0f - enaga::dsp::exp(-6.2831853f * 12000.0f * enaga::dsp::exp2(-2.3f * amount) / rate);
        float tops[kRenderFrames], lows[kRenderFrames];   // (the two one-poles by Enaga's block function)
        enaga_one_pole pt = {st.high}, pl = {st.low};
        easydaw_one_pole_to(mono, tops, uint32_t(n), &pt.y, h);
        easydaw_one_pole_to(tops, lows, uint32_t(n), &pl.y, g);
        const float k = 1.0f + amount;
        easydaw_band(mono, tops, lows, n, k);
        st.low = pl.y, st.high = pt.y;
    }
}

// The unit's cycle counter (TSCL): for measuring what each part costs. 0 on a PC.
static inline uint32_t cycles() {
#ifdef __TMS320C6X__
    uint32_t c;
    __asm__ __volatile__("mvc .s2 TSCL, %0" : "=b"(c));
    return c;
#else
    return 0;
#endif
}

// A safety (simon: a sound running away, then one ear silent for good): what is not a number (NaN, infinite) becomes
// silence and the rest is held within +-8, before anything with a memory (the echo, the reverbs, the master's
// filters) can keep it forever. True when something had to be cleaned.
// (Ten buffers a block: it was 15 % of the unit's time with fminf/fmaxf, which GCC makes calls on the unit, and a
// branch per sample. Now on the float's bits, masks only, in loops.ti.c for TI's cl6x: the same result.)
typedef uint32_t __attribute__((may_alias)) float_bits;   // (a float read as its bits, legally)
static bool clean(float *x, uint32_t n) {
    return easydaw_clean(reinterpret_cast<float_bits *>(x), n) != 0;   // (loops.ti.c)
}

// A track's sound (mono) into the mix at l, r (ol null: not there), and into two sends (each skipped when not sent).
// The gains glide from where they were to the new ones across the block (Enaga's ramped add, prebuilt for the unit):
// a step's new VOLUME, PAN or send never jumps, whatever the block.
static void add_mix(MixGain &g, const float *mono, uint32_t n, float l, float r, float *ol, float *orr, float send,
                    float *sl, float *sr, float verb, float *vl, float *vr, float per_ms5 = 1.0f / 240.0f) {
    const float target[6] = {l, r, l * send, r * send, l * verb, r * verb};
    if (!g.set) {
        for (int k = 0; k < 6; k++) g.now[k] = target[k];
        g.set = true;
    }
    // (Glided too, about 5 ms: a step's VOLUME, PAN or send moved in one block still clicked, simon.)
    const float inv = 1.0f / float(n), k5 = float(n) * per_ms5 < 1.0f ? float(n) * per_ms5 : 1.0f;
    float step[6];
    for (int k = 0; k < 6; k++) step[k] = (target[k] - g.now[k]) * k5 * inv;
    if (ol) enaga_ramp_stereo_add(mono, ol, orr, int(n), &g.now[0], &g.now[1], step[0], step[1]);
    else g.now[0] = target[0], g.now[1] = target[1];
    if (send > 0.0f || g.now[2] > 1e-5f || g.now[3] > 1e-5f) enaga_ramp_stereo_add(mono, sl, sr, int(n), &g.now[2], &g.now[3], step[2], step[3]);
    else g.now[2] = target[2], g.now[3] = target[3];
    if (verb > 0.0f || g.now[4] > 1e-5f || g.now[5] > 1e-5f) enaga_ramp_stereo_add(mono, vl, vr, int(n), &g.now[4], &g.now[5], step[4], step[5]);
    else g.now[4] = target[4], g.now[5] = target[5];
}

// The vu-meters (GLOBAL's, the bar at the top): each track's loudest, kept until the screen reads it. Two samples side by
// side in every 16: to be seen, not measured (simon), so next to nothing a block.
void Groove::meter(int track, const float *x, uint32_t n, float gl, float gr) {
    if (!meter_on_) return;
    float m0 = 0.0f, m1 = 0.0f;
    for (uint32_t i = 0; i + 1 < n; i += 16) {
        const float a = x[i] < 0.0f ? -x[i] : x[i], b = x[i + 1] < 0.0f ? -x[i + 1] : x[i + 1];
        m0 = a > m0 ? a : m0, m1 = b > m1 ? b : m1;
    }
    const float m = m0 > m1 ? m0 : m1;
    if (m * gl > meter_[track]) meter_[track] = m * gl;
    if (m * gr > meter_r_[track]) meter_r_[track] = m * gr;   // (left and right by the track's pan)
}

// PITCH (MIDI A D, simon: a pitch bend): -64..64 = -2..+2 semitones, the notes playing bent; it glides a little each
// block (no step heard), back to 1 as the knob springs back (app.cpp).
float Groove::bend(int track, uint32_t frames) {
    const float want = enaga::dsp::exp2(float(strip_heard(track, kBend)) * (2.0f / 12.0f / 64.0f));
    float &b = bend_now_[track];
    b += (want - b) * eased(0.5f, frames);
    if ((b - want) * (b - want) < 1e-10f) b = want;
    return b;
}

// AUTOPAN (PISTE C4): from side to side, once a bar, as wide as turned (follows the song, or the tempo when stopped).
float Groove::autopan(int t) const {
    const int a = strip_now(t, kAutoPan);
    if (a == 0) return 0.0f;
    const float turns = beat_now_ * 0.25f;
    return float(a) * (1.0f / float(kSoundMax)) * enaga::dsp::sin_turns(turns - float(int32_t(turns)));
}

// HACHE (PISTE C3): the track cut in time, half of each length off (a little ramp: no click); POMPE (C2, BAISSE before): the track
// lower under the kick (the drums' lows, followed: hand-played kicks too, any kick). duck: false for the kick itself.
// To the right, two halves (simon, 25 Dec): up to the middle as deep as the kick is loud, a clean mix; then deeper and slower to
// come back, any kick the same, down to a wave on the beat. To the left (simon, 25 Dec) the other way round: closed, open while the kick sounds. The amount glides by steps of 64 frames
// (however long the block: the two chains the same), so neither a step's movement nor crossing 0 clicks.
void Groove::pump(int track, float *x, float *side, uint32_t n) {
    const int d = strip_now(track, kDuck);
    const float want = float(d) * (1.0f / float(kSoundMax));
    float a = pump_[track];
    const float *duck = duck_ + part_from_, *far = duck_far_ + part_from_;
    for (uint32_t done = 0; done < n;) {
        if (a == want && a == 0.0f) break;
        const uint32_t some = a == want ? n - done : n - done < kHalfFrames ? n - done : kHalfFrames;
        const float was = a, off = want - a;
        a = off < 0.004f && off > -0.004f ? want : a + 0.2f * off;
        if (was * a < 0.0f) a = 0.0f;                  // (from one side to the other: through nothing)
        const float one = 1.0f / float(some);
        if (was > 0.0f || a > 0.0f) {                  // (to the right: as the kick, then deeper, simon)
            const float deep = pump_deep(was), deep_to = pump_deep(a), same = pump_same(was) * (1.0f - deep), same_to = pump_same(a) * (1.0f - deep_to);
            easydaw_duck_far(x + done, duck + done, far + done, some, same, 0.97f * deep, (same_to - same) * one, 0.97f * (deep_to - deep) * one);   // (loops.ti.c)
            if (side) easydaw_duck_far(side + done, duck + done, far + done, some, same, 0.97f * deep, (same_to - same) * one, 0.97f * (deep_to - deep) * one);
            done += some;
            continue;
        }
        const float base = 1.0f + was, dbase = (a - was) * one;
        easydaw_duck(x + done, duck + done, some, base, -was, dbase, (was - a) * one);   // (loops.ti.c)
        if (side) easydaw_duck(side + done, duck + done, some, base, -was, dbase, (was - a) * one);
        done += some;
    }
    pump_[track] = a;
}
void Groove::track_time(int track, float *mono, uint32_t n, bool duck, bool duck_only, float *side) {
    const int hache = strip_now(track, kHache), c = chop_choice(hache);   // (the drums': PUNCH)
    if (duck && track != kDrums) pump(track, mono, side, n);
    float shut = chop_gain_[track];
    if (duck_only || (c == 0 && !chopping(track))) return;
    // Each length a swell (simon: musical, not a square): up in 5 ms at its start (simon), held full for a quarter of the
    // length (simon: it peaked and fell at once, too little level left), then down to silence before the next (simon: too
    // much went through): -40 dB at its end. OFF: back up in 5 ms.
    static const float kLength[kChopChoices] = {1.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};   // beats (BLANCHE .. 1/32, three triplets)
    const float per = quick_ / kLength[c], step = beat_step_ * per;
    float ph = beat_now_ * per + (hache < 0 ? 0.5f : 0.0f);   // (left: off the beat)
    ph -= float(int32_t(ph));
    // (a new length began since the last block: the phase went round. Not a hair below where the last block ended: summed
    // frame by frame, that one runs a little ahead of the clock's, and it re-opened the gate every block, simon: too much let through.)
    bool rise = chop_rise_[track] || ph + 0.5f < chop_ph_[track] || c == 0;
    constexpr float kUp = 1.0f / (0.005f * float(ENAGA_SAMPLE_RATE));
    const float kDown = enaga::dsp::exp2(-1.442695f * beat_step_ * per * (1.0f / 0.16f));
    float st[2] = {1.0f - shut, ph};
    int32_t up = rise ? 1 : 0;
    if (side) {
        float ss[2] = {st[0], st[1]};
        int32_t us = up;
        easydaw_chop(side, n, ss, &us, c == 0 ? 1 : 0, kUp, kDown, step, 0.25f);
    }
    easydaw_chop(mono, n, st, &up, c == 0 ? 1 : 0, kUp, kDown, step, 0.25f);   // (loops.ti.c)
    const float g = st[0];
    ph = st[1];
    chop_rise_[track] = up != 0, chop_ph_[track] = ph;
    shut = 1.0f - g;
    chop_gain_[track] = c == 0 && shut < 1e-4f ? 0.0f : shut;
    // Cut, the track is quieter on the whole (simon: HACHE is great but too soft): brought up 4 dB while on, gliding
    // across the block (on or off: no step).
    const float boost = c == 0 ? 1.0f : 1.58f, from = chop_boost_[track], db = (boost - from) / float(n ? n : 1);
    easydaw_ramp(mono, n, from, db);                    // (loops.ti.c)
    if (side) easydaw_ramp(side, n, from, db);
    chop_boost_[track] = boost;
}

// PUNCH (the drums' PISTE C, simon): the kit's attacks against its body, -64 to 64, 0 as it is. Two followers of the
// kit's level, a quick one and a slow one: where the quick one is over the slow one, an attack. Up: the body after
// each hit pushed down (up to 17 dB), the hits left as they are: snappy, clicky at the top. Down: the attacks pushed
// down instead: soft, felted, as if played with brushes. Never louder: the gain only ever goes down.
void Groove::punch(float *left, float *right, uint32_t n) {
    const float want = float(strip_now(kDrums, kDuck)) * (1.0f / 64.0f);
    const float was = punch_;
    punch_ += (want - punch_) * eased(0.35f, n);                 // (gliding: a move never jumps)
    if (want == 0.0f && punch_ * punch_ < 4e-6f) punch_ = 0.0f;
    if (punch_ == 0.0f && was == 0.0f) { punch_fast_ = punch_slow_ = punch_hold_ = 0.0f, punch_gain_ = 1.0f; return; }
    // Fast: up at once, held 12 ms, then down in ~14 ms; slow: follows it, up in ~26 ms, down in ~100 ms; the gain
    // glides in ~1 ms (loops.ti.c; simon: it was grainy, the gain followed the kick's own wave).
    float tr[kRenderFrames], st[4] = {punch_fast_, punch_hold_, punch_slow_, punch_gain_};
    easydaw_punch(tr, left, right, n, st, was, (punch_ - was) / float(n));
    const float fast = st[0], slow = st[2], gain = st[3];
    punch_fast_ = fast - fast == 0.0f ? fast : 0.0f, punch_slow_ = slow - slow == 0.0f ? slow : 0.0f;
    punch_hold_ = st[1] > 0.0f ? st[1] : 0.0f, punch_gain_ = gain - gain == 0.0f ? gain : 1.0f;
    enaga_multiply(left, tr, int(n));                  // (the same gain on both sides, by Enaga's block function)
    enaga_multiply(right, tr, int(n));
}

// The two chains, before a job: the ring's place of the one just heard empty for the last one, the MIDI notes of this one.
void Groove::next_job() {
    playing_ = halves_ - kLeadJobs * kJobHalves;
    const uint32_t old = ring(playing_ - kJobHalves);
    for (float *x : {bus_l_, bus_r_, send_l_, send_r_, verb_l_, verb_r_, duck_, duck_far_}) enaga_clear(x + old, int(kJobFrames));
    for (int &t : touched_) if (t > 0) t--;
    int kept = 0;
    for (int i = 0; i < midi_late_count_; i++) {
        const FiledNote s = midi_late_[i];
        if (int32_t(s.at - playing_) >= int32_t(kJobHalves)) { midi_late_[kept++] = s; continue; }
        arp_gate_ = s.gate, arp_shift_ = s.shift, note_long_ = s.longer;
        const int32_t in = int32_t(s.at - playing_);       // (its place in the job, its length from there)
        wire_half_ = in > 0 ? uint32_t(in) : 0, wire_timed_ = true;
        const int code = note_code(s.row, paged(s.track) ? s.page : 0);
        midi_on(s.track, s.row, s.step, s.velocity, s.page);
        if (midi_note_[s.track][code] >= 0 && midi_left_[s.track][code] > 0) midi_left_[s.track][code] += int32_t(wire_half_ * kHalfFrames);
    }
    wire_half_ = 0, wire_timed_ = false;
    midi_late_count_ = kept, arp_gate_ = 0, arp_shift_ = 0, note_long_ = 1.0f;
    if (click_next_ && click_job_ == playing_ / kJobHalves) click_next_ = false, click_left_ = kClickFrames, click_phase_ = 0.0f;
}

// Not the track open or one played a moment ago (its pads and knobs live). Each track two pairs of jobs in a row: the second
// finds its code and its settings still in the cache. Half the tracks begin on the even pairs, half on the odd ones, so that they
// don't all fall due at once; one that is late, or out of step, a pair as soon as there is one.
// A track that ducks (POMPE) under drums not there yet (the drums' track open: simon's usual screen) is made as well, up to
// where the drums come in (hold_tail): what is left waits for them (finish). Left whole until then (before), every
// ducked track was computed a job at a time, as if it were open: 13 points on a song with three of them.
// From audio() (brief), a track whose job doesn't fit in what is left of the block is left to the main context: a job is four
// blocks of sound, one heavy track (the PIANO, chords) took a block and a half and Enaga played three silent (simon's
// journals, 25 Dec: +3, +3, +3).
bool Groove::work_ahead(bool brief, uint32_t room, const uint32_t *until) {
    if (!chains_) return false;
    const uint32_t last = until ? *until : halves_;
    const bool hands = live_track_ != kAllAhead, drums_live = live_track_ == kDrums || (hands && touched_[kDrums] > 0);
    for (int begun = 1; begun >= 0; begun--)
        for (int k = 0; k < kTrackCount; k++) {
            const int t = mix_order_[k];
            // (two jobs at once; one alone for audio(), two could be longer than its block, then one more to be even again)
            const uint32_t at = done_[t], jobs = brief || at / kJobHalves % 2 != 0 || (until && int32_t(last - at) < int32_t(2 * kJobHalves)) ? 1 : 2, end = at + jobs * kJobHalves;
            if (int32_t(at - playing_) <= 0 || int32_t(last - end) < 0) continue;
            if (t == live_track_ || (hands && touched_[t] > 0) || (brief && (t == kDrums || job_cost_[t] > room))) continue;
            const bool ducks = t != kDrums && (strip_now(t, kDuck) != 0 || pump_[t] != 0.0f);
            const uint32_t turn = ducks && !drums_live ? 0u : uint32_t(k) & 1u;   // (the drums are first: those under them just after)
            const bool first = (at / (2 * kJobHalves) & 1u) == turn;
            if (first == (begun != 0)) continue;
            if (!until && first && int32_t(halves_ - end) < int32_t(2 * kJobHalves) && int32_t(at - playing_) > int32_t(kJobHalves)) continue;
            // A voice whose FLOU the chip hasn't done yet: another track meanwhile, not a wait (2.6 points of it), while there is time.
            if (is_voice(t) && int32_t(at - playing_) > int32_t(2 * kJobHalves) && !chip_blur_[voice_slot(t)].ready(kJobFrames + 1)) continue;
            const uint32_t from = cycles();
            const bool there = !ducks || int32_t(done_[kDrums] - end) >= 0;
            if (there && owed_[t] != at) look_from(owed_[t]), out_l_ = bus_l_, out_r_ = bus_r_, finish(t, at);   // (what waited for the drums first, in order)
            look_from(at);
            holding_ = !there;
            compute(t, at, jobs * kJobFrames, bus_l_ + ring(at), bus_r_ + ring(at));
            holding_ = false;
            cols_ = col_;
            // (of two in a row the second costs less: one alone, more than half; the dearest is forgotten in a few bars)
            const uint32_t took = cycles() - from, one = jobs == 2 ? took / 8 * 5 : took, kept = job_cost_[t] - job_cost_[t] / 4096;
            job_cost_[t] = one > kept ? one : kept;
            return true;
        }
    return false;
}

uint32_t Groove::parts_ready(bool begun) const {
    uint32_t ready = 0;
    const uint32_t at = begun ? playing_ : playing_ + kJobHalves;
    for (int k = 1; chains_ && k < kTrackCount; k++) ready |= int32_t(owed_[mix_order_[k]] - at) > 0 ? 4u << k : 0u;
    const int32_t drums = int32_t(owed_[kDrums] - at);
    if (chains_) ready |= (drums > 0 ? 1u << kDrumPart : 0u) | (drums >= int32_t(kJobHalves) ? 2u << kDrumPart : 0u);
    return ready;
}

// The end of a track's effects, from POMPE on, and its place in the mix: now, or held until the drums are there.
void Groove::end_track(int t, float *mono, uint32_t from, uint32_t n, const Tail &tail) {
    if (!holding_) { mix_tail(t, mono, from, n, tail); return; }
    copy_sound(held_[t - 1] + from, mono, n);
    const uint32_t at = part_at_;                      // (a job at a time, as it will be taken up)
    for (uint32_t done = 0; done < n;) {
        const uint32_t place = (at + done / kHalfFrames) % kHalves, room = kJobFrames - (from + done) % kJobFrames, some = n - done < room ? n - done : room;
        Tail &kept = tails_[t - 1][place];
        kept = tail;
        kept.beat += float(done) * beat_step_, kept.frames = some;
        done += some;
    }
}
// The PIANO's board, its sides: more on the left, as much less on the right (heard in mono: nothing). Its gains glide as the track's.
void Groove::add_side(int m, const float *side, uint32_t n, float l, float r, float *ol, float *orr) {
    float &gl = side_now_[m][0], &gr = side_now_[m][1];
    const float k = float(n) * (1.0f / 240.0f) < 1.0f ? 1.0f / 240.0f : 1.0f / float(n);
    enaga_ramp_stereo_add(side, ol, orr, int(n), &gl, &gr, (l - gl) * k, (-r - gr) * k);
}
// What a track computed ahead still owes, up to `to` (64s of frames since the start).
void Groove::finish(int t, uint32_t to) {
    for (; int32_t(to - owed_[t]) > 0; owed_[t]++) {
        Tail &tail = tails_[t - 1][owed_[t] % kHalves];
        if (tail.frames == 0) continue;
        const uint32_t from = owed_[t] % kHalves * kHalfFrames;
        part_from_ = from, beat_now_ = tail.beat;
        mix_tail(t, held_[t - 1] + from, from, tail.frames, tail);
        tail.frames = 0;
    }
}
void Groove::mix_tail(int t, float *mono, uint32_t from, uint32_t n, const Tail &tail) {
    equalize(t, 0, mono, n);
    strip_sound(t, mono, n, nullptr, kFxLofi);
    shape(t, 0, mono, n, false, nullptr, kFxComp);
    const int own = melodic_slot(t);
    const bool piano = own >= 0 && kind(t) == kPiano && instrument_[t] == kPianoAcoustic;
    float side[kRenderFrames];
    const bool board = piano || (own >= 0 && boards_[own].rings());   // (another instrument: it rings out)
    if (board) boards_[own].render(mono, side, n, piano ? 1.0f : 0.0f);
    track_time(t, mono, n, true, false, board ? side : nullptr);   // (after COMPRESSE, which brought back up what POMPE and HACHE lower: simon, 25 Dec)
    float *const ol = out_l_ + from, *const orr = out_r_ + from;
    const bool trem = tail.trem > 0.0f;
    if (trem) {                                        // TREMOLO: from side to side
        const int m = melodic_slot(t);
        float wl[kRenderFrames], wr[kRenderFrames];
        tremolo_[m] = easydaw_tremolo(wl, wr, n, tremolo_[m], tail.trem_step, tail.trem, tail.l, tail.r);   // (loops.ti.c)
        enaga_mix_product(ol, mono, wl, int(n), 1.0f);
        enaga_mix_product(orr, mono, wr, int(n), 1.0f);
    }
    // (no TREMOLO: the gains ramp across the block with the sends, as every track's: VOLUME and PAN stepped here)
    add_mix(mix_gain_[tail.slot], mono, n, tail.l, tail.r, trem ? nullptr : ol, trem ? nullptr : orr, tail.send, send_l_ + from, send_r_ + from,
            tail.verb, verb_l_ + from, verb_r_ + from);
    if (board) add_side(own, side, n, tail.l, tail.r, ol, orr);
    meter(t, mono, n, tail.l, tail.r);
    widen(t, mono, n, tail.l, tail.r, ol, orr);
}

// One track's job, unless it is there already (work_ahead).
void Groove::mix_track(int t, float *left, float *right, uint32_t frames) {
    if (!chains_) { compute(t, playing_, frames, left, right); return; }
    if (int32_t(done_[t] - playing_) > 0) {            // (there; what waited for the drums is left)
        if (int32_t(owed_[t] - playing_) <= 0) out_l_ = bus_l_, out_r_ = bus_r_, finish(t, playing_ + kJobHalves);
    } else compute(t, playing_, brief_ && t == kDrums ? frames / 2 : frames, bus_l_ + ring(playing_), bus_r_ + ring(playing_));
}

// A track's frames from `at` on: whole, or in pieces when it has notes that start inside them (filed by start()): up to
// them, those notes started, then on. So a note falls where it did with blocks of 64 frames, and only a track that has one
// there pays for it.
void Groove::compute(int t, uint32_t at, uint32_t frames, float *left, float *right) {
    if (wear_any_) take_worn(t);
    const uint32_t base = chains_ ? ring(at) : 0;
    const float beat = chains_ ? beats_[at / kJobHalves % (2 * kRingJobs)] + float(at % kJobHalves * kHalfFrames) * beat_step_ : beat_block_;
    out_l_ = left - base, out_r_ = right - base;
    const auto part = [&](uint32_t from, uint32_t n) {
        part_from_ = base + from, part_at_ = at + from / kHalfFrames;
        beat_now_ = beat + float(from) * beat_step_;
        if (t == kDrums) mix_drums(left - base, right - base, base + from, n);
        else if (is_voice(t)) {
            if (t == kVoice3) ease_beat(n);
            mix_voice(t, base + from, n);
            if (t == kVoice3 && stems_any_) mix_stems(left - base, right - base, base + from, n);
        }
        else if (kind(t) == kBass) mix_bass(t, base + from, n);
        else mix_keys(t, base + from, n);
    };
    if (chains_) {
        done_[t] = at + frames / kHalfFrames;
        if (!holding_) owed_[t] = done_[t];
        beat_now_ = beat;
        smooth_gain(t, frames);
        if (t == kVoice3) {
            if (tape_free_ || tape_mode() == kTapeFree) run_tape(at, frames);
            for (uint32_t n = 0; n < frames; n += kJobFrames) update_loops();
            if (tape_free_) log_tape(at, frames);
        }
        if (t == kVoice && slowing_any_) slow_down();
        play_filed(t, at);
    }
    uint32_t from = 0;
    for (uint32_t h = 1; h * kHalfFrames < frames; h++) {
        if (!has_filed(t, at + h)) continue;
        part(from, h * kHalfFrames - from);
        from = h * kHalfFrames;
        if (t == kVoice3) beat_now_ = beat + float(from) * beat_step_;   // (where a long sound starts)
        play_filed(t, at + h);
    }
    part(from, frames - from);
}

bool Groove::has_filed(int track, uint32_t at) const {
    for (int i = 0; i < filed_count_; i++)
        if (filed_[i].track == track && filed_[i].at == at) return true;
    return false;
}
// The notes kept for these 64 frames (or before), a track's: now.
void Groove::play_filed(int track, uint32_t at) {
    int kept = 0;
    const int count = filed_count_, m = melodic_slot(track);
    starting_at_ = at;
    for (int i = 0; i < count; i++) {
        const FiledNote s = filed_[i];
        if (s.track != track || int32_t(s.at - at) > 0) { filed_[kept++] = s; continue; }
        if (s.step != -1 && kind(track) == kBass && m >= 0 && (bass_from_pad_[m] || (s.step >= 0 && song_holds(m, s.at)))) continue;   // (a pad held since: it wins; then a note of the song's)
        arp_gate_ = s.gate, arp_shift_ = s.shift, arp_page_ = s.page, note_long_ = s.longer, repeat_ = s.repeat, shade_ = s.shade, left_out_ = false;
        start(track, s.row, s.velocity, s.step);
        if (s.bass_gate != -2 && m >= 0 && !left_out_) bass_gate_left_[m] = s.bass_gate;
    }
    filed_count_ = kept;
    starting_at_ = playing_;
    arp_gate_ = 0, arp_shift_ = 0, arp_page_ = kAnyPage, note_long_ = 1.0f, repeat_ = false, shade_ = 0;
}
// How long the bass's note just started lasts (frames of the mix, -1 until let go): with it, if it waits.
void Groove::set_bass_gate(int track, int32_t gate) {
    if (filing_ && filed_count_ > 0 && filed_[filed_count_ - 1].track == track) filed_[filed_count_ - 1].bass_gate = gate;
    else bass_gate_left_[melodic_slot(track)] = gate;
}

float Groove::deep_wave(float beats) {                   // (shut for an eighth of a beat, open again at 0.7)
    const float x = (beats - 0.12f) * (1.0f / 0.58f);
    return x <= 0.0f ? 1.0f : x >= 1.0f ? 0.0f : 1.0f - x * x * (3.0f - 2.0f * x);
}

// POMPE's ears: the lows (under about 120 Hz) of the drums as they leave their track (simon: not the kick alone, an easy
// sidechain), followed: up in about 5 ms, back by the next beat. 0 to 1. mid: half of left + right; null: silence.
void Groove::follow_kick(const float *mid, uint32_t from, uint32_t n) {
    float full[kRenderFrames];
    if (mid) copy_sound(full, mid, n), enaga_scale(full, int(n), 2.0f);   // (at VOLUME 80, as loud as it was before the track)
    else enaga_clear(full, int(n));
    float st[2] = {kick_lp_, kick_env_};
    // The deep wave (POMPE past half way): each hit found, by 64 frames whatever the block, then the same wave in the song's time, a soft kick's as a
    // loud one's. A hit: over half the loudest lately (up in 10 ms, forgotten in 4 s), and well over the lowest since the last.
    for (uint32_t done = 0; done < n;) {
        const uint32_t some = n - done < kHalfFrames ? n - done : kHalfFrames;
        easydaw_kick_follow(duck_ + from + done, full + done, some, st, beat_step_ * (1.0f / 0.15f));
        const float now = st[1], was = deep_wave(kick_since_);
        kick_top_ += now > kick_top_ ? 0.13f * (now - kick_top_) : 0.00033f * (kKickLeast - kick_top_);
        if (now < kick_low_) kick_low_ = now;
        if (now > 0.5f * kick_top_ && now > 1.6f * kick_low_) kick_since_ = 0.0f, kick_low_ = now;
        else if (kick_since_ < 8.0f) kick_since_ += float(some) * beat_step_;
        easydaw_glide_line(duck_far_ + from + done, some, &kick_far_, was, (deep_wave(kick_since_) - was) / float(some));
        done += some;
    }
    if (!(kick_top_ - kick_top_ == 0.0f && kick_top_ > kKickLeast)) kick_top_ = kKickLeast;
    const float lp = st[0], env = st[1];
    kick_lp_ = lp - lp == 0.0f ? lp : 0.0f, kick_env_ = env - env == 0.0f ? env : 0.0f;
}

void Groove::mix_drums(float *left, float *right, uint32_t from, uint32_t n) {
    const uint32_t drums_from = cycles();
    // The drums: each its own (CRUNCH, FLANGER, GRAVE/AIGU, SON's shape), then the kit together through PISTE (as every
    // track: filter, LOFI, FLANGER, CRUNCH, HACHE, LARGEUR), its left and right apart. Their sends go each from its drum.
    // All at 24 kHz, where the drums are made (simon: optimised to the most), up to DISTO, then the kit at 48 (up2): one
    // step up for the kit, not one a drum, and its first effects for half (track_fx_early, track_fx_late: as the basses).
    const bool owed = drum_owed_;
    const uint32_t m = (n - (owed ? 1u : 0u) + 1) / 2;
    constexpr uint32_t kHalf = kRenderFrames / 2 + 1;
    float half[6][kHalf];                              // the kit's left and right, its ECHO's, its REVERB's
    float (&monos)[kSoundCount][kHalf] = drum_monos_;  // (too big for the stack)
    float gains[kSoundCount];
    uint32_t sounding = 0;
    bool ducking = false;                              // (a track's BAISSE on: the drums' lows followed for it)
    for (int t = 1; t < kTrackCount && !ducking; t++) ducking = strip_now(t, kDuck) != 0 || pump_[t] != 0.0f;   // (the drums' own lane: PUNCH)
    const TrackTone kit = track_tone(kDrums);
    const float worn = float(son(kDrums, 2)) * 0.1f;
    const int8_t *const kit_lane = cols_ + kColStrip + strip_lane(kDrums, kKitFlange);
    const volatile int8_t *const kit_set = strip_val_ + strip_lane(kDrums, kKitFlange);
    for (int i = 0; i < 4; i++) kit_moves_[i] = kit_lane[i] != kNoMovement ? kit_lane[i] : kit_set[i];
    for (int s = 0; s < kSoundCount && m > 0; s++) {
        bool over = rows_over_ >> s & 1u;              // (an open hat played by hand, over the song's)
        if (over && !drums_over_[s].active()) over = false, rows_over_ = uint8_t(rows_over_ & ~(1u << s));
        if (!drums_[s].active() && !over) continue;
        sounding |= 1u << s;
        float *const mono = monos[s];
        enaga_clear(mono, int(m));
        if (drums_[s].active()) drums_[s].render_add(mono, m);
        if (over) drums_over_[s].render_add(mono, m);
        // CRUNCH (the drum's own, SYNTHESE): a fuzz; ABIME (the kit's SON 3): how worn.
        const float worn_out = float(drum_now(s)[kNowFx1]) * (1.0f / float(kAmountMax));
        if (worn_out > 0.0f && m > 0) {                // (as loud with it as without: soft hats came out 7 dB up)
            crunch(mono, m, worn_out, worn, fuzz_[s], true);
        }
        ring(s, mono, m);
        flanger(s, mono, m, true);
        equalize(kDrums, s, mono, m, true, &kit);
        // The drum's own GAIN (8 as made, squared as a fader).
        const float g = float(drum_now(s)[kNowGain]) * (1.0f / float(kDrumGainStart));
        gains[s] = g * g;
    }
    if (!ducking) kick_lp_ = kick_env_ = kick_far_ = kick_low_ = 0.0f, kick_top_ = kKickLeast, kick_since_ = 8.0f;         // (nobody listening: from silence when a POMPE is turned up)
    drum_owed_ = ((n - (owed ? 1u : 0u)) & 1u) != 0;   // (up2's)
    if (!sounding && drums_tail_ == 0) {
        for (int k = 0; k < 4; k++) drum_last_[k] = 0.0f;
        kit_air_[0] = kit_air_[1] = {};
        if (ducking) follow_kick(nullptr, from, n);
        prof_[kDrums] = prof_[kDrums] + (cycles() - drums_from);
        return;
    }
    enaga_clear(half[0], int(m)), enaga_clear(half[1], int(m));
    bool sent[2] = {false, false};                     // ECHO, REVERB: some drum's
    float gl, gr;
    track_gains(kDrums, &gl, &gr);
    for (int s = 0; s < kSoundCount; s++) {
        if (!(sounding & (1u << s))) continue;
        float *const mono = monos[s];
        // The drum's PAN (from its place, 5 all the way).
        const float at = enaga::dsp::clamp(kPan[s] + (0.5f / float(kDrumPanMax)) * float(drum_now(s)[kNowPan]), 0.0f, 1.0f);
        const float l = kLevel[s] * (1.0f - at) * 1.4f * gl * gains[s], r = kLevel[s] * at * 1.4f * gr * gains[s];
        const float send = float(drum_now(s)[kNowEcho]) * (1.0f / float(kEchoMax));
        const float verb = float(drum_now(s)[kNowVerb]) * (1.0f / float(kEchoMax));
        const float *const was = mix_gain_[s].now;       // (a send turned down glides to 0: add_mix's own limit)
        const bool on[2] = {send > 0.0f || was[2] > 1e-5f || was[3] > 1e-5f, verb > 0.0f || was[4] > 1e-5f || was[5] > 1e-5f};
        for (int k = 0; k < 2; k++)
            if (on[k] && !sent[k]) sent[k] = true, enaga_clear(half[2 + 2 * k], int(m)), enaga_clear(half[3 + 2 * k], int(m));
        add_mix(mix_gain_[s], mono, m, l, r, half[0], half[1], send, half[2], half[3],
                verb, half[4], half[5], 1.0f / 120.0f);   // (> REVERB: the song's, as every track)
        meter(kDrums, mono, m, l, r);
    }
    for (int k = 0; k < 2; k++) {
        float *const last = drum_last_ + 2 * k;
        if (!sent[k] && last[0] == 0.0f && last[1] == 0.0f) continue;
        for (int side = 0; side < 2; side++) {
            if (!sent[k]) enaga_clear(half[2 + 2 * k + side], int(m));
            float full[kRenderFrames];
            up2(half[2 + 2 * k + side], full, n, &last[side], owed);
            float *const to = k ? side ? verb_r_ : verb_l_ : side ? send_r_ : send_l_;
            enaga_add(to + from, full, int(n));
        }
    }
    {                                                  // the kit's PISTE (and its effects' tails, a second after)
        float kit_l[kRenderFrames], kit_r[kRenderFrames];
        drums_tail_ = sounding ? uint32_t(ENAGA_SAMPLE_RATE) : drums_tail_ > n ? drums_tail_ - n : 0;
        // The track's effects once on the whole kit, not on each drum (up to 8 times: simon, CPU), in track_fx's order
        // (GRAVE/AIGU stay on each drum, with its own); COMPRESSE so a group's, the kit glued. The SON block's left
        // and right each their own state (0, 1); PISTE's left and right together (see strip_sound).
        if (m > 0) {
            strip_sound(kDrums, half[0], m, half[1], kFxCrunch, true);
            for (int side = 0; side < 2; side++) shape(kDrums, side, half[side], m, true, &kit, kFxCrush);
            strip_sound(kDrums, half[0], m, half[1], kFxMove | kFxFilter, true);
        }
        airy(kit_air_[0], half[0], kit_l, n, owed);
        airy(kit_air_[1], half[1], kit_r, n, owed);
        shape(kDrums, 0, kit_l, n, false, &kit, kFxDrive | kFxRadio);
        shape(kDrums, 1, kit_r, n, false, &kit, kFxDrive | kFxRadio);
        strip_sound(kDrums, kit_l, n, kit_r, kFxLofi);
        shape(kDrums, 0, kit_l, n, false, &kit, kFxComp);
        shape(kDrums, 1, kit_r, n, false, &kit, kFxComp);
        if (chop_choice(strip_now(kDrums, kHache)) != 0 || chopping(kDrums)) {   // HACHE: the same cut on both sides (after COMPRESSE, as the tracks')
            float cut[kRenderFrames];
            for (uint32_t i = 0; i < n; i++) cut[i] = 1.0f;
            track_time(kDrums, cut, n, false, false);
            enaga_multiply(kit_l, cut, int(n));
            enaga_multiply(kit_r, cut, int(n));
        }
        punch(kit_l, kit_r, n);
        float mid[kRenderFrames];
        for (uint32_t i = 0; i < n; i++) mid[i] = 0.5f * (kit_l[i] + kit_r[i]);
        if (ducking) follow_kick(mid, from, n);
        enaga_add(left + from, kit_l, int(n));
        enaga_add(right + from, kit_r, int(n));
        widen(kDrums, mid, n, 1.0f, 1.0f, left + from, right + from);
    }
    prof_[kDrums] = prof_[kDrums] + (cycles() - drums_from);
}

int Groove::ring_midi(int v, int over) const {
    const uint32_t notes = comb_scale();
    int d = v * 60 / kSoundMax;
    while (d > 0 && !(notes >> (d % 12) & 1u)) d--;
    for (int way = over < 0 ? -1 : 1; over != 0; over -= way) {   // (the kit's: from note to note, 5 octaves at most)
        int to = d + way;
        while (to > 0 && to < 60 && !(notes >> (to % 12) & 1u)) to += way;
        if (to < 0 || to > 60) break;
        d = to;
    }
    return 36 + master_value(kMasterKey) + d;
}

// A drum's ANNEAU (SYNTHESE, MOUVEMENT): its sound multiplied by a note (NOTE ANNEAU, the GAMME's), from a touch of bell to
// a robot's. Under 90 Hz it stays as it is; the two parts keep the same energy together. 24 kHz. Nothing done at 0.
void Groove::ring(int s, float *mono, uint32_t n) {
    Ring &r = ring_[s];
    keep_moves(s);
    const int own = r.moves[2] != kNoMovement ? r.moves[2] : strip_val_[strip_lane(kDrums, kDrumRing) + s * 2], sum = own + kit_moves_[2];
    const int amount = sum < 0 ? 0 : sum > kSoundMax ? kSoundMax : sum;   // (the kit's over it)
    if (amount == 0 && !r.on) return;
    const int note = r.moves[3] != kNoMovement ? r.moves[3] : strip_val_[strip_lane(kDrums, kDrumRing) + s * 2 + 1], over = kit_moves_[3];
    const float dry = r.dry, wet = r.wet;
    if (amount != r.amount || note != r.note || over != r.over || --r.wait < 0) ring_set(r, amount, note, over, mono[0]);
    const float inv = 1.0f / float(n), set[6] = {dry, (r.dry - dry) * inv, wet, (r.wet - wet) * inv, r.inc, 0.0233f};
    easydaw_ring_mod(mono, n, &r.low, &r.phase, set);   // (loops.ti.c)
    r.on = amount != 0;
}
// (worked out when it changes, and now and then: the song's GAMME may have moved)
EASYDAW_STEP_CODE void Groove::ring_set(Ring &r, int amount, int note, int over, float first) {
    if (!r.on) r.phase = 0.25f, r.low = first;
    r.amount = int8_t(amount), r.note = int8_t(note), r.over = int8_t(over), r.wait = 200;
    r.dry = 1.0f - float(amount) * (1.0f / float(kSoundMax));
    r.wet = enaga::dsp::sqrt(2.0f * (1.0f - r.dry * r.dry));
    r.inc = 440.0f / 24000.0f * enaga::dsp::exp2(float(ring_midi(note, over) - 69) * (1.0f / 12.0f));
}

// The steps' FLANGER and ANNEAU under the drum playing, kept at its hit: the pattern's tables are read again only for a hit
// the playhead has left (they were 30 lines of the cache, every block).
void Groove::keep_moves(int s) {
    Ring &r = ring_[s];
    const int step = played_step_[kDrums][s];
    if (step == r.step && step != col_head_) return;
    r.step = int16_t(step);
    const int k[4] = {kDrumFlange + s * 2, kDrumFlange + s * 2 + 1, kDrumRing + s * 2, kDrumRing + s * 2 + 1};
    for (int i = 0; i < 4; i++) r.moves[i] = int8_t(special_ && step >= 0 ? special(kDrums, strip_auto(strip_lane(kDrums, k[i])), step) : strip_movement(kDrums, k[i], step));
}

// A drum's FLANGER (pad held, D SALE): its sound fed back after 0.3 to 10 ms (TEMPS FLANG), the more the closer to
// ringing (left: fed back upside down, hollow); time and feedback glide, so turning it sweeps like a flanger. Off at 0 (nothing done once it has died out).
void Groove::flanger(int s, float *mono, uint32_t n, bool half) {
    const Ring &r = ring_[s];                          // (keep_moves: just read by ring())
    const int lane = strip_lane(kDrums, kDrumFlange) + s * 2;
    int feed = (r.moves[0] != kNoMovement ? r.moves[0] : strip_val_[lane]) + kit_moves_[0];   // (the kit's over them)
    int time = (r.moves[1] != kNoMovement ? r.moves[1] : strip_val_[lane + 1]) + kit_moves_[1];
    feed = feed < -kSoundMax ? -kSoundMax : feed > kSoundMax ? kSoundMax : feed, time = time < 0 ? 0 : time > kSoundMax ? kSoundMax : time;
    flange(s, float(feed) * (0.93f / float(kSoundMax)),
           (16.0f + float(time) * (464.0f / float(kSoundMax))) * (half ? 0.5f : 1.0f), mono, n);
}

// The feedback itself (i: a drum, or kSoundCount + a free track's slot). i2, right: a second side fed back the same
// (the drums' kit: its right, its own memory), in the same loop: where to read is worked out once for both.
void Groove::flange(int i, float feed, float time, float *mono, uint32_t n, int i2, float *right) {
    Flange &f = flange_[i];
    if (feed == 0.0f && f.feed < 0.001f && f.feed > -0.001f) {
        f.feed = 0.0f, f.time = time;
        if (right) flange_[i2] = f;
        return;
    }
    if (f.time == 0.0f) f.time = time;
    const float df = (feed - f.feed) / float(n), dt = (time - f.time) * 0.3f / float(n);
    float st[2] = {f.feed, f.time};
    uint32_t at = f.at;
    easydaw_flange(mono, right, n, flange_buf_[i], right ? flange_buf_[i2] : nullptr, &at, st, df, dt);   // (loops.ti.c)
    f.feed = st[0], f.time = st[1], f.at = at;
    if (right) flange_[i2] = f;
}

// CRUNCH (every track, a drum's own): a guitar's fuzz pedal (simon), at the same level. Under 130 Hz the sound stays clean and in
// phase; the rest is pushed as hard on a soft sound as on a loud one, lopsided, behind a dark speaker, a little of it always clean.
// worn 0 to 1 (ABIME): a tired battery, the notes choke as they die. half: at 24 kHz.
void Groove::crunch(float *x, uint32_t n, float c, float worn, FuzzState &s, bool half) {   // (n > 0)
    if (c != s.set) s.set = c, s.push = 0.7f * enaga::dsp::exp2(1.2f * c + 5.0f * c * c), s.rest = 0.45f * c / (1.0f + 0.45f * c);
    float lows[kRenderFrames];
    const float before = easydaw_fuzz_split(x, lows, n, &s.low, half ? 0.0335f : 0.0169f);   // (loops.ti.c)
    const float down = (half ? 0.04f : 0.02f) * float(n) * (1.0f / 64.0f), one = 1.0f / float(n);
    s.in += (before * one - s.in) * (before * one > s.in ? 0.5f : down);
    const float rms = enaga::dsp::sqrt(s.in) + 1e-5f, heard = rms > 0.004f ? rms : 0.004f;   // (what is nearly silent isn't dug out)
    const float lean = 0.45f * c, floor = (0.02f + 0.3f * worn) * c * rms + 1e-9f;
    const float mix = c < 0.25f ? 4.0f * c : 1.0f;     // (coming in over the first quarter, then harder)
    float level = s.out > 1e-9f ? 0.85f * mix * rms * enaga::dsp::rsqrt(s.out) : 0.85f * mix * rms * 2.0f;
    level = level < 4.0f * rms ? level : 4.0f * rms;
    const float clean = 1.0f - 0.85f * mix;
    if (s.clean < 0.0f) s.level = 0.0f, s.clean = 1.0f;   // (its first block: from the sound as it was)
    const float set[12] = {half ? 0.9f - 0.3f * c : 0.69f - 0.32f * c, half ? 0.95f - 0.22f * c : 0.79f - 0.31f * c, half ? 0.0065f : 0.0033f,
                           s.push / heard, lean, s.rest, floor, 1.0f / floor,
                           s.level, (level - s.level) * one, s.clean, (clean - s.clean) * one};
    const float after = easydaw_fuzz(x, lows, n, &s.pre, set) * one;   // (loops.ti.c)
    s.out += (after - s.out) * (after > s.out ? 0.5f : down);
    s.level = level, s.clean = clean;
    if (!(s.lp2 - s.lp2 == 0.0f) || !(s.out - s.out == 0.0f)) s = FuzzState();
}

// The analog FILTRE's block when its cutoff jumps far (ENV FILTRE's note, up to 4 octaves in a block): g and a glided
// straight, each on its own, no longer went together half way and the filter ran away (a burst of noise at full level).
// So in 4 or 8 pieces, the cutoff by octaves, a worked out at each end. An ordinary move never comes here.
static __attribute__((noinline)) void filter_jump(float *mono, float *right, uint32_t n, float *st, float *glide, float g, float a,
                                                  float k, float drive, float sat) {
    const float jump = g / glide[0];
    const uint32_t cuts = jump < 4.0f && jump > 0.25f ? 4u : 8u, len = n / cuts;
    const float ratio = enaga::dsp::exp2(enaga::dsp::log2(jump) / float(cuts));
    for (uint32_t c = 0; c < cuts; c++) {
        const bool last = c + 1 == cuts;
        const uint32_t at = c * len, some = last ? n - at : len;
        if (some == 0) continue;                       // (a block cut short by a step: fewer frames than pieces)
        const float to = last ? g : glide[0] * ratio, kt = last ? k : glide[2] + glide[10] * float(some);
        const float at_to = last ? a : 1.0f / (1.0f + to * (to + kt)), one = 1.0f / float(some);
        glide[8] = (to - glide[0]) * one, glide[9] = (at_to - glide[1]) * one;
        if (right) easydaw_filter_stereo(mono + at, right + at, some, st, glide, drive, sat);   // (loops.ti.c: TI's cl6x)
        else easydaw_filter_mono(mono + at, some, st, glide, drive, sat);
        for (int q = 0; q < 8; q++) glide[q] += glide[8 + q] * float(some);
    }
}

// BALAYE: 15 ms in its middle (a tick), 0.25 s at either end (simon: a bass attacks, it is no pad).
EASYDAW_SMALL_CODE float Groove::sweep_seconds(int sweep) {
    return 0.015f * enaga::dsp::exp2(4.06f / float(kSoundMax) * float(sweep < 0 ? -sweep : sweep));
}

// WAH (the bass's, PISTE C1): a singing filter (low-pass + its band) that each note opens high and sweeps down (BALAYE: how long),
// after the instrument, so every bass has it (the 8 BITS too: they have no filter of their own).
EASYDAW_SMALL_CODE void Groove::bass_wah(int track, float *mono, uint32_t n, bool half) {
    const int m = melodic_slot(track);
    if (m < 0) return;
    StripState &s = strip_state_[track];
    const float rate = float(ENAGA_SAMPLE_RATE) * (half ? 0.5f : 1.0f), quick = eased(0.35f, half ? 2 * n : n);
    // WAH from its middle (simon): right, each note starts it high and it comes down; left, low and it comes up. BALAYE: the longer the
    // further from its middle; to the left the other way round, from where it rests out to there.
    const float to = amount(track, 0, kFx2, played_step_[track][0]), was = s.wah;
    s.wah += (to - s.wah) * quick;
    if ((to == 0.0f && s.wah < 0.002f && s.wah > -0.002f) || s.wah * was < 0.0f) s.wah = 0.0f;   // (from a side to the other: through nothing)
    s.wah_open += ((s.wah < 0.0f ? -s.wah : s.wah) - s.wah_open) * eased(0.1f, half ? 2 * n : n);   // (the bass's own filter: slower, its steps unheard)
    // Each note opens it in about 5 ms, not at once: 3.6 octaves in one sample on a filter that sings was a click,
    // loudest on a note glided to, its sound going on under it (simon).
    if (note_starts_[m] != s.wah_seen) s.wah_seen = note_starts_[m], s.wah_rising = true;
    if (s.wah_rising) {
        s.wah_env += (1.0f - s.wah_env) * eased(0.45f, half ? 2 * n : n);
        if (s.wah_env > 0.97f) s.wah_env = 1.0f, s.wah_rising = false;
    }
    const int sweep = unfold(chip(track) ? 64 : sound_now(track, 3));
    if (s.wah != 0.0f || was != 0.0f) {
        s.wah_way += ((sweep < 0 ? -1.0f : 1.0f) - s.wah_way) * quick;
        const float away = 0.5f - 0.5f * s.wah_way + s.wah_way * s.wah_env;
        const bool up = s.wah > 0.0f || (s.wah == 0.0f && was > 0.0f);
        const float hz = up ? 300.0f * enaga::dsp::exp2(3.6f * away) : 1400.0f * enaga::dsp::exp2(-3.4f * away);   // 300 Hz to 3.6 kHz; 1.4 kHz to 130 Hz
        const float g = enaga::dsp::tan_pi(hz / rate), from = s.wah_g > 0.0f ? s.wah_g : g;
        if (s.wah_g == 0.0f && n > 0) s.w2 = mono[0];   // (starting afresh: from where the sound is, not from 0)
        float w[2] = {s.w1, s.w2};
        easydaw_wah(mono, n, w, from, g, was < 0.0f ? -was : was, s.wah < 0.0f ? -s.wah : s.wah);   // (loops.ti.c: cutoff and mix glide across the block)
        s.w1 = w[0], s.w2 = w[1], s.wah_g = g;
    }
    if (s.wah == 0.0f) s.w1 = s.w2 = s.wah_g = 0.0f, s.wah_way = sweep < 0 ? -1.0f : 1.0f;   // (nothing heard: it starts afresh)
    if (!s.wah_rising) {
        s.wah_env *= enaga::dsp::exp2(-1.4427f * float(n) / (sweep_seconds(sweep) * rate));
    }
}

// PISTE: LOFI, FLANGER, then the analog FILTRE: FILTRE its frequency (30 Hz to 11 kHz, then open), TYPE FILTRE low-pass, band-pass or
// high-pass, RESO FILTRE its peak; warm (driven, its band state saturating); gliding to the settings at each block.
// The same on every track (PISTE is the same everywhere, simon). right: the drums' kit, its right side, through the same
// settings in the same loops (its own memories in strip_state_[kTrackCount]): the work that is the same for both done once.
void Groove::strip_sound(int track, float *mono, uint32_t n, float *right, int parts, bool half) {
    if (track < 0 || track >= kTrackCount || n == 0) return;
    const float rate = float(ENAGA_SAMPLE_RATE) * (half ? 0.5f : 1.0f);   // (half: at 24 kHz, every time and frequency the same)
    const float quick = eased(0.35f, half ? 2 * n : n);   // (the settings' glide)
    const int si = track;
    const int m = melodic_slot(track);
    StripState &s = strip_state_[si];
    StripState &r = strip_state_[kTrackCount];          // (the right's memories: used only when right is given)
    const uint32_t starts = m >= 0 ? note_starts_[m] : track_hits_[track];   // (ENV FILTRE: each note)
    // CRUNCH (D4): the fuzz, as a drum's own.
    const int cr = parts & kFxCrunch ? strip_now(track, kCrunch) : 0;
    int16_t &cr_was = track_crushed_[si];
    if ((parts & kFxCrunch) && (cr > 0 || cr_was > 0)) {
        const bool turning = (cr > 0) != (cr_was > 0);  // (turned on or off: faded over a block; off, one block more as it was)
        float dry[2][kRenderFrames];
        if (turning) { copy_sound(dry[0], mono, n); if (right) copy_sound(dry[1], right, n); }
        const float c = float(cr > 0 ? cr : cr_was) * (1.0f / float(kSoundMax));
        crunch(mono, n, c, 0.0f, track_fuzz_[si], half);
        if (right) crunch(right, n, c, 0.0f, track_fuzz_[kTrackCount], half);
        if (turning) { cross_in(mono, dry[0], n, cr > 0); if (right) cross_in(right, dry[1], n, cr > 0); }
        cr_was = int16_t(cr);
    }
    // LOFI (PISTE, D SALE): through Enaga's tape, wobbling, duller, a little hiss; mixed in as it glides. All the tape at
    // half way; past it, RADIO comes in too (SON's shape: the lows and highs cut away), simon.
    // (just before COMPRESSE, never filtered again: simon, a fine grain kept as it is)
    if (parts & kFxLofi) {
    const int lofi_v = strip_now(track, kLofi);
    const float lofi = lofi_v >= 64 ? 1.0f : float(lofi_v) * (1.0f / 64.0f), was = s.lofi;
    s.lofi += (lofi - s.lofi) * eased(0.12f, half ? 2 * n : n);             // (slowly: the tape's settings move by blocks)
    if (lofi == 0.0f && s.lofi < 0.002f) s.lofi = 0.0f;
    if (s.lofi > 0.0f || was > 0.0f) {
        // At half rate (simon: a lo-fi tape needs no 48 kHz): pairs averaged in, linear interpolation out, as HalfReverb.
        // The tape is stereo: a mono track through its left alone (play_tape), the
        // drums' kit left and right through one tape (its wobble the same on both, as it was; its hiss now apart).
        float half[kRenderFrames / 2], tape[kRenderFrames / 2], half_r[kRenderFrames / 2], tape_r[kRenderFrames / 2];
        const float a = s.lofi > lofi ? s.lofi : lofi;
        const uint32_t h = n / 2;
        easydaw_halve(half, mono, h);
        if (right) easydaw_halve(half_r, right, h);
        // (the tracks made at 24 kHz hold little above 10 kHz: their tape duller still, simon heard it hardly there)
        const bool made_half = track == kDrums || is_voice(track) || kind(track) == kBass || (kind(track) == kPiano && instrument_[track] == kPianoRhodes);
        if (a != s.lofi_set) {                         // (once it has glided there: not worked out again each block)
            s.lofi_set = a;
            lofi_[si].set(1.5f * a, 0.25f + 0.75f * a, 0.15f + 0.5f * a, made_half ? 6000.0f - 4600.0f * a : 9000.0f - 6000.0f * a, -84.0f + 18.0f * a);   // (hiss -66 dB at most, was -42: on a held flute it was all one heard, simon)
        }
        play_tape(*lofi_[si].state(), half, right ? half_r : nullptr, tape, tape_r, h);
        const float step = (s.lofi - was) / float(n);
        for (int side = 0; side < (right ? 2 : 1); side++)   // (a frame, then half way to the next: loops.ti.c)
            easydaw_lofi_mix(side ? right : mono, side ? tape_r : tape, h, side ? &r.lofi_was : &s.lofi_was, was, step);
    }
    }
    if (parts & kFxMove) {
    // FLANGER: one knob; up, the feedback stronger and the delay shorter (10 ms to 0.3), so turning it sweeps.
    // To the left the same, fed back upside down: its peaks where the other's hollows are (simon, 25 Dec).
    const int fl = strip_now(track, kFlanger), much = fl < 0 ? -fl : fl;
    flange(kSoundCount + si, float(fl) * (0.9f / float(kSoundMax)), (480.0f - float(much) * (464.0f / float(kSoundMax))) * (half ? 0.5f : 1.0f), mono, n,
           int(kSoundCount) + int(kTrackCount), right);
    if (kind(track) == kBass) bass_wah(track, mono, n, half);
    }
    if (!(parts & kFxFilter)) return;
    int type = filter_family(strip_now(track, kLowCut));
    s.steep += ((filter_steep(strip_now(track, kLowCut)) ? 1.0f : 0.0f) - s.steep) * quick;
    if (s.steep < 0.002f) s.steep = 0.0f;
    float freq_to = m >= 0 ? float(value(track, 0, kFilter, played_step_[track][0])) * 0.01f   // (TRK 2-4: their FILTRE, 0-100)
                                 : float(strip_now(track, kFreq)) * (1.0f / float(kSoundMax));
    float reso_to = float(strip_now(track, kLowReso)) * (1.0f / 127.0f);
    if (sweep_) {                                      // (over the middle faster than it fades: this side let go first, then the other)
        const int side = s.wh > 0.5f ? 2 : 0;
        if (s.on > 0.0f) { if (type != side) type = side, freq_to = side ? 0.0f : 1.0f, reso_to = 0.0f; }
        else {                                         // (nothing of it heard yet: at once where it is asked for)
            s.freq = freq_to, s.reso = reso_to, s.steep = filter_steep(strip_now(track, kLowCut)) ? 1.0f : 0.0f;
            s.wl = type == 0 ? 1.0f : 0.0f, s.wb = type == 1 ? 1.0f : 0.0f, s.wh = type == 2 ? 1.0f : 0.0f;
        }
    }
    s.freq += (freq_to - s.freq) * quick;
    s.reso += (reso_to - s.reso) * quick;
    s.wl += ((type == 0 ? 1.0f : 0.0f) - s.wl) * quick;
    s.wb += ((type == 1 ? 1.0f : 0.0f) - s.wb) * quick;
    s.wh += ((type == 2 ? 1.0f : 0.0f) - s.wh) * quick;
    // ENV FILTRE: each note moves the filter, up to 4 octaves up (or down), then it comes back in about a third of a second.
    // Each note: up in about 4 ms (a few blocks), not at once: a 4-octave jump on a singing band-pass clicked.
    if (starts != s.seen) s.seen = starts, s.rising = true;
    if (s.rising) {
        s.env += (1.0f - s.env) * eased(0.45f, half ? 2 * n : n);
        if (s.env > 0.97f) s.env = 1.0f, s.rising = false;
    }
    const float env_oct = float(strip_now(track, kFilterEnv)) * (4.0f / 64.0f) * s.env;
    if (!s.rising) s.env *= enaga::dsp::exp2(-float(n) * (1.0f / (0.12f * rate)));
    // Wide open as a low-pass without its peak and no envelope: nothing to do (as the instrument was).
    // Coming in or going out, it fades over a block (its drive made it louder at once: a click on the pads, simon).
    const bool wide = type == 0 ? s.freq > 0.985f && s.wl > 0.99f : sweep_ && type == 2 && s.freq < 0.015f && s.wh > 0.99f;
    const bool open = wide && s.reso < 0.01f && strip_now(track, kFilterEnv) == 0;   // (LP24 too: its second stage fades with it)
    const float on_was = s.on;
    float on = on_was + ((open ? 0.0f : 1.0f) - on_was) * eased(0.25f, half ? 2 * n : n);   // (over a few blocks)
    on = open && on < 0.002f ? 0.0f : !open && on > 0.998f ? 1.0f : on;
    if (open && on_was == 0.0f) {
        s.s1 = s.s2 = s.s3 = s.s4 = 0.0f; s.g_was = -1.0f;
        if (right) r.s1 = r.s2 = r.s3 = r.s4 = 0.0f;
        return;
    }
    s.on = on;
    // The filter follows the note a little (half: an octave higher, half an octave more open), from middle C.
    const float follow = m >= 0 && note_hz_[m] > 20.0f ? 0.5f * enaga::dsp::log2(note_hz_[m] * (1.0f / 261.6f)) : 0.0f;
    // 30 Hz .. 11 kHz (simon: from 60 up it did nothing on the tracks made at 24 kHz, nothing above 12 kHz to take
    // away; the whole course now heard on every track, all the way open past it)
    float hz = 30.0f * enaga::dsp::exp2(s.freq * 8.5f + follow + env_oct);
    hz = hz > 20.0f ? hz : 20.0f;
    const float g = enaga::dsp::tan_pi((hz < 18000.0f && hz < 0.46f * rate ? hz : (half ? 0.46f * rate : 18000.0f)) / rate);   // (18 kHz at 48, 11 at 24)
    // RESO FILTRE (simon): 0-100 the usual peak, the damping by octaves (100: Q 10); past 100 it saturates (pushed in
    // harder) and the damping goes below 0: it sings on its own (self-oscillating), held by the band state's
    // saturation, at about the same level whatever the cutoff (the top's pull scaled by 1/g). The input pushed the same
    // whatever the peak below 100 (pushed harder with it, the peak only squashed). Never louder: past 100 the output
    // is rounded off at 0.7, as a loud peak at 100.
    const float over = s.reso > (100.0f / 127.0f) ? (s.reso - 100.0f / 127.0f) * (127.0f / 27.0f) : 0.0f;   // 0 .. 1 past 100
    const float usual = s.reso < (100.0f / 127.0f) ? s.reso : 100.0f / 127.0f;
    const float top = -0.0026f / (g > 0.0052f ? g : 0.0052f);                   // (at most -0.5)
    const float k = 2.0f * enaga::dsp::exp2(-5.6f * usual) * (1.0f - over) + top * over;
    const float a = 1.0f / (1.0f + g * (g + k));
    // Warmth (simon: it lacked some): pushed harder into its input (2 instead of 1.2, the same level back out: only the
    // loud parts round off, as an analog filter's), and the lows the peak takes away given back to the low-pass.
    const float drive = 2.0f * (1.0f + 2.0f * over), back = 1.0f / (2.0f * (1.0f + 0.6f * usual) * (1.0f + 0.5f * over));
    const float sat = 0.03f - 0.026f * over;                                    // (the band state rounds off less: it can ring)
    const float wl = s.wl * (1.0f + 0.6f * usual), wb = s.wb * k, wh = s.wh;    // (the band-pass at 1 on its centre)
    // Everything glides from the last block's values to these across the block (the envelope and the knobs move by
    // blocks: a step in the cutoff, the peak or the mix of a singing filter is a click).
    const bool fresh = s.g_was < 0.0f;
    float gi = fresh ? g : s.g_was, ai = fresh ? a : s.a_was, ki = fresh ? k : s.k_was, bi = fresh ? back : s.back_was;
    float li = fresh ? wl : s.wl_was, pi = fresh ? wb : s.wb_was, hi = fresh ? wh : s.wh_was, oi = on_was;
    const float inv = 1.0f / float(n);
    const float dg = (g - gi) * inv, da = (a - ai) * inv, dk = (k - ki) * inv, db = (back - bi) * inv;
    const float dl = (wl - li) * inv, dp = (wb - pi) * inv, dh = (wh - hi) * inv, don = (on - oi) * inv;
    const float h0 = hi;                                               // (the 24 dB stage glides the same)
    s.g_was = g, s.a_was = a, s.k_was = k, s.back_was = back, s.wl_was = wl, s.wb_was = wb, s.wh_was = wh;
    float glide[16] = {gi, ai, ki, bi, li, pi, hi, oi, dg, da, dk, db, dl, dp, dh, don};
    float s1, s2;
    if (g > 1.5f * gi || gi > 1.5f * g) {              // (a far jump of the cutoff: in short pieces, filter_jump)
        float st[4] = {s.s1, s.s2, r.s1, r.s2};
        filter_jump(mono, right, n, st, glide, g, a, k, drive, sat);
        s1 = st[0], s2 = st[1];
        if (right) r.s1 = st[2], r.s2 = st[3];
    } else if (right) {                                // both sides in one loop: the glides once, two filters side by side
        float st[4] = {s.s1, s.s2, r.s1, r.s2};
        easydaw_filter_stereo(mono, right, n, st, glide, drive, sat);   // (loops.ti.c: TI's cl6x)
        s1 = st[0], s2 = st[1];
        r.s1 = st[2], r.s2 = st[3];
    } else {
        float st[2] = {s.s1, s.s2};
        easydaw_filter_mono(mono, n, st, glide, drive, sat);
        s1 = st[0], s2 = st[1];
    }
    if (right && !(r.s1 - r.s1 == 0.0f && r.s2 - r.s2 == 0.0f)) r.s1 = r.s2 = r.s3 = r.s4 = 0.0f;   // (the safety: never stuck)
    s.s1 = s1, s.s2 = s2;
    if (!(s1 - s1 == 0.0f && s2 - s2 == 0.0f)) s.s1 = s.s2 = s.s3 = s.s4 = 0.0f, s.g_was = -1.0f;   // (the safety: never stuck)
    if (over > 0.0f)                                                            // past 100: never louder than 0.7
        for (int side = 0; side < (right ? 2 : 1); side++) easydaw_round_off(side ? right : mono, n, over);
    // 24 dB (LP24 HP24): a second stage, same kind, no peak of its own, mixed in as it glides.
    if (s.steep > 0.0f) {
        const float k2 = 1.414f, a2 = 1.0f / (1.0f + g * (g + k2)), wb2 = s.wb * k2, dst = (s.steep * on - s.steep_was * on_was) * inv;
        const float st = s.steep_was * on_was, b2 = s.wb2_was;   // (st: with the filter's own fade, on)
        const float l2_to = wl / (1.0f + 0.6f * usual), l2 = fresh ? l2_to : s.l2_was;   // (the lows given back once, by the first; from where the last block left them: RESO turned was a step)
        const float glide2[8] = {st, l2, b2, h0, dst, (l2_to - l2) * inv, (wb2 - b2) * inv, (wh - h0) * inv};
        s.steep_was = s.steep, s.wb2_was = wb2, s.l2_was = l2_to;
        if (right) {
            float t[4] = {s.s3, s.s4, r.s3, r.s4};
            easydaw_filter2_stereo(mono, right, n, t, g, a2, k2, glide2);   // (loops.ti.c)
            s.s3 = t[0], s.s4 = t[1], r.s3 = t[2], r.s4 = t[3];
        } else {
            float t[2] = {s.s3, s.s4};
            easydaw_filter2_mono(mono, n, t, g, a2, k2, glide2);
            s.s3 = t[0], s.s4 = t[1];
        }
    } else {
        s.s3 = s.s4 = 0.0f, s.steep_was = 0.0f, s.wb2_was = s.wb * 1.414f, s.l2_was = s.wl;
        if (right) r.s3 = r.s4 = 0.0f;
    }
}

// A mono track's effects, in their order (simon, proposition 3): the strong grain first (CRUNCH, ECRASE) and the
// movement (FLANGER, WAH), which the filter then tames; DISTO and RADIO after it (the filter driven dirty); GRAVE/AIGU
// to correct; the fine grain (LOFI) never filtered again; COMPRESSE; then POMPE and HACHE, heard whole, before the mix.
void Groove::track_fx_early(int t, float *mono, uint32_t n, bool half) {
    if (n == 0) return;                                // (a range that only gave the frame owed: nothing new at 24 kHz)
    strip_sound(t, mono, n, nullptr, kFxCrunch, half);
    shape(t, 0, mono, n, half, nullptr, kFxCrush);
    strip_sound(t, mono, n, nullptr, kFxMove | kFxFilter, half);
}
// (DISTO and what follows at 48 kHz on every track: the highs a distortion makes, above 12 kHz, kept: simon's light)
void Groove::track_fx_late(int t, float *mono, uint32_t n) {   // (then POMPE and the rest: mix_tail)
    shape(t, 0, mono, n, false, nullptr, kFxDrive | kFxRadio);
}

// PISTE's LARGEUR: the sound 11 ms later, added on one side and taken off the other (heard in mono: as it was).
void Groove::widen(int track, const float *mono, uint32_t n, float gl, float gr, float *ol, float *orr) {
    if (track < 0 || track >= kTrackCount) return;
    StripState &s = strip_state_[track];
    int wide = strip_now(track, kWidth);
    if (is_voice(track) && track != kVoice) { const int uni = strip_now(track, kUnison) * 3 / 4; wide = uni > wide ? uni : wide; }   // UNISSON: its copies apart too
    const float w = float(wide) * (0.8f / float(kSoundMax)), tl = gl * w, tr = -gr * w;
    if (tl == 0.0f && tr == 0.0f && s.side_l == 0.0f && s.side_r == 0.0f) {   // off: its memory left alone (the cache)
        s.late_cold = true;
        return;
    }
    bool cold = false;
    if (s.late_cold) {                                  // (turned on: its late copy from silence, not an old sound)
        for (float &x : strip_late_[track]) x = 0.0f;
        cold = true, s.late_cold = false;
    }
    float late[kRenderFrames], first[kRenderFrames];
    if (cold) {                                        // (and coming in: begun at once, it clicked 11 ms later)
        copy_sound(first, mono, n);
        easydaw_ramp(first, n, 0.0f, 1.0f / float(n ? n : 1));
        mono = first;
    }
    enaga_delay_read(&s.late, 528, late, int(n));
    enaga_delay_write_block(&s.late, mono, int(n));
    const float inv = 1.0f / float(n);
    enaga_ramp_stereo_add(late, ol, orr, int(n), &s.side_l, &s.side_r, (tl - s.side_l) * inv, (tr - s.side_r) * inv);
    if (w == 0.0f && s.side_l * s.side_l < 1e-8f) s.side_l = s.side_r = 0.0f;
}

// A free track playing the bass: its voice, with its sends.
void Groove::mix_bass(int track, uint32_t from, uint32_t n) {
    if (melodic_slot(track) < 0 || !bass_[melodic_slot(track)].active()) return;
    const uint32_t began = cycles();
    float mono[kRenderFrames] = {};
    const int m = melodic_slot(track);
    bass_settings(track);
    {                                                  // at 24 kHz (BassVoice), its colour and first effects too, then at 48 (up2)
        float half[kRenderFrames / 2 + 1] = {};
        const bool owed = (bass_owed_ & (1u << m)) != 0;
        const uint32_t made = (n - (owed ? 1u : 0u) + 1) / 2;
        render_bass(track, half, made, n);
        const float soft = tamed(track, n), was = room_was_[m];
        room_was_[m] = soft;
        if (made > 0 && (soft < 1.0f || was < 1.0f)) easydaw_ramp(half, made, was, (soft - was) / float(made));
        post_[m].process(half, made, mod_mix(track), true);
        note_age_[m] = note_age_[m] + n < 0x7fffffffu ? note_age_[m] + n : note_age_[m];
        track_fx_early(track, half, made, true);
        bass_owed_ = up2(half, mono, n, &bass_last_[m], owed) ? bass_owed_ | (1u << m) : bass_owed_ & ~(1u << m);
    }
    track_fx_late(track, mono, n);
    const float send = float(value(track, 0, kEcho, played_step_[track][0])) * (1.0f / float(kEchoMax));
    const float verb = float(value(track, 0, kReverb, played_step_[track][0])) * (1.0f / float(kEchoMax));
    float gl, gr;
    track_gains(track, &gl, &gr);
    const float bl = kBassLevel * gl, br = kBassLevel * gr;
    end_track(track, mono, from, n, {bl, br, send, verb, 0.0f, 0.0f, beat_now_, n, int(kSoundCount) + track});
    prof_[track] = prof_[track] + (cycles() - began);
}

// The colour settings of a free track (the 8 new ones, each 0-1), as its engine takes them: the bass COULEUR BRILLANCE (the
// tilt) and DETUNE (the chorus); the piano TON (darker), DETUNE, SUB and OCTAVE; the pad and the rest BRILLANT and
// PARTIELS (brighter), DETUNE, SUB (mix_keys), RESONANCE (the peak), VIBRATO, HARMONIQUES (a harder wave) and OCTAVE.
// (Out of line: read a dozen times a track and a block; inlined, each copy was half a kilobyte of the cache.)
__attribute__((noinline)) float Groove::mod_now(int track, int i) const {
    return float(synth_now(track, 0, kSoundSettings + i)) * (1.0f / float(kSoundMax));
}

// The settings made in the synthesis itself that brought power with their sound (RESONANCE on ACIDE: 17 dB, simon: "it
// burns the ears and the effects behind"): how much softer the track comes out of it at 32, 64, 96 and 127, in half
// decibels, straight lines between. Measured on every setting of every instrument, a low note, a high one and a chord
// (K-weighted, 400 ms): about a tenth of the rise and 1 dB left. A plain gain, no compressor: nothing pumps, the sound
// itself untouched. (The colours after it, BRILLANT, DURETE, VOYELLE..., are held by ToneMods.) Reached in a few blocks.
struct Tamed { uint8_t kind, model, slot, by[4]; };
static constexpr Tamed kTamed[] = {
    // kind, instrument, SYNTHESE slot
    {kBass, 0, 4, {1, 3, 4, 5}},    // BASSE BRILLANT (its peaks)
    {kBass, 0, 5, {1, 4, 7, 9}},    // BASSE SUB
    {kBass, 0, 9, {1, 2, 3, 5}},    // BASSE FORME
    {kBass, 1, 9, {1, 2, 3, 7}},    // ACIDE FORME
    {kBass, 1, 11, {1, 15, 27, 27}},    // ACIDE RESONANCE
    {kBass, 3, 0, {3, 2, 2, 2}},    // PINCEE SYNC
    {kBass, 3, 9, {0, 3, 6, 8}},    // PINCEE FORME
    {kBass, 4, 11, {4, 7, 10, 13}},    // CONTREBAS RESONANCE
    {kBass, 5, 0, {4, 4, 4, 4}},    // TUBA SYNC
    {kBass, 5, 9, {0, 2, 8, 10}},    // TUBA FORME
    {kBass, 6, 4, {3, 7, 2, 6}},    // 8B BASSE FORME
    {kBass, 6, 6, {0, 0, 8, 8}},    // 8B BASSE BITS
    {kPiano, 0, 10, {0, 0, 1, 3}},    // PIANO SUB
    {kPiano, 6, 10, {0, 0, 2, 3}},    // GUITARE SUB
    {kPad, kPadChoir, 6, {0, 0, 1, 3}},    // CHOEUR SUB
    {kPad, kPadChoir, 9, {0, 1, 4, 6}},    // CHOEUR DURETE
    {kPad, kPadChip, 6, {0, 0, 4, 4}},    // 8B NAPPE BITS
    {kPad, kPadChip, 12, {0, 0, 0, 5}},    // 8B NAPPE RESONANCE
};
EASYDAW_SMALL_CODE float Groove::tamed(int track, uint32_t n) {
    const int m = melodic_slot(track), k = kind(track), model = instrument_[track];
    float less = 0.0f;
    for (const Tamed &t : kTamed) {
        if (t.kind != k || t.model != model) continue;
        const float at = float(synth_now(track, 0, t.slot)) * (4.0f / float(kSoundMax));
        const int i = at >= 3.0f ? 3 : int(at);
        const float a = i > 0 ? float(t.by[i - 1]) : 0.0f;
        less += a + (float(t.by[i]) - a) * (at - float(i));
    }
    float &now = tamed_[m];
    now += (less - now) * eased(0.4f, n);
    if (now - less < 0.05f && now - less > -0.05f) now = less;
    return now == 0.0f ? 1.0f : enaga::dsp::exp2(now * -0.0830482f);
}

EASYDAW_SMALL_CODE ToneMix Groove::mod_mix(int track) {
    ToneMix x;
    const int k = kind(track);
    if (chip(track)) {                                 // 8 BITS: VIBRATO and OCTAVE only (its other knobs are its own)
        x.vibrato = float(strip_now(track, kBassVibrato)) * (1.0f / float(kSoundMax));
        x.octave = float(strip_now(track, kBassOctave)) * (1.0f / float(kSoundMax));
    } else if (k == kBass) {
        x.tilt = mod_now(track, 0), x.chorus = mod_now(track, 2);
        x.vibrato = float(strip_now(track, kBassVibrato)) * (1.0f / float(kSoundMax));
        x.octave = float(strip_now(track, kBassOctave)) * (1.0f / float(kSoundMax));
    } else if (k == kPiano) {
        x.tilt = -mod_now(track, 2), x.chorus = mod_now(track, 1), x.octave = mod_now(track, 7);   // (6: SUB, mix_keys)
        x.vibrato = float(strip_now(track, kBassVibrato)) * (1.0f / float(kSoundMax));   // (the bass's lane: the piano has its own)
    } else {
        x.tilt = mod_now(track, 0), x.chorus = mod_now(track, 1);
        // (2: SUB, mix_keys; BRUIT was there: simon found it no use on notes)
        x.peak = mod_now(track, 3), x.vibrato = instrument_[track] == 0 ? mod_now(track, 4) : 0.0f,   // (the winds and strings: their own, wider; PARTIELS too is in the notes: mix_keys)
        x.hard = mod_now(track, 5), x.octave = mod_now(track, 7);
        // VOYELLE, EVOLUTION (SOUFFLE, 8: at each note's start); the CHOEUR's VOYELLE moves its own formants (mix_keys)
        x.vowel = instrument_[track] == kPadChoir ? 0.0f : mod_now(track, 9), x.evolve = mod_now(track, 10);
    }
    const int m = melodic_slot(track);
    if (x.vibrato > 0.0f && m >= 0) x.swing = vibrato_in(float(note_age_[m]), k == kPad ? strip_now(track, kVibDelay) : 0, float(ENAGA_SAMPLE_RATE));
    if (kind(track) == kBass) x.octave *= 0.6f;        // (a low note's octave is heard far more than the note itself)
    if (x.octave > 0.0f && m >= 0) x.turn = common_turn(track, m);
    return x;
}

// VIBRATO comes in once the note is there (simon: the attack straight, then it starts gently while the note holds): nothing for
// 0.2 s, up to 1.7 s with RETARD VIB (0-127), then slowly in, over 0.45 s. age: frames since the note started, at rate.
float Groove::vibrato_in(float age, int delay, float rate) {
    const float s = age / rate, x = enaga::dsp::clamp((s - 0.2f - 1.5f / float(kSoundMax) * float(delay)) * (1.0f / 0.45f), 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// OCTAVE +: a time that holds whole waves of every note sounding (the nearest there is, 8 to 20 ms; a low note's own), looked
// for when a note starts.
EASYDAW_STEP_CODE float Groove::common_turn(int track, int m) {
    if (turn_seen_[m] == note_starts_[m] && turn_[m] > 0.0f) return turn_[m];
    turn_seen_[m] = note_starts_[m];
    float hz[kKeyVoices];
    int count = 0;
    if (kind(track) != kBass)
        for (int r = 0; r < kKeyVoices; r++)
            if (keys_live_[m] >> r & 1u) hz[count++] = sub_dt_[m][r] * (2.0f * float(ENAGA_SAMPLE_RATE));
    if (count == 0) hz[count++] = note_hz_[m] > 20.0f ? note_hz_[m] : 110.0f;
    float low = hz[0];
    for (int i = 1; i < count; i++) low = hz[i] < low ? hz[i] : low;
    float best = 1e9f, turn = 1.0f / low;
    for (int k = 1; k < 64; k++) {                     // (whole waves of the lowest)
        const float t = float(k) / low;
        if (t < 0.008f && low > 50.0f) continue;
        if (t > 0.0202f && k > 1) break;
        float off = 0.0f;
        for (int i = 0; i < count; i++) {
            const float w = hz[i] * t, d = w - float(int(w + 0.5f));
            off += d * d;
        }
        if (off < best - 1e-4f) best = off, turn = t;
    }
    return turn_[m] = turn;
}

// The 8 BITS knobs by synthesis slot (chip.hpp): 0 ATTAQUE, 1 RELACHE, 2 TENUE, (3: the pad's and piano's OCTAVE ARP,
// MIDI's), 4 FORME, 5 LARGEUR, 6 BITS, 7 ECHANT, 8 BLIP, 9 ARP CONSOLE, 10 LOGIQUE, 11 RAPPORT, 12 RESONANCE, 13 SUB SALE,
// 14 BALAYAGE. Worked out once a block for the track's voices.
EASYDAW_SMALL_CODE void Groove::chip_settings(int track) {
    const int m = melodic_slot(track);
    if (m < 0) return;
    ChipSet &c = chip_set_[m];
    float v[15];
    for (int k = 0; k < 15; k++) v[k] = float(synth_now(track, 0, k)) * (1.0f / float(kSoundMax));
    const float rate = ChipVoice::kRate / float(ChipVoice::kPiece);   // pieces a second
    const auto keep = [rate](float s) { return enaga::dsp::exp(-1.0f / (s * rate)); };
    const float forme = v[4], logic = v[10];
    const int k0 = kind(track);
    c.wt = forme < 1.0f / 3.0f ? 1.0f - 3.0f * forme : 0.0f;          // FORME: triangle, square, then noise
    c.wn = forme > 2.0f / 3.0f ? 3.0f * forme - 2.0f : 0.0f;
    c.wp = 1.0f - c.wt - c.wn;
    c.width = uint32_t((0.5f - 0.47f * v[5]) * 4294967296.0f);         // LARGEUR: half to 3 %, the triangle a saw
    c.lean = 0.5f - 0.47f * v[5];
    const float clean = (1.0f - v[6]) * (k0 == kBass ? 1.0f - 0.7f * amount(track, 0, kFx1, bass_step_[m]) : 1.0f);   // (the bass's GRAS too)
    c.levels = float(1 + int(254.0f * clean * clean * clean * clean));  // BITS: 8 bits down to 1 (after the low-pass)
    c.steps = float(3 + int(12.0f * clean));                           // (and the volume's 16 steps down to 4)
    c.rate = enaga::dsp::exp2(-5.6f * v[7]);                            // ECHANT: 24 kHz down to 500 Hz
    c.blip = 3.0f * v[8], c.blip_keep = keep(0.012f + 0.05f * v[8]);    // BLIP: up to 3 octaves, falling in 12-60 ms
    c.arp = choice_of(synth_now(track, 0, 9), kConsoleChoices);                 // ARP CONSOLE: octave, major, minor, fifths
    c.attack = 1.0f / ((0.0005f * enaga::dsp::exp2(11.0f * v[0])) * rate);   // ATTAQUE: 0.5 ms to 1 s
    c.release_keep = keep(0.004f * enaga::dsp::exp2(7.0f * v[1]));     // RELACHE
    c.sustain = v[2];                                                   // TENUE
    const int k = kind(track);
    c.decay_keep = keep(k == kPad ? 1.5f : k == kPiano ? 0.3f : 0.35f);   // (down to TENUE: the family's pace)
    c.mixb = 0.5f * (logic < 0.5f ? 2.0f * logic : 1.0f);              // LOGIQUE: the second oscillator in, then
    c.xr = logic > 0.5f ? 2.0f * logic - 1.0f : 0.0f;                  // crossed bit by bit
    float ratio = enaga::dsp::exp2(3.0f * v[11]);                       // RAPPORT: 1 to 8, held a moment on the
    static const float kNear[8] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f};   // musical ones
    for (float n : kNear) if (ratio > 0.96f * n && ratio < 1.04f * n) ratio = n;
    c.ratio = ratio == 1.0f ? 1.003f : ratio;                           // (unison: a hair apart, it beats)
    c.reso = v[12];
    c.sub = 1.2f * v[13];                                               // SUB SALE
    c.sweep = 6.0f * v[14], c.sweep_keep = keep(0.2f);                  // BALAYAGE: down 6 octaves at most (to the note)
    c.filter = v[14] > 0.0f || v[12] > 0.0f;
    c.level = k == kPad ? 0.11f : k == kPiano ? 0.17f : 0.3f;   // (simon: 8B PIANO and NAPPE much softer, their aliasing is bright)
}

//                                             ATT  REL TENUE  -  FORME LARG BITS ECH BLIP ARP LOGI RAPP RESO SUB  BAL
static constexpr int8_t kChipStart[3][15] = {{0, 30, 110, -1, 0, 0, 0, 40, 0, 0, 0, 0, 50, 0, 60},       // 8B BASSE
                                             {0, 45, 0, -1, 50, 60, 0, 6, 0, 0, 0, 0, 70, 0, 85},       // 8B PIANO
                                             {70, 75, 110, -1, 40, 90, 0, 4, 0, 0, 45, 0, 0, 0, 40}};    // 8B NAPPE

int Groove::synth_start(int track, int q) const {
    const int k = kind(track), made = q >= 0 && q == bow_slot(track) ? (k == kBass ? kSoundMax : 64) : q >= 0 && q < kSoundSettings ? kSoundStart[k][q] : 0;
    if (!chip(track) || q < 0 || q >= 15) return made;
    const int v = kChipStart[k == kBass ? 0 : k == kPiano ? 1 : 2][q];
    return v < 0 ? made : v;
}

void Groove::chip_defaults(int track, bool movements) {
    const int k = kind(track);
    if (!chip(track)) return;
    const int8_t *s = kChipStart[k == kBass ? 0 : k == kPiano ? 1 : 2];
    for (int q = 0; q < 15; q++)
        if (s[q] >= 0) {
            set_synth(track, 0, q, s[q]);
            if (movements) clear_synth_movements(track, 0, q);
        }
    chip_settings(track);
}

// The bass's settings, from its step (or as set): before each block, and before a note starts (CLAQUE, FORME: at the pluck).
EASYDAW_SMALL_CODE void Groove::bass_settings(int track) {
    const int m = melodic_slot(track) < 0 ? 0 : melodic_slot(track), at = bass_step_[m];
    BassVoice &bass = bass_[m];
    if (chip(track)) { bass.set_chip(&chip_set_[m]), chip_settings(track); return; }   // 8B BASSE: its own knobs
    // The voice's own filter, 240 Hz as made (FILTRE: the track's analog one, after the bass). BRILLANT opens it, 3.5 octaves at most,
    // and SYNC 2: behind it neither was heard on BASSE (simon). The tuba's follows its breath.
    const float sync = float(synth_now(track, 0, 0)) * (1.0f / float(kSoundMax));
    // WAH opens it too: at 240 Hz it left the WAH, after it, nothing to sing on until it was down (simon: not much happens).
    bass.set_cutoff(kMadeFilter[kBass] + (instrument_[track] == 5 ? 0.0f : 0.7f * mod_now(track, 0) + 0.4f * sync + 0.6f * strip_state_[track].wah_open));
    bass.set_drive(amount(track, 0, kFx1, at));
    bass.set_shape(0.045f * enaga::dsp::exp2(float(son(track, 1) - 5) * 0.6f),     // GLISSE
                   0.16f,                                            // (the voice's own, as made: the WAH is in the track's stage)
                   float(son(track, 2)) * 0.2f);                                    // CLAQUE
    bass.set_stroke(float(son(track, 2)) * 0.1f);                                       // (ARCHET, CONTREBAS)
    bass.set_wah(0.0f);                               // (WAH: in the track's stage now, strip_sound, heard on every bass)
    bass.set_synth(mod_now(track, 1), mod_now(track, 3), mod_now(track, 4),   // SUB ATTAQUE RELACHE
                   mod_now(track, 5), mod_now(track, 6), mod_now(track, 7));  // FORME DISTO RESONANCE
    bass.set_wave(sync,                                // SYNC (SON 1)
                  float(strip_now(track, kBassWidth)) * (1.0f / float(kSoundMax)));                               // LARGEUR ONDE
}

// The bass for n frames, ending a step's note where its length runs out.
// n frames of the voice at 24 kHz, for frames48 of the mix (about twice as many).
// Its gate counts the mix's frames.
void Groove::render_bass(int track, float *mono, uint32_t n, uint32_t frames48) {
    const int m = melodic_slot(track) < 0 ? 0 : melodic_slot(track);
    bend(track, frames48);                                       // (PITCH: bend_now_ for this block)
    BassVoice &bass = bass_[m];
    uint32_t done = 0;
    int32_t &left = bass_gate_left_[m];
    if (left >= 0 && uint32_t(left) < frames48) {
        const uint32_t at = (uint32_t(left) + 1) / 2 < n ? (uint32_t(left) + 1) / 2 : n;
        bass.render_bent(mono, at, bend_now_[track]);
        done = at;
        bass.note_off();
        left = -1;
    } else if (left >= 0) {
        left -= int32_t(frames48);
    }
    bass.render_bent(mono + done, n - done, bend_now_[track]);
}

// The voice's pieces, with its sends (taken from the row played last).
// The voices' UNISSON (KEY: two copies a little late and out of tune, ECART how much) and TREMOLO (the level
// wavering: RYTHME TREMOLO from a slow drift at random, below 1 Hz, to a sine up to 40 Hz). At 24 kHz, m frames.
void Groove::voice_motion(int track, int slot, float *half, uint32_t m) {
    const float inv = 1.0f / float(m);
    const int uni = track == kVoice ? 0 : strip_now(track, kUnison);   // (SPLIT: ACCELERE's place)
    float *st = unison_state_[slot];
    if (uni > 0 || st[0] > 0.0005f) {
        const float gap = float(strip_now(track, kUnisonGap)) * (1.0f / float(kSoundMax));
        const float mix = float(uni) * (1.0f / float(kSoundMax)), base = 100.0f + 160.0f * gap, depth = 24.0f + 136.0f * gap;   // (copies 4 to 40 cents off)
        if (!unison_used_[slot]) st[1] = base, st[2] = depth;
        unison_used_[slot] = true;
        const float steps[3] = {(mix - st[0]) * inv, (base - st[1]) * inv, (depth - st[2]) * inv};
        easydaw_unison(half, m, unison_ring_[slot], kUnisonRing - 1, &unison_at_[slot], st, steps);
    }
    const int trem = strip_now(track, kTremolo);
    if (trem <= 0 && trem_level_[slot] >= 0.9995f) { trem_level_[slot] = 1.0f; return; }
    const float d = float(trem) * (1.0f / float(kSoundMax));
    const float hz = 0.05f * enaga::dsp::exp2(float(strip_now(track, kTremRate)) * (9.64f / float(kSoundMax)));   // 0.05 to 40 Hz
    const float turn = hz * float(m) * (1.0f / 24000.0f);
    if (hz >= 1.0f && trem > 0) {                      // a sine
        trem_turn_[slot] = easydaw_croak(half, m, trem_turn_[slot], hz * (1.0f / 24000.0f), d);
        trem_level_[slot] = 1.0f - d * (0.5f + 0.5f * enaga::dsp::sin_turns(trem_turn_[slot]));
        return;
    }
    trem_clock_[slot] += turn;                         // a drift: a new level at random each turn, glided to
    if (trem_clock_[slot] >= 1.0f) {
        trem_clock_[slot] -= trem_clock_[slot] >= 1.0f ? float(int(trem_clock_[slot])) : 0.0f;
        trem_seed_ = trem_seed_ * 1664525u + 1013904223u;
        trem_goal_[slot] = float(trem_seed_ >> 8) * (1.0f / 16777216.0f);
    }
    const float goal = 1.0f - d * trem_goal_[slot];
    const float k = turn * 3.0f < 1.0f ? turn * 3.0f : 1.0f;
    const float was = trem_level_[slot], now = was + (goal - was) * (k > 0.02f ? k : 0.02f);
    float env[2] = {1.0f, was};
    easydaw_envelope(half, m, env, 1.0f, 0.0f, (now - was) * inv);
    trem_level_[slot] = now;
}

// VIBRATO and RETARD VIB (SPLIT, LOOPER), as set now.
EASYDAW_SMALL_CODE VoiceMoves Groove::voice_moves(int track) const {
    VoiceMoves m;
    const float inv = 1.0f / float(kSoundMax);
    const float vib = track == kVoice2 ? 0.0f : float(strip_now(track, kBassVibrato)) * inv;
    m.vibrato = vib * vib;                               // (a semitone at most)
    if (vib > 0.0f) m.wait = (0.2f + float(strip_now(track, kVibDelay)) * inv * 1.5f) * 24000.0f;   // (as vibrato_in)
    m.any = vib > 0.0f;
    return m;
}

EASYDAW_SMALL_CODE float Groove::hand_place(int track, int slot, uint32_t frames) {
    HandPlayed &h = hand_played_[slot];
    const bool tape = track == kVoice3 && tape_free_;       // (the free tape: its speed is in the hand instead, simon)
    if (track == hand_live_ && !tape) {                    // the hand itself: there by the time its next detent comes
        const float to = hand_value_;
        if (to != h.live || h.gone >= 0.0f) h.live = to, h.left = hand_glide_ * (0.001f * float(ENAGA_SAMPLE_RATE));
        h.now += h.left > float(frames) ? (to - h.now) * float(frames) / h.left : to - h.now;
        h.left = h.left > float(frames) ? h.left - float(frames) : 0.0f;
        h.to = int(to), h.gone = -1.0f;                    // (-1: under the hand)
        return h.now;
    }
    const int v = tape ? 0 : strip_now(track, kScratch);
    if (h.gone < 0.0f) h.from = h.now, h.gone = 0.0f;      // (let go: from where the hand was)
    if (v == 0 && h.to == 0 && h.now == 0.0f) return 0.0f;
    if (moved_now(kColStrip + strip_lane(track, kScratch)) == kNoMovement) h.now = h.from = float(v), h.gone = 1.0f;
    else if (v != h.to) h.from = h.now, h.gone = 0.0f;
    h.to = v;
    if (h.gone < 1.0f) {
        h.gone += float(frames) / step_frames(track, 0);
        h.now = h.gone >= 1.0f ? float(v) : h.from + (float(v) - h.from) * h.gone;
    }
    return h.now;
}

void Groove::mix_voice(int track, uint32_t from, uint32_t n) {
    const uint32_t began = cycles();
    float mono[kRenderFrames];
    float half[kRenderFrames / 2 + 1] = {};
    bool any = false;
    const int live_slot = voice_slot(track);
    // The voices at 24 kHz (SliceVoice), together brought to 48 kHz as the drums are (up2): a frame, then the
    // next half way from it. A range ending between the two owes the second to the next one.
    const uint32_t bit = 1u << live_slot, owed = voice_owed_ & bit ? 1u : 0u, m = (n - owed + 1) / 2;
    const float bent = bend(track, n);                 // PITCH
    VoiceMoves moves = voice_live_[live_slot] ? voice_moves(track) : VoiceMoves();
    moves.hand = hand_place(track, live_slot, n) * (0.012f * float(ENAGA_SAMPLE_RATE));
    moves.any = moves.any || moves.hand != 0.0f;
    if (track != kVoice3 && voice_live_[live_slot]) follow_voices(track, m);
    for (int k = 0; k < kVoicePolyphony; k++) {        // only the voices started and not over yet (as mix_keys)
        if (!(voice_live_[live_slot] & (1u << k))) continue;
        SliceVoice &v = voices_[live_slot][k];
        if (!v.active()) { voice_live_[live_slot] &= uint8_t(~(1u << k)); continue; }
        if (moves.any || v.moved()) v.render_moved(half, m, bent, moves);
        else v.render_bent(half, m, bent);
        any = true;
    }
    // FLOU (the voice's > REVERB place): right after the voice, at 24 kHz, its cloud then through the track's effects
    // (simon: a part of the voice, not a send). Its tail (4 s) keeps the track going once the voices are over.
    const float flou = float(value(track, 0, kReverb, played_step_[track][0])) * (1.0f / float(kEchoMax));
    float &flou_now = voice_blur_amt_[live_slot];
    uint32_t &flou_tail = voice_blur_tail_[live_slot];
    if (any && flou > 0.0f) flou_tail = 4u * uint32_t(ENAGA_SAMPLE_RATE);
    if (!any && flou_tail == 0) {
        voice_owed_ &= ~bit, voice_air_[live_slot] = {};
        if (unison_used_[live_slot]) {                 // (silent: the unison's ring empty for the next notes)
            unison_used_[live_slot] = false;
            for (uint32_t i = 0; i < kUnisonRing; i++) unison_ring_[live_slot][i] = 0.0f;
        }
        return;
    }
    if (m > 0) {
        if (any) voice_motion(track, live_slot, half, m);   // UNISSON, TREMOLO
        const float blur_to = lean_ < 2 ? 1.0f : 0.0f, blur_from = voice_blur_out_[live_slot];   // (the processor near full: left out, faded over a block)
        voice_blur_out_[live_slot] = blur_to;
        if (flou_tail > 0 && (blur_to > 0.0f || blur_from > 0.0f)) {
            float wet[kRenderFrames / 2 + 1];
            const float from = flou_now, step = (flou - from) / float(m);   // (the amount glides across the block)
            float g = from;
            for (uint32_t i = 0; i < m; i++) g += step, wet[i] = half[i] * g;
            const auto blur_voice = [&](float *to) {
                if (chips::second_ok()) chip_blur_[live_slot].process(wet, to, m);
                else voice_blur_[live_slot].process(wet, to, m);
            };
            if (blur_to == 1.0f && blur_from == 1.0f) {
                blur_voice(half);
            } else {
                float blur[kRenderFrames / 2 + 1] = {};
                blur_voice(blur);
                easydaw_ramp(blur, m, blur_from, (blur_to - blur_from) / float(m));
                enaga_add(half, blur, int(m));
            }
            flou_tail = flou_tail > 2 * m ? flou_tail - 2 * m : 0;
        }
        flou_now = flou;
    }
    track_fx_early(track, half, m, true);             // PISTE, as every track's (its order: track_fx), its first part at 24 kHz
    voice_owed_ = airy(voice_air_[live_slot], half, mono, n, owed != 0) ? voice_owed_ | bit : voice_owed_ & ~bit;
    track_fx_late(track, mono, n);
    const float send = float(value(track, 0, kEcho, played_step_[track][0])) * (1.0f / float(kEchoMax));
    float gl, gr;
    track_gains(track, &gl, &gr);
    end_track(track, mono, from, n, {kVoiceLevel * gl, kVoiceLevel * gr, send, 0.0f, 0.0f, 0.0f, beat_now_, n, int(kSoundCount) + track});   // (> REVERB is FLOU on the voices: above)
    prof_[track] = prof_[track] + (cycles() - began);
}

// A stem's frames from `from` (before its start and past its end: silence) side by side: where they are, or copied to `hold`
// over a seam (the pad's loop, the rest, the card's ring come round).
const int16_t *Groove::stem_span(const Stem &s, int32_t from, uint32_t count, int16_t *hold) {
    const uint32_t wide = s.mono ? 1 : 2, split = s.split, length = s.length, ring = s.ring;
    const int16_t *const data = s.data, *const more = s.more;
    int16_t *to = hold;
    for (uint32_t left = count; left > 0;) {
        uint32_t most = left;
        const int16_t *x = nullptr;
        if (from < 0) most = uint32_t(-from);
        else if (uint32_t(from) < split && uint32_t(from) < length) x = data + wide * uint32_t(from), most = (split < length ? split : length) - uint32_t(from);
        else if (uint32_t(from) < length) {
            const uint32_t past = uint32_t(from) - split, at = ring ? past & (ring - 1) : past;
            x = more + wide * at, most = length - uint32_t(from);
            if (ring && ring - at < most) most = ring - at;
        }
        if (x && left == count && most >= count) return x;   // (all in one piece)
        most = most < left ? most : left;
        if (x) __builtin_memcpy(to, x, most * wide * sizeof(int16_t));
        else __builtin_memset(to, 0, most * wide * sizeof(int16_t));
        to += most * wide, from += int32_t(most), left -= most;
    }
    return hold;
}

// The tempo the LOOPER's sounds follow, eased: about 50 ms, and a second for the small wavering of another machine's clock.
void Groove::ease_beat(uint32_t n) {
    const float to = beat_step_, d = to - stem_beat_, far = d < 0.0f ? -d : d;
    const float k = float(n) * (outside_ && far < 0.03f * to ? 1.0f / 48000.0f : 1.0f / 2400.0f);
    if (far < 1e-6f * to || stem_beat_ <= 0.0f || far > 3.0f * to) stem_beat_ = to;
    else stem_beat_ += d * (k < 1.0f ? k : 1.0f);
}

// Every stem that plays, stereo, straight from memory (loops.ti.c): about 3 cycles a frame each, a dozen when it is bent to
// another tempo. The position goes on by the eased tempo, the same sums for all those made at the same one, so they stay
// together to the frame; what the sum loses to the song's beat over minutes (another machine's clock above all) is caught up by
// a speed too little different to be heard.
void Groove::mix_stems(float *left, float *right, uint32_t from, uint32_t n) {
    const uint32_t began = cycles();
    const int t = kVoice3;
    const bool quiet = silent(t) || paused(t);
    float l[kRenderFrames], r[kRenderFrames];
    int16_t hold[2 * (uint32_t(kStemRateMost) * kRenderFrames + 32)];
    bool any = false;
    for (int row = 0; row < kRows; row++) {
        StemPlay &p = stem_play_[row];
        const Stem &stem = stem_[row];
        const uint32_t length = stem.frames > 0 ? stem.length : 0;
        bool here = false;
        for (const StemHead &h : p.head) here = here || h.on;
        if (!here) continue;
        const uint32_t split = stem.split, ring = stem.ring;
        const float to_l = stem.l * (1.0f / 32767.0f), to_r = stem.r * (1.0f / 32767.0f), base = stem.base;
        const float usual = stem_rate(row), beats = base > 0.0f ? base * (1.0f / (60.0f * float(ENAGA_SAMPLE_RATE))) / stem.speed : 0.0f;
        const bool mono = stem.mono, leave = stem.leave;
        const float g = float(value(t, row, kDrumGain, p.held ? -1 : playhead_[t][row])) * (1.0f / float(kDrumGainStart));
        const float level = (!p.held && (quiet || row_paused(t, row))) || (loop_hush_ >> row & 1u) ? 0.0f : g * g;
        for (StemHead &h : p.head) {
            if (!h.on) continue;
            if (h.at >= length) { h.on = false; continue; }
            float rate = usual;
            if (base != h.base) h.base = base, h.beat = beat_now_ - float(double(h.at) * double(beats)), h.frac = base > 0.0f || stem.speed != 1.0f ? h.frac : 0;
            if (base > 0.0f && !p.held && !h.gone) {   // how far from the song's beat (which goes round every 64)
                double off = double(beat_now_) - double(h.beat) - (double(h.at) + double(h.frac) * (1.0 / 4294967296.0)) * double(beats);
                off -= 64.0 * double(int32_t(off * (1.0 / 64.0) + (off < 0.0 ? -0.5 : 0.5)));
                const float late = float(off) / beats;
                if (late > 24000.0f || late < -24000.0f) h.beat += float(off);   // (the clock went elsewhere: not caught up)
                else if (late > 24.0f || late < -24.0f) {
                    const float by = late * (1.0f / 48000.0f);
                    rate *= 1.0f + (by > 0.01f ? 0.01f : by < -0.01f ? -0.01f : by);
                }
            }
            const uint32_t whole = uint32_t(rate);     // (in two parts: a double into 64 bits is a library call)
            const uint64_t step = uint64_t(whole) << 32 | uint32_t(int32_t((rate - float(whole)) * 2147483648.0f)) << 1, end = uint64_t(h.frac) + step * n;
            const uint32_t past = uint32_t(end >> 32);
            if (ring) {                                // is it there, and what a fade needs after it?
                const uint32_t first = h.at > split + 1 ? h.at - 1 : split, lo = stem.lo, hi = stem.hi;
                const uint32_t far = h.at + past + uint32_t(float(h.late ? 24000u : kStemFade) * rate) + 4, last = far < length ? far : length;
                const bool there = last <= split || (first >= lo && last <= hi);
                if (!there && !h.late && level > 0.0f && !h.gone) stems_late_ = stems_late_ + 1;
                h.late = !there;
            }
            const float to = h.gone || h.late || leave ? 0.0f : level, was = h.gain < 0.0f ? to : h.gain;
            const float most = float(n) * (1.0f / 480.0f), d = to - was;   // (10 ms from nothing to full)
            const float now = d > most ? was + most : d < -most ? was - most : to;
            if (was != 0.0f || now != 0.0f) {
                if (!any) enaga_clear(l, int(n)), enaga_clear(r, int(n)), any = true;
                const float by = (now - was) / float(n);
                if (h.frac == 0 && step == uint64_t(1) << 32) {
                    const int16_t *const x = stem_span(stem, int32_t(h.at), n, hold);
                    if (mono) easydaw_stem_mono(x, l, r, n, was, by, to_l, to_r);
                    else easydaw_stem(x, l, r, n, was, by, to_l, to_r);
                } else {
                    const int16_t *const x = stem_span(stem, int32_t(h.at) - 1, past + 4, hold);
                    const uint32_t a = h.frac >> 10, b = uint32_t(step >> 10);   // (22 bits between two frames)
                    if (mono) easydaw_stem_bent_mono(x, l, r, n, a, b, was, by, to_l, to_r);
                    else easydaw_stem_bent(x, l, r, n, a, b, was, by, to_l, to_r);
                }
            }
            h.gain = now;
            h.at += past, h.frac = uint32_t(end);
            if ((h.gone || leave) && now == 0.0f) h.on = false;
        }
    }
    if (any) {
        // The track's volume and pan: as bounced at VOLUME 80 (soft_level is for the sounds made here).
        float gl, gr;
        track_gains(t, &gl, &gr);
        gl *= 1.0f / soft_level(kVoice3, 0), gr *= 1.0f / soft_level(kVoice3, 0);
        const float send = float(value(t, 0, kEcho, played_step_[t][0])) * (1.0f / float(kEchoMax));
        enaga_scale(l, int(n), gl), enaga_scale(r, int(n), gr);
        enaga_add(left + from, l, int(n)), enaga_add(right + from, r, int(n));
        if (send > 0.0f) {
            enaga_scale(l, int(n), send), enaga_scale(r, int(n), send);
            enaga_add(send_l_ + from, l, int(n)), enaga_add(send_r_ + from, r, int(n));
            enaga_scale(l, int(n), 1.0f / send), enaga_scale(r, int(n), 1.0f / send);
        }
        meter(t, l, n, 1.0f, 0.0f), meter(t, r, n, 0.0f, 1.0f);
    }
    prof_[t] = prof_[t] + (cycles() - began);
}

void Groove::render(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right,
                    uint32_t frames) {
    // (brief_ as it is: the host tests cut it as audio() does)
    for (int part = 0; part < kRenderParts; part++) render_part(part, ticks, tick_count, left, right, frames);
}

// One part of render(), in order: what starts (the notes), each track, the sends' effects, the master. In parts so that
// audio() can compute a long block over two of its calls (EasyDaw::audio, app/ahead.hpp). Between two parts the main
// context may turn settings, as it may between two of audio()'s calls: a part reads nothing the one before kept in locals.
void Groove::render_part(int part, const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right,
                         uint32_t frames) {
    const uint32_t from = cycles();
    if (part == 0) render_notes(ticks, tick_count, frames);
    else if (part == kDrumPart + 1) {                  // (what a brief first part left of them)
        look_from(playing_);
        if (chains_ && int32_t(done_[kDrums] - playing_ - kJobHalves) < 0)
            compute(kDrums, done_[kDrums], (playing_ + kJobHalves - done_[kDrums]) * kHalfFrames, bus_l_ + ring(done_[kDrums]), bus_r_ + ring(done_[kDrums]));
    } else if (part < kSendsPart) {
        const int t = mix_order_[part == kDrumPart ? 0 : part - 2];
        look_from(playing_);
        if (t == kVoiceTrack[0] && !chains_) update_loops();
        if (t == kVoice && slowing_any_ && !chains_) slow_down();
        mix_track(t, left, right, frames);
    } else {
        look_from(playing_);
        if (part == kSendsPart) render_sends(left, right, frames);
        else render_master(left, right, frames);
    }
    cols_ = col_;
    prof_[kProfAll] = prof_[kProfAll] + (cycles() - from);
    if (part == kRenderParts - 1) keep_peaks();
}

void Groove::render_notes(const enaga::clock::Tick *ticks, uint32_t tick_count, uint32_t frames) {
    if (prof_reset_ != prof_reset_seen_) {             // the costs read: from 0 again
        prof_reset_seen_ = prof_reset_;
        for (int k = 0; k < kProfCount; k++) prof_[k] = 0, prof_prev_[k] = 0;
        prof_blocks_ = 0;
    }
    if (prof_peak_reset_ != prof_peak_seen_) {         // the peaks cleared
        prof_peak_seen_ = prof_peak_reset_;
        for (int k = 0; k < kProfCount; k++) prof_peak_[k] = 0;
        prof_peak_step_ = -1;
    }
    // The transport. STOP: the LOOPER's loops end (PLAY: its steps start them again).
    const enaga::clock::State clock = clock_view_ ? *clock_view_ : enaga::clock::state();
    const bool running = clock.running != 0;
    // The beat (HACHE, AUTOPAN): the song's while it plays, else on at the tempo.
    beat_step_ = clock.tempo * (1.0f / (60.0f * float(ENAGA_SAMPLE_RATE)));
    if (running) beat_block_ = (float(clock.position % (ENAGA_CLOCK_PPQN * 64u)) + clock.fraction) * (1.0f / float(ENAGA_CLOCK_PPQN));
    else beat_block_ += float(frames) * beat_step_, beat_block_ -= beat_block_ >= 64.0f ? 64.0f : 0.0f;
    if (chains_) {
        beats_[halves_ / kJobHalves % (2 * kRingJobs)] = beat_block_;
        next_job();
    } else {
        playing_ = halves_;
    }
    filing_ = false, starting_at_ = playing_;
    if (++drum_now_blocks_ >= 2) drum_now_blocks_ = 0, drum_stale_ = (1u << kSoundCount) - 1;   // (drum_now: read again)
    wire_timed_ = true;
    midi_tick(frames < kHalfFrames ? frames : kHalfFrames);   // MIDI OUT: the notes that end in this block, off
    wire_timed_ = false;
    if (running != was_running_) {
        was_running_ = running;
        if (running) tape_at_ = 0.0f, tape_fresh_ = 4800;                  // (PLAY: the free tape from its start)
        if (!running) midi_all_off();                  // (stopped: no note left hanging on the other machine)
        if (!running) {                                // (nor a step's note still to start)
            int kept = 0;
            for (int i = 0; i < filed_count_; i++) if (filed_[i].step < 0 && filed_[i].step != kSongStep) filed_[kept++] = filed_[i];
            filed_count_ = kept;
            for (int m = 0; m < kMelodicCount; m++) strums_[m][0] = strums_[m][2] = Strum(), bass_song_to_[m] = bass_song_from_[m];   // (nor a chord's last ones)
            notes_next_ = -1;
        }
        if (!running && stems_any_)
            for (int r = 0; r < kRows; r++)
                if (!stem_play_[r].held) stop_stem(r);
        if (!running)
            for (int v = 0; v < kVoicePolyphony; v++)
                if (loop_row_[v] >= 0) voices_[voice_slot(kVoice3)][v].release();
    }
    if (hush_asked_ != hush_seen_) hush_seen_ = hush_asked_, hush_all();   // (a song opened: every note let go)
    // Pads first: they start at the top of the block.
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            const uint32_t asked = requests_[t][r];
            if (asked == heard_[t][r]) continue;
            heard_[t][r] = asked;
            touched_[t] = kTouchedJobs;
            hit_velocity_[t][r] = request_velocity_[t][r];
            live_shift_[t][r] = request_shift_[t][r];  // (MIDI IN: its note exact; a pad: 0)
            lifts_heard_[t][r] = lifts_[t][r];             // (a lift asked before this hit is for it: nothing to lift)
            const float velocity = pad_level(request_velocity_[t][r]);
            if ((kind(t) == kPad || kind(t) == kPiano) && value(t, 0, kFx2, -1) > 0) {              // ARPEGE on a pad too: the pads held are the chord
                arp_hold(t, r, true, velocity);
            } else {
                start(t, r, velocity, -1);                  // (the LOOPER: its loop, round and round while held)
                // ECHO MIDI on a pad too, as on a step: its repeats as long as DUREE says (played as sequenced).
                if (kind(t) == kBass) {
                    const float bar = 240.0f * float(ENAGA_SAMPLE_RATE) / enaga::dsp::clamp(song_tempo(), 20.0f, 300.0f);
                    start_echo(t, 1u << r, -1, velocity, int32_t(length_units(t, 0, -1) * 0.25f * bar));
                } else if (melodic_slot(t) >= 0) {
                    start_echo(t, 1u << r, -1, velocity, gate_frames(t, -1, r));
                } else {
                    start_echo(t, 1u << r, -1, velocity, t == kDrums ? -1 : gate_frames(t, -1, r));
                }
            }
            if (kind(t) == kBass) {
                bass_from_pad_[melodic_slot(t)] = true;
                bass_step_[melodic_slot(t)] = -1;       // a pad plays with the settings, not a step's movements
            }
        }
    for (int t = 0; t < kTrackCount; t++)            // a pad's second press merged into its hit: that note, firmer
        for (int r = 0; r < kRows; r++) {
            const uint32_t asked = lifts_[t][r];
            if (asked == lifts_heard_[t][r]) continue;
            lifts_heard_[t][r] = asked;
            const float was = pad_level(hit_velocity_[t][r]), now = pad_level(lift_velocity_[t][r]);
            hit_velocity_[t][r] = lift_velocity_[t][r];
            if (was <= 0.0f || now <= was) continue;
            const float k = now / was > 8.0f ? 8.0f : now / was;
            const int m = melodic_slot(t);
            if (t == kDrums) (hand_over_ >> r & 1u ? drums_over_ : drums_)[r].lift(k);
            else if (m >= 0 && kind(t) == kBass) { if (bass_row_[m] == r) bass_[m].lift(k); }
            else if (m >= 0) {
                for (int v = 0; v < kKeyVoices; v++)
                    if (live_keys_[m] >> v & 1u && voice_note_[m][v] % kRows == r) pads_[m][v].lift(k), pianos_[m][v].lift(k), winds_[m][v].lift(k);
            }
            else if (is_voice(t))
                for (int v = 0; v < kVoicePolyphony; v++)
                    if (voice_pad_row_[voice_slot(t)][v] == r) voices_[voice_slot(t)][v].lift(k);
        }
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            const uint32_t released = releases_[t][r];
            if (released == released_heard_[t][r]) continue;
            released_heard_[t][r] = released;
            for (int n = r; n < kMidiNotes && midi_live_[t]; n += kRows) if (midi_left_[t][n] < 0) midi_off(t, n);   // MIDI OUT: a pad's note, let go
            const int m = melodic_slot(t);
            if (m >= 0 && kind(t) != kBass) {
                const bool round = arp_seq_[m].held & (1u << r);
                strums_[m][1].gone = uint8_t(strums_[m][1].gone | (strums_[m][1].left[r] ? 1u << r : 0u));
                const int mine = note_code(r, arp_seq_[m].held_page[r]);   // (ARPEGE: the pad's own note in the round)
                for (int v = 0; v < kKeyVoices; v++)
                    if (voice_note_[m][v] >= 0 && voice_note_[m][v] % kRows == r && (live_keys_[m] >> v & 1u || (round && voice_note_[m][v] == mine)))
                        pads_[m][v].note_off(), pianos_[m][v].note_off(), winds_[m][v].note_off();
                if (round) arp_hold(t, r, false, 0.0f);
            }
            if (t == kVoice3) {                        // the LOOPER's pad let go: its loop ends
                if (stem_play_[r].held) stop_stem(r);
                for (int v = 0; v < kVoicePolyphony; v++)
                    if (loop_row_[v] == r && loop_held_[v]) voices_[voice_slot(kVoice3)][v].release();
            } else if (is_voice(t)) {                   // BOUCLE, GRAIN
                // Every voice this pad started, not only the row's last one: a step of the song on the same row
                // (or a fifth pad) took the row's place while the pad was held, and the pad's own voice was then
                // never let go. A grain voice waits at the sound's end while held: silent, and it cost its 4
                // grains for ever (the granular track read 30 % with nothing playing, simon).
                const int vs = voice_slot(t);
                for (int v = 0; v < kVoicePolyphony; v++)
                    if (voice_pad_row_[vs][v] == r) { voices_[vs][v].release(); voice_pad_row_[vs][v] = -1; }
            }
            if (m >= 0 && kind(t) == kBass && bass_from_pad_[m] && bass_row_[m] == r) {
                bass_[m].note_off();
                bass_from_pad_[m] = false;
            }
        }

    for (int r = 0; r < kRows; r++)
        if (loop_stops_[r] != loop_stops_heard_[r]) {
            loop_stops_heard_[r] = loop_stops_[r];
            stop_stem(r);
            for (int v = 0; v < kVoicePolyphony; v++)
                if (loop_row_[v] == r) voices_[voice_slot(kVoice3)][v].release();
        }
    for (int r = 0; r < kRows; r++)
        if (joins_[r] != joins_heard_[r] && join_loop(r)) joins_heard_[r] = joins_[r];
    for (int r = 0; stem_song_ && r < kRows; r++)
        if (stem_song_ >> r & 1u && int32_t(halves_ - stem_to_[r]) >= 0) stem_song_ = uint8_t(stem_song_ & ~(1u << r)), stop_stem(r);
    if (running) warm_steps(ticks, tick_count);        // the next step's code, read ahead
    if (own_seen_ != own_serial_) look_own();

    if (!chains_)
        for (uint32_t i = 0; i < frames; i++) send_l_[i] = send_r_[i] = verb_l_[i] = verb_r_[i] = 0.0f;

    // Then the steps, started at the top of the block as the pads are (at most 1.3 ms early): the block is rendered
    // once, not cut in two at each step (each cut ran every sound's code twice, the steps' blocks peaked; 1.3); a step
    // after its first 64 frames is filed, and cuts only its own track (mix_track).
    // Rows in 16ths follow the swung StepClock; the others start where tick * steps per bar crosses a bar.
    constexpr uint64_t kBarTicks = uint64_t(enaga::clock::sixteenth_ticks) * kSteps;
    const auto waiting = [&](uint32_t n) {             // what waits for its moment: 64 frames at a time
        run_late_steps();                              // the steps' notes of a block or three ago
        run_later(n);                                  // (a roll or arpeggio under way finishes, even stopped)
    };
    uint32_t half = 0;                                 // the 64 frames the steps are at
    filing_ = chains_, filing_at_ = halves_;
    const auto next_half = [&] {
        half++;
        filing_ = true, filing_at_ = halves_ + half;
        const uint32_t n = frames - half * kHalfFrames;
        wire_half_ = half, wire_timed_ = true;
        midi_tick(n < kHalfFrames ? n : kHalfFrames);
        wire_half_ = 0, wire_timed_ = false;
        waiting(n < kHalfFrames ? n : kHalfFrames);
    };
    waiting(frames < kHalfFrames ? frames : kHalfFrames);
    for (uint32_t k = 0; k < tick_count; k++) {
        while (ticks[k].frame >= (half + 1) * kHalfFrames && (half + 1) * kHalfFrames < frames) next_half();
        const uint64_t tick = ticks[k].tick;
        if (tick % (2u * SwingClock::kStep) == 0) place_steps(uint32_t(tick % SwingClock::kBeat));
        struct { uint32_t count; } due = {};
        const bool sixteenth = steps_.starts(uint32_t(tick), &due.count);
        if (metronome_ && click_left_ <= 0) {            // the song empty: a soft tick a beat (higher on the bar)
            const uint32_t beat = uint32_t(enaga::clock::sixteenth_ticks) * metro_beat_;
            if (tick % beat == 0) {
                click_from_ = ticks[k].frame < frames ? ticks[k].frame : frames - 1;
                if (chains_) click_next_ = true, click_job_ = halves_ / kJobHalves;   // (next_job)
                else click_left_ = kClickFrames, click_phase_ = 0.0f;
                click_step_ = (tick % (beat * 4) == 0 ? 2000.0f : 1400.0f) / float(ENAGA_SAMPLE_RATE);
            }
        }
        if (song_notes_) song_tick(uint32_t(tick), ticks[k].frame);   // (before the steps: a bass gives way)
        const uint32_t in_bar = uint32_t(tick % kBarTicks), bar_no = uint32_t(tick / kBarTicks);   // (once a tick)
        // Blocks: the ones that are on play one after the other, each as long as its longest line; where the one playing
        // ends, the next one on takes the live place (one on: it goes round; the one playing just turned off: it is left at its end). PLAY: the first one on starts.
        const uint32_t on = playing_mask();
        const bool one_after_other = (on & (on - 1u)) != 0 || ((place_off_ || leaves_) && !(on >> live_ & 1u));
        if (tick == 0) {
            block_start_ = 0;
            pending_ = 255;
            if (!block_plays(live_) || one_after_other)
                for (int b = 0; b < kBlocks; b++)
                    if (block_plays(b)) { swap_to(b); break; }
        } else if (tick % kBarTicks == 0 && (pending_ < kBlocks || (one_after_other && (bar_no - block_start_) % uint32_t(song_bars()) == 0))) {
            int next = pending_ < kBlocks ? pending_ : -1;
            pending_ = 255;
            for (int k = 1; k <= kBlocks && next < 0; k++)
                if (block_plays((live_ + k) % kBlocks)) next = (live_ + k) % kBlocks;
            if (next >= 0 && next != live_) {
                swap_to(next);
                block_start_ = bar_no;
            }
        }
        const uint32_t bar_off = block_start_, bars_here = bar_no - bar_off;
        const uint64_t count_off = uint64_t(bar_off) * kSteps;
        if (sixteenth) auto_at_ = int(uint32_t(due.count) % uint32_t(master_steps()));
        if (sixteenth) loop_count_ = uint32_t(due.count);
        if (sixteenth && own_loops_)
            for (int t = 0; t < kTrackCount; t++)
                if (rounds_.halves[t]) loop_at_[t] = uint8_t(loop_count_ % uint32_t(rounds_.halves[t] * kHalf));
        if (sixteenth && apart_)
            for (int s = 0; s < kLoopSlots; s++)
                if (const int own = rounds_.apart[s] & kApartHalves; own) slot_at_[s] = uint8_t(loop_count_ % uint32_t(own * kHalf));
        if (sixteenth) master_head_ = int(uint32_t(due.count >= count_off ? due.count - count_off : 0) % uint32_t(song_steps()));   // the global effects' step
        if (sixteenth || col_drop_) col_turn(master_head_);   // (before the step's notes read their settings)
        for (int t = 0; t < kTrackCount; t++) {
            const int track_bars = bars(t);
            int at_step[kRows], at_j[kRows], at_s[kRows];
            uint32_t due_rows = 0;
            for (int r = 0; r < kRows; r++) {
                // The bar of the track this is, its stretch there: in 16ths the swung clock, else where tick *
                // stretch crosses a step.
                const int b = int(bars_here % uint32_t(track_bars));
                const int s = pat_->stretch_[t][r][b];
                int j;
                uint64_t free;                             // the row's own count of steps since PLAY
                if (s == kSteps) {
                    if (!sixteenth) continue;
                    j = int(due.count % kSteps);
                    free = due.count >= count_off ? due.count - count_off : 0;
                } else {
                    if ((in_bar * uint32_t(s)) % uint32_t(kBarTicks) >= uint32_t(s)) continue;
                    j = int(in_bar * uint32_t(s) / uint32_t(kBarTicks));
                    free = uint64_t(bars_here) * uint64_t(s) + uint64_t(j);
                }
                // Fewer steps than the bar holds: the row goes round on its own (12: back to its first every 12
                // steps), so it slides against the others from bar to bar (simon's polymetry).
                if (s > kSteps) {                          // past 16 a bar: the drums' pages one after the other, the others go round
                    const int sub = t == kDrums ? j / kSteps : 0, in = j % kSteps;
                    const int m = count_page(t, r, b, sub) ? count_page(t, r, b, sub) : 1;
                    at_step[r] = step_id(b, sub, in % m);
                    at_j[r] = j;
                    at_s[r] = s;
                    due_rows |= 1u << r;
                    continue;
                }
                const int n = pat_->count_[t][r][b] ? pat_->count_[t][r][b] : 1;
                at_step[r] = b * kSteps + int(uint32_t(free) % uint32_t(n));   // (32 bits: a 64-bit division is slow here)
                if ((nudges_any_ || (t == kDrums && j % 4 != 3)) && s == kSteps) {   // DECALE < 0 on the row's next step, or the drums' SWING before the song's: its note starts from here
                    const int b2 = j == kSteps - 1 ? int((bars_here + 1) % uint32_t(track_bars)) : b;
                    const int n2 = pat_->count_[t][r][b2] ? pat_->count_[t][r][b2] : 1;
                    const int next = b2 * kSteps + int(uint32_t(free + 1) % uint32_t(n2));
                    if ((own_loops_ | apart_) >> t & 1) loop_starts(t, next, 1);
                    prefire(t, r, next, (j + 1) % kSteps);
                }
                at_j[r] = j;
                at_s[r] = s;
                due_rows |= 1u << r;
            }
            if (!due_rows) continue;
            if ((own_loops_ | apart_) >> t & 1)        // (where its loop is as each step starts: loop_then)
                for (int r = 0; r < kRows; r++) if (due_rows & (1u << r)) loop_starts(t, at_step[r], 0);
            while (due_rows) {                             // the rows on the same step together (a chord)
                int first = 0;
                while (!(due_rows & (1u << first))) first++;
                uint32_t same = 0;
                for (int r = first; r < kRows; r++)
                    if ((due_rows & (1u << r)) && at_step[r] == at_step[first]) same |= 1u << r;
                due_rows &= ~same;
                play_steps_spread(t, same, at_step[first], at_j[first], at_s[first]);
            }
        }
    }
    while ((half + 1) * kHalfFrames < frames) next_half();   // (no tick there: what waits all the same)
    filing_ = false;
    halves_ += half + 1;
    sync_column();                                     // the playhead's movements, side by side
    if (!chains_)
        for (int t = 0; t < kTrackCount; t++) smooth_gain(t, frames);
    int k = 0;                                         // the order the tracks are mixed in: the free ones' basses last
    mix_order_[k++] = kDrums;
    for (int v = 0; v < kVoiceTracks; v++) mix_order_[k++] = int8_t(kVoiceTrack[v]);
    for (int t : kMelodic) if (kind(t) != kBass) mix_order_[k++] = int8_t(t);
    for (int t : kMelodic) if (kind(t) == kBass) mix_order_[k++] = int8_t(t);
}

// The notes played over the song that start at this tick (their moment kept to an eighth of a tick), filed as the steps' are. Not the steps' accents,
// mutes or VARIATION: what the pads did, with the settings as they are now.
EASYDAW_STEP_CODE void Groove::song_tick(uint32_t tick, uint32_t frame) {
    const chain::Notes &all = *song_notes_;
    int place = notes_place_;
    int32_t at = int32_t(tick) - notes_from_;
    if (at < 0) {
        if (notes_prev_place_ < 0) return;
        place = notes_prev_place_, at = int32_t(tick) - notes_prev_from_;
        if (at < 0) return;
    }
    const uint32_t key = chain::Note::key_of(place, uint32_t(at), 0, 0, 0);
    if (notes_next_ < 0 || notes_seen_ != all.serial() || tick != notes_tick_ + 1 || place != notes_in_) notes_next_ = all.find(key), notes_seen_ = all.serial();
    notes_tick_ = tick, notes_in_ = place;
    const int count = all.count();
    if (notes_next_ >= count || all.all()[notes_next_].key >> 9 != key >> 9) return;
    const float one = step_frames(kDrums, 0) * float(last_stretch_[kDrums][0]) * (1.0f / float(uint32_t(enaga::clock::sixteenth_ticks) * kSteps));   // (a tick, in frames)
    const bool filing = filing_;
    const uint32_t from = filing_at_;
    while (notes_next_ < count && all.all()[notes_next_].key >> 9 == key >> 9) {
        const chain::Note n = all.all()[notes_next_++];
        if (chains_) filing_ = true, filing_at_ = halves_ + (frame + uint32_t(float(n.frac()) * 0.125f * one)) / kHalfFrames;
        song_note(n, one);
    }
    filing_ = filing, filing_at_ = from;
}
EASYDAW_STEP_CODE void Groove::song_note(const chain::Note &n, float tick_frames) {
    const int t = n.track(), r = n.row(), m = melodic_slot(t);
    if (t >= kTrackCount || paused(t)) return;
    const float velocity = pad_level(n.velocity);
    int32_t gate = int32_t(float(n.length) * tick_frames);
    gate = gate < int32_t(kHalfFrames) ? int32_t(kHalfFrames) : gate;
    int page = 0, shift = n.shift;
    if (paged(t)) {                                     // its octave, and what a MIDI note has over it
        page = shift >= 0 ? (shift + 6) / 12 : -((6 - shift) / 12);
        page = page > kPageMax ? kPageMax : page < -kPageMax ? -kPageMax : page;
        shift -= 12 * page;
        const int mode = arp_mode(value(t, 0, kFx2, -1));
        if (mode > 0) {                                 // ARPEGE: in the round, or the sweep, as long as it was held
            const int v = strip_at(t, kArpSpeed, master_head_);
            if (strumming(v)) {
                Strum &s = strums_[m][2];
                strum_add(s, mode, v);
                s.step = kSongStep, s.velocity[r] = velocity, s.gate[r] = gate;
                s.left[r] = uint8_t(s.left[r] | 1u << (page + kPageMax));
                s.count = 0;
                for (uint8_t l : s.left) for (uint32_t b = l; b; b &= b - 1) s.count++;
                return;                                 // (run_later: those of this moment together)
            }
            Arp &a = arp_seq_[m];
            const bool going = a.frames >= 0 && a.count > 0;
            if (!going) for (int32_t &l : a.row_left) l = 0;
            int32_t &left = a.row_left[note_code(r, page)];
            if (left >= 0) left = gate;                 // (a pad holds it: until let go)
            arp_rows(a);
            a.mode = mode, a.velocity = velocity;
            if (!going || silent(t)) a.step = kPadArpStep;   // (the round of a track cut: these notes sound)
            if (going) return;
            a.at = 0, a.again = false, a.frames = 0;
            run_arp(t, a);
            return;
        }
    }
    if (kind(t) == kBass) {                             // one note at a time: the pads' first, then these, then the steps'
        if (bass_from_pad_[m]) return;
        bass_step_[m] = -1;
        bass_song_from_[m] = chains_ ? filing_at_ : halves_, bass_song_to_[m] = bass_song_from_[m] + uint32_t(gate) / kHalfFrames;
    }
    arp_gate_ = gate, arp_shift_ = shift, arp_page_ = paged(t) ? page : kAnyPage;
    start(t, r, velocity, kSongStep);
    arp_gate_ = 0, arp_shift_ = 0, arp_page_ = kAnyPage;
    if (kind(t) == kBass) set_bass_gate(t, gate);
    if (strip_at(t, kEchoRepeats, master_head_) <= 0 || t == kVoice3) return;
    start_echo(t, 1u << r, kSongStep, velocity, t == kDrums ? -1 : gate);
    Echo &e = echoes_[t][(echo_next_[t] + 3) & 3];
    e.shift = int8_t(shift), e.page = int8_t(paged(t) ? page : kAnyPage);
}

void Groove::render_sends(float *left, float *right, uint32_t frames) {
    const uint32_t from = chains_ ? ring(playing_) : 0;
    float *const send_l = send_l_ + from, *const send_r = send_r_ + from, *const verb_l = verb_l_ + from, *const verb_r = verb_r_ + from;
    const float dry_to = dry_to_ * over_.gain * song_gain_[chain::kGlobal];
    if (dry_to != 1.0f || dry_ != 1.0f) {                // (mode song: this song leaves, or its volume there)
        const float step = (dry_to - dry_) / float(frames);
        for (uint32_t i = 0; i < frames; i++) {
            const float g = dry_ + step * float(i);
            bus_l_[from + i] *= g, bus_r_[from + i] *= g, send_l[i] *= g, send_r[i] *= g, verb_l[i] *= g, verb_r[i] *= g;
        }
        dry_ = dry_to;
    }
    if (chains_) enaga_add(left, bus_l_ + from, int(frames)), enaga_add(right, bus_r_ + from, int(frames));
    {   // (the safety: the mix and every send, before the effects that remember)
        float *const all[6] = {left, right, send_l, send_r, verb_l, verb_r};
        for (float *x : all) clean(x, frames);
    }

    // The echo: TPS DELAI's time at the tempo (echo_steps; a dotted eighth as made), ping-pong between the sides. DUB has its own
    // tape delay (below), its time gliding.
    const float beat = 60.0f / enaga::dsp::clamp(song_tempo(), 40.0f, 300.0f);
    const uint32_t sends_from = cycles();
    if (echo_ready_) {
        if (chips::second_ok()) chip_dub_.process(left, right, frames, dub_now(), beat / quick_);
        else dub_fx_.process(left, right, frames, dub_now(), beat / quick_);   // DUB: its own tape delay, woken by its knob
        // Each only while something goes into it, and its tail after (it costs nothing the rest of the time).
        const float echo_s = enaga::dsp::clamp(0.25f * echo_steps(echo_time_) * beat, 0.03f, 2.7f);
        const bool echo_fed = easydaw_energy2(send_l, send_r, frames) > 0.0f;
        if (echo_fed)                                  // its repeats, until 80 dB down
            echo_tail_ = uint32_t((1.0f + echo_s * (-9.2f / enaga::dsp::log(WideEcho::kLasts))) * float(ENAGA_SAMPLE_RATE));
        if (echo_tail_ > 0) {
            echo_fx_.set(echo_s);                      // (feedback 0.45 as before: WideEcho)
            echo_fx_.process(send_l, send_r, left, right, frames);
            echo_tail_ = echo_tail_ > frames ? echo_tail_ - frames : 0;
        }
        // The reverbs: TAILLE 0.7 s to 6.7 s (16: 2.2 s, as before), TON 0 dark to 32 bright. The drums': 0.15 to 2.4 s
        // (16: 0.6 s, shorter than before). The song's for all
        // tracks but the drums (its settings in GLOBAL); the drums' own (their SON: REV TAILLE, REV TON), only while
        // fed and its tail.
        const int vs = master_value(kMasterVerbSize), vt = master_value(kMasterVerbTone);
        const int verb_to = vs * 256 + vt + (chips::awake() ? 1 << 16 : 0);   // (told to the chip as well, once it is woken)
        if (verb_to != verb_set_) {
            verb_set_ = verb_to;
            const float decay = 2.2f * enaga::dsp::exp2(float(vs - 64) * 0.025f), damping = 0.9f - 0.85f * float(vt) / 127.0f;
            reverb_fx_.set(decay, damping);
            if (chips::awake()) chip_reverb_.set(decay, damping);
        }
        const float verb_in = easydaw_energy2(verb_l, verb_r, frames);
        if (verb_in > 0.0f) verb_tail_ = uint32_t((1.5f + 2.2f * enaga::dsp::exp2(float(vs - 64) * 0.025f)) * float(ENAGA_SAMPLE_RATE));
        // (heard: a filter's or a delay's end stays over 0 for a very long time)
        if (verb_in > 1e-9f * float(frames)) verb_heard_ = verb_tail_;
        else verb_heard_ = verb_heard_ > frames ? verb_heard_ - frames : 0;
        if (verb_tail_ > 0) {
            if (chips::reverb_ok()) chip_reverb_.process(verb_l, verb_r, left, right, frames, 0.6f);
            else reverb_fx_.process(verb_l, verb_r, left, right, frames, 0.6f);
            verb_tail_ = verb_tail_ > frames ? verb_tail_ - frames : 0;
        }
    }
    prof_[kProfSends] = prof_[kProfSends] + (cycles() - sends_from);
}

// DUB as heard: a hand on it first, then the song's place, then the morceau's own.
static_assert(chain::kThrow == Dub::kQuarter && chain::kThrowAgain == Dub::kAgain, "the way out's DUB: a quarter");
int Groove::dub_now() const {
    return over_.dub >= 0 && !((master_hand_on_ >> kMasterDub) & 1u) ? over_.dub : master_value(kMasterDub);
}

bool Groove::rinse(int step) {
    switch (step) {
    case 0:
        hush_all();
        for (int i = 0; i < kSoundCount; i++) drums_[i].silence(), drums_over_[i].silence();
        for (int m = 0; m < kMelodicCount; m++) {
            boards_[m].hush(), bass_[m].silence(), bass_last_[m] = keys_last_[m] = 0.0f, keys_owed_[m] = false, raise_[m] = {};
            for (int k = 0; k < kKeyVoices; k++) pads_[m][k].silence(), pianos_[m][k].silence(), winds_[m][k].silence();
        }
        for (int v = 0; v < kVoiceTracks; v++) {
            voice_air_[v] = {};
            for (SliceVoice &x : voices_[v]) x.silence();
        }
        bass_owed_ = voice_owed_ = 0, drum_owed_ = false;
        return true;
    case 1:
        for (auto &x : bus_l_) x = 0.0f;
        for (auto &x : bus_r_) x = 0.0f;
        for (uint32_t i = 0; i < kRingJobs * kJobFrames; i++) send_l_[i] = send_r_[i] = verb_l_[i] = verb_r_[i] = 0.0f;
        __builtin_memset(strip_late_, 0, sizeof strip_late_);
        __builtin_memset(unison_ring_, 0, sizeof unison_ring_);
        for (Board &b : boards_) b.clear();
        for (Blur &b : voice_blur_) b.rinse();
        for (uint32_t &t : voice_blur_tail_) t = 0;
        return true;
    case 2: echo_fx_.rinse(); return true;
    case 3: dub_fx_.rinse(); return true;            // (nothing, when the chip plays it)
    case 4: reverb_fx_.init(), verb_set_ = -1; return true;
    case 5:
        for (enaga::dsp::Tape &t : lofi_) t.init(0.5f * float(ENAGA_SAMPLE_RATE));
        return true;
    case 6:
        chip_reverb_.rinse();
        for (ChipBlur &b : chip_blur_) b.rinse();
        return true;
    case 7:
        __builtin_memset(grind_ring_, 0, sizeof grind_ring_);
        grinder_ = Grinder(), master_fx_ = MasterFx(), safety_ = SafetyCut(), color_ = Color(), mastering_ = Mastering();
        return true;
    default:
        if (step < 8 + ChipDub::kRinses) { chip_dub_.rinse(step - 8); return true; }
        comb_ = Comb(), limiter_ = Limiter();
        drums_tail_ = verb_tail_ = verb_heard_ = echo_tail_ = 0;
        return false;
    }
}

// The jobs of a song that has left, its tracks silent: what its delays and reverb still hold, then the master.
void Groove::ring_out(float *left, float *right, uint32_t frames) {
    const uint32_t from = chains_ ? ring(playing_) : 0;
    for (float *x : {bus_l_, bus_r_, send_l_, send_r_, verb_l_, verb_r_}) enaga_clear(x + from, int(frames));
    render_sends(left, right, frames);
    render_master(left, right, frames);
}

void Groove::render_master(float *left, float *right, uint32_t frames) {
    const uint32_t master_from = cycles();
    safety_.process(left, right, frames);              // the master's input: the safety low cut (20 Hz, 24 dB)
    // The global effects, then the volume.
    grinder_.process(left, right, frames, master_value(kMasterCrush), quick_ * (chains_ ? beats_[playing_ / kJobHalves % (2 * kRingJobs)] : beat_block_), quick_ * beat_step_, grind_ring_);
    master_fx_.process(left, right, frames, filter_now());
    {   // PEIGNE, on a note of the song's GAMME (NOTE PEIGNE: its degree, 0 the song's NOTE)
        const int semis = master_value(kMasterKey) + comb_degree();
        comb_.process(left, right, frames, master_value(kMasterStutter), 130.81f * enaga::dsp::exp2(float(semis) * (1.0f / 12.0f)));
    }
    const float v = float(volume_) * (1.0f / float(kVolumeStart)), gain = v * v;
    if (gain != 1.0f) {
        enaga_scale(left, int(frames), gain);
        enaga_scale(right, int(frames), gain);
    }
    for (uint32_t i = click_from_; i < frames && click_left_ > 0; i++, click_left_--) {   // the metronome's tick
        const float env = float(click_left_) * (1.0f / float(kClickFrames));
        const float x = 0.06f * env * env * enaga::dsp::sin_turns(click_phase_);
        click_phase_ += click_step_;
        if (click_phase_ >= 1.0f) click_phase_ -= 1.0f;
        left[i] += x;
        right[i] += x;
    }
    if (!click_next_) click_from_ = 0;
    color_.process(left, right, frames, master_value(kMasterVowel), master_value(kMasterRadio), master_value(kMasterVinyl),
                   0, 0);   // (ROBOT: gone from GLOBAL, simon)
    mastering_.process(left, right, frames, master_value(kMasterLow), master_value(kMasterHigh),
                       master_value(kMasterComp), master_value(kMasterLimit));
    limiter_.process(left, right, frames);   // last: never clips
    if (clean(left, frames) | clean(right, frames)) {  // something in the master ran away: its effects start again, silent
        for (uint32_t i = 0; i < frames; i++) left[i] = right[i] = 0.0f;
        grinder_ = Grinder(), master_fx_ = MasterFx(), safety_ = SafetyCut(), comb_ = Comb(), color_ = Color(), mastering_ = Mastering(), limiter_ = Limiter();
    }
    prof_[kProfMaster] = prof_[kProfMaster] + (cycles() - master_from);
}

void Groove::keep_peaks() {
    // The costliest block of each part (a spike over 100 % hides in the average), and where the song was at the worst.
    uint32_t parts = 0;                                // what no part measured: the sequencer, the notes started, the rest
    for (int k = 0; k < kProfSeq; k++) parts += prof_[k] - prof_prev_[k];
    const uint32_t all_block = prof_[kProfAll] - prof_prev_[kProfAll];
    prof_[kProfSeq] = prof_[kProfSeq] + (all_block > parts ? all_block - parts : 0);
    const bool worst = prof_[kProfAll] - prof_prev_[kProfAll] > prof_peak_[kProfAll];
    for (int k = 0; k < kProfCount; k++) {
        const uint32_t d = prof_[k] - prof_prev_[k];
        if (d > prof_peak_[k]) prof_peak_[k] = d;
        prof_prev_[k] = prof_[k];
    }
    if (worst) prof_peak_step_ = master_head_;
    prof_blocks_ = prof_blocks_ + 1;
}

bool Groove::empty() const {
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int b = 0; b < kBars; b++)
                if (pat_->rows_[t][r][b]) return false;
    return true;
}

// The pad and the piano: each its rows' voices, a little apart in the stereo field.
// SUB (pad, piano, as the bass's): a note (one) into the mix, with a sine an octave below it at its level (followed:
// quick up, slower down), its amount gliding from..to across the block (a step's change doesn't click). The
// level's recurrence first, then the sines (no branch in either loop).
void Groove::add_under(const float *one, float *mono, uint32_t n, int m, int row, float from, float to, bool half, bool apart) {
    const float step = (to - from) * 1.57f / float(n);   // (a sine's mean is 0.64 of its peak)
    float ph = sub_phase_[m][row];
    // (the follower's per-sample rates, 0.02 up and 0.002 down, over the block at once)
    static uint32_t rates_for[2] = {0, 0};
    static float ups[2] = {0.0f, 0.0f}, downs[2] = {0.0f, 0.0f};
    float &up = ups[half], &down = downs[half];
    const uint32_t frames = half ? 2 * n : n;
    if (rates_for[half] != frames) rates_for[half] = frames, up = 1.0f - enaga::dsp::exp2(float(frames) * -0.029146f), down = 1.0f - enaga::dsp::exp2(float(frames) * -0.0028885f);
    const float e = easydaw_sub(mono, one, n, sub_env_[m][row], &ph, sub_dt_[m][row] * (half ? 2.0f : 1.0f), from * 1.57f, step, up, down, apart ? 0.0f : 1.0f);   // (loops.ti.c)
    sub_env_[m][row] = e - e == 0.0f ? e : 0.0f;
    sub_phase_[m][row] = ph;
}

// The CHOEUR sings at 24 kHz (nothing of it above 10 kHz), and while the track holds nothing else its colour and first
// effects too, as mix_bass: half the work. Another instrument's notes still ringing: brought to 48 one step earlier.
void Groove::mix_keys(int t, uint32_t from, uint32_t n) {
    const uint32_t began = cycles();
    const int m = melodic_slot(t);
    const bool pad = kind(t) == kPad;
    float mono[kRenderFrames] = {}, sung[kRenderFrames / 2 + 1];
    const bool owed = keys_owed_[m];
    const uint32_t made = (n - (owed ? 1u : 0u) + 1) / 2;
    bool choir = false, others = false;                // (some of the track's notes at 24 kHz; some at 48)
    bool any = false;
    const float fx1_to = amount(t, 0, kFx1, played_step_[t][0]);   // VAGUE / TREMOLO
    float &fx1_now = fx1_now_[m];
    fx1_now += (fx1_to - fx1_now) * eased(0.25f, n);         // (glided: a step in TREMOLO's depth clicked)
    if (fx1_now - fx1_to < 0.004f && fx1_now - fx1_to > -0.004f) fx1_now = fx1_to;
    const float fx1 = fx1_now;
    // Only the rows a note was started on and that still sound: looking at all 24 voices of the 3 kinds read 36
    // lines of memory a block for nothing (the cache is the unit's bottleneck, docs/DEVELOPERS.md).
    uint32_t live = keys_live_[m];
    const float bent = bend(t, n);                 // PITCH
    const float vowel = pad && instrument_[t] == kPadChoir ? mod_now(t, 9) : -1.0f;   // VOYELLE (another instrument, its last notes still ringing: as it was)
    float loud = 0.0f, saws[kRenderFrames / 2 + 1];   // the CHOEUR's notes, saws until its one mouth, and how strong they sing
    bool sings = pad && made > 0 && mouths_[m].ringing();
    if (sings) enaga_clear(saws, int(made));
    const bool chips = chip(t);                    // 8 BITS: its own SUB SALE, no CORPS
    if (chips) chip_settings(t);
    const float under_to = chips ? 0.0f : mod_now(t, pad ? 2 : 6) * 1.2f, under_from = sub_was_[m];   // SUB
    const bool under = under_to > 0.0f || under_from > 0.0f;
    sub_was_[m] = under_to;
    const float more = pad && !chips ? mod_now(t, 4) : 0.0f, late = pad ? float(strip_now(t, kVibDelay)) * (1.0f / float(kSoundMax)) : 0.0f;   // VIBRATO, RETARD VIB
    const float partials = pad && !chips && instrument_[t] != kPadCello ? mod_now(t, 6) : 0.0f;   // PARTIELS (VIOLONCEL: ARCHET there)
    for (int r = 0; r < kKeyVoices; r++) {             // (r: a voice)
        if (!(live & (1u << r))) continue;
        if (!winds_[m][r].active() && !(pad ? pads_[m][r].active() : pianos_[m][r].active())) {
            keys_live_[m] &= uint16_t(~(1u << r));   // over: not looked at again until its next note
            live &= ~(1u << r);
            continue;
        }
        const bool half = winds_[m][r].active() && winds_[m][r].half();
        if (half && !choir) choir = true, enaga_clear(sung, int(made));
        const bool sang = half && winds_[m][r].sings();
        if (sang && !sings && made > 0) sings = true, enaga_clear(saws, int(made));
        const bool full = !half || (pad ? pads_[m][r].active() : pianos_[m][r].active());
        others |= full;
        float one[kRenderFrames];                // SUB: the note alone first, to follow its level
        float *const to = under ? one : mono;
        if (under) for (uint32_t i = 0; i < n; i++) one[i] = 0.0f;
        if (half) {                                // the choir (its SUB with it, at 24 kHz)
            winds_[m][r].set_wobble(fx1, enaga::dsp::exp2(float(son(t, 2) - 5) * 0.4f));
            winds_[m][r].set_vibrato(more, late), winds_[m][r].set_partials(partials);
            winds_[m][r].set_pitch(bent);
            if (made > 0) winds_[m][r].render_add(under ? one : sang ? saws : sung, made);
            if (sang) {
                loud += winds_[m][r].loud();
                if (under && made > 0) enaga_add(saws, one, int(made));
            }
            const float share = sang ? 0.2f : 1.0f;    // (bare saws are 5 times what comes out of the mouth)
            if (under && made > 0) add_under(one, sung, made, m, r, share * under_from, share * under_to, true, sang);
            if (under) for (uint32_t i = 0; i < made; i++) one[i] = 0.0f;
            any = true;
        } else if (winds_[m][r].active()) {        // a wind, an organ, strings
            if (pad) winds_[m][r].set_wobble(fx1, enaga::dsp::exp2(float(son(t, 2) - 5) * 0.4f));   // VAGUE, VITESSE: as the pad's
            winds_[m][r].set_vibrato(more, late), winds_[m][r].set_partials(partials);
            winds_[m][r].set_pitch(bent);
            winds_[m][r].render_add(to, n);
            any = true;
        }
        if (pad ? pads_[m][r].active() : pianos_[m][r].active()) {
            if (pad) pads_[m][r].set_wobble(fx1, enaga::dsp::exp2(float(son(t, 2) - 5) * 0.4f)), pads_[m][r].set_partials(partials), pads_[m][r].set_pitch(bent);
            if (pad) pads_[m][r].render_add(to, n);
            else pianos_[m][r].render_bent(to, n, bent);
            any = true;
        }
        if (under && full) add_under(one, mono, n, m, r, under_from, under_to);
    }
    if (sings) {
        if (!choir) choir = true, enaga_clear(sung, int(made));
        mouths_[m].render(saws, made, vowel, loud);
        enaga_add(sung, saws, int(made));
        any = true;
    }
    // SUB and CORPS add a lot under the notes (2.4 times the peak, and up to 100 near CORPS' 180 Hz): the whole comes
    // down with them, so they change the sound, not its level (simon: it saturated as soon as he turned a setting).
    const float room_from = room_was_[m];
    float room = tamed(t, n) / (1.0f + 0.7f * under_to);
    room_was_[m] = room;
    if (!any && keys_last_[m] == 0.0f && !boards_[m].rings()) return;   // (the PIANO's board still ringing: on)
    float *x = mono;                                   // (the track where it is: at 24 kHz to the first effects' end, or at 48)
    uint32_t xn = n;
    const bool half = (choir || !any) && !others && made > 0;
    if (half) {
        if (!choir) enaga_clear(sung, int(made));
        x = sung, xn = made;
    } else if (choir || keys_last_[m] != 0.0f) {
        if (!choir) enaga_clear(sung, int(made));
        float up[kRenderFrames];
        raise(m, sung, up, n, owed, pad);
        enaga_add(mono, up, int(n));
    }
    if (!any && !half) keys_last_[m] = 0.0f;
    {   // Many notes at once (played fast on a long RELACHE: up to 8 ringing): softer, so a pile of them doesn't
        // clip where one sounds right (NAPPE played fast, simon). Up to 3 as they are; then 1/sqrt, gliding.
        int sounding = 0;
        for (int r = 0; r < kKeyVoices; r++)
            sounding += (live & (1u << r)) && (winds_[m][r].active() || (pad ? pads_[m][r].active() : pianos_[m][r].active())) ? 1 : 0;
        const float want = sounding <= 3 ? 1.0f : enaga::dsp::sqrt(3.0f / float(sounding));
        float &g = poly_gain_[m];
        const float was = g;
        g += (want - g) * eased(want < g ? 0.25f : 0.05f, n);   // (down at once, back up slowly)
        // Glided across the block, not set at its start: a step in the gain of a loud chord was a click at
        // each note played fast (simon: NAPPE).
        if (g < 0.999f || was < 0.999f) {
            easydaw_ramp(x, xn, was, (g - was) / float(xn));
        }
    }
    ToneMix mx = mod_mix(t);
    note_age_[m] = note_age_[m] + n < 0x7fffffffu ? note_age_[m] + n : note_age_[m];
    if (!pad && !chips) {                          // CORPS: one soundboard for the track's notes (each note's own cost
        float &body = body_now_[m];                // 8 times as much: simon's RHODES at 30 %), ringing around 180 Hz
        float *bs = piano_body_[m];
        const float body_to = mod_now(t, 9), body_from = body;
        body += (body_to - body) * eased(0.2f, n);           // (glided: a step in it clicked)
        if (body - body_to < 0.002f && body - body_to > -0.002f) body = body_to;
        const int model = instrument_[t];
        if ((body > 0.0f || bs[0] != 0.0f) && model != kPianoAcoustic && model != kPianoGuitar) {
            // METAL: a wooden box instead, higher (330 Hz) and wider, that comes in all along the knob, the metal always heard over it
            // (simon: soon muffled, no wood in it).
            const bool wood = model == kPianoBells || model == kPianoCymbalum;
            static const float r180 = enaga::dsp::exp(-3.14159f * 90.0f / float(ENAGA_SAMPLE_RATE)), r330 = enaga::dsp::exp(-3.14159f * 160.0f / float(ENAGA_SAMPLE_RATE));
            static const float a180 = 2.0f * r180 * enaga::dsp::cos_turns(180.0f / float(ENAGA_SAMPLE_RATE)), a330 = 2.0f * r330 * enaga::dsp::cos_turns(330.0f / float(ENAGA_SAMPLE_RATE));
            const float r = wood ? r330 : r180, a1 = wood ? a330 : a180, a2 = r * r;
            const auto box = [wood](float b) { return wood ? 0.18f * b : 8.0f * b; };
            const float before = easydaw_energy(mono, n);
            const bool moving = body != body_from;   // (the knob moves: faded from the last amount to this one)
            float old[kRenderFrames];
            if (moving) {
                float same[2] = {bs[0], bs[1]};
                copy_sound(old, mono, n);
                easydaw_body(old, n, same, 1.0f - r, a1, a2, 1.0f, box(body_from));
            }
            easydaw_body(mono, n, bs, 1.0f - r, a1, a2, 1.0f, box(body));   // (loops.ti.c)
            if (moving) cross_in(mono, old, n, true);
            room *= board_[m].follow(before, easydaw_energy(mono, n), n);
            room_was_[m] = room;
            const float y = bs[0];
            if (!(y - y == 0.0f) || (body <= 0.0f && y < 1e-6f && y > -1e-6f)) bs[0] = bs[1] = 0.0f;   // (rung out, or broken)
        }
    }
    if (room < 1.0f || room_from < 1.0f) easydaw_ramp(x, xn, room_from, (room - room_from) / float(xn));
    post_[m].process(x, xn, mx, half);
    track_fx_early(t, x, xn, half);
    if (half) {
        raise(m, sung, mono, n, owed, pad);
    }
    track_fx_late(t, mono, n);
    const float send = float(value(t, 0, kEcho, played_step_[t][0])) * (1.0f / float(kEchoMax));
    const float verb = float(value(t, 0, kReverb, played_step_[t][0])) * (1.0f / float(kEchoMax));
    float gl, gr;
    track_gains(t, &gl, &gr);
    const float l = (pad ? 0.85f : 1.1f) * gl, r = (pad ? 1.1f : 0.85f) * gr;
    const bool trem = !pad && fx1 > 0.0f;              // TREMOLO: 4 to 7 Hz
    end_track(t, mono, from, n, {l, r, send, verb, trem ? fx1 : 0.0f, trem ? (4.0f + 3.0f * fx1) * enaga::dsp::exp2(float(son(t, 2) - 5) * 0.4f) / float(ENAGA_SAMPLE_RATE) : 0.0f,
                                 beat_now_, n, int(kSoundCount) + int(kTrackCount) + t});
    prof_[t] = prof_[t] + (cycles() - began);
}

static bool upgrade18(const SongV15 &given, Song &song) {
    if (given.magic != kSongMagic || (given.version != 14 && given.version != 15)) return false;
    static SongV15 old;
    old = given;
    if (old.version == 14) to_32(old);
    blank(song, false, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV13; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
        song.instruments[t] = old.instruments[t];
        song.track_volume[t] = old.track_volume[t];
        song.track_pan[t] = old.track_pan[t];
        song.octaves[t] = old.octaves[t];
        for (int st = 0; st < kMaxSteps; st++) {
            song.volume_movements[t][st] = old.volume_movements[t][st];
            song.pan_movements[t][st] = old.pan_movements[t][st];
        }
    }
    for (int p = 0; p < kMastersV18; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    song.mutes = old.mutes;
    return true;
}

// Versions 16 and 17: as now, but no drum mix (16: no ON / OFF on the steps either).
template <class S>
static void copy_v16(const S &old, Song &song) {
    blank(song, false, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV13; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
        song.instruments[t] = old.instruments[t];
        song.track_volume[t] = old.track_volume[t];
        song.track_pan[t] = old.track_pan[t];
        song.octaves[t] = old.octaves[t];
        for (int b = 0; b < 2; b++) song.track_eq[b][t] = old.track_eq[b][t];
        for (int st = 0; st < kMaxSteps; st++) {
            song.volume_movements[t][st] = old.volume_movements[t][st];
            song.pan_movements[t][st] = old.pan_movements[t][st];
            for (int b = 0; b < 2; b++) song.eq_movements[b][t][st] = old.eq_movements[b][t][st];
        }
    }
    for (int p = 0; p < kMastersV18; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    song.mutes = old.mutes;
}

static bool upgrade18(const SongV16 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 16) return false;
    copy_v16(old, song);
    return true;
}

static bool upgrade18(const SongV17 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 17) return false;
    copy_v16(old, song);
    for (int st = 0; st < kMaxSteps; st++) song.mute_set[st] = old.mute_set[st], song.mute_on[st] = old.mute_on[st];
    return true;
}

// Version 18: as now, but no mastering.
static bool upgrade18(const SongV18 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 18) return false;
    blank(song, false, true);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV19; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
        song.instruments[t] = old.instruments[t];
        song.track_volume[t] = old.track_volume[t];
        song.track_pan[t] = old.track_pan[t];
        song.octaves[t] = old.octaves[t];
        for (int b = 0; b < 2; b++) song.track_eq[b][t] = old.track_eq[b][t];
        for (int st = 0; st < kMaxSteps; st++) {
            song.volume_movements[t][st] = old.volume_movements[t][st];
            song.pan_movements[t][st] = old.pan_movements[t][st];
            for (int b = 0; b < 2; b++) song.eq_movements[b][t][st] = old.eq_movements[b][t][st];
        }
    }
    for (int p = 0; p < kMastersV18; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    song.mutes = old.mutes;
    for (int st = 0; st < kMaxSteps; st++) song.mute_set[st] = old.mute_set[st], song.mute_on[st] = old.mute_on[st];
    return true;
}

// Version 21: as now, but no counts nor stretches per bar (fitted on loading), no macros.
// Version 22: as now, but no ARPEGE nor DUREE for the whole song (the shortcuts there, unused, dropped).
// Version 23: the song's ARPEGE and DUREE alone after kMasterCount, the voices without COMPRESSE...
bool upgrade(const SongV23 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 23) return false;
    blank(song);
    __builtin_memcpy(&song, &old, __builtin_offsetof(Song, more_master));
    for (int k = 0; k < 2; k++) {
        song.more_master[k] = old.more_master[k];
        for (int st = 0; st < kMaxSteps; st++) song.more_master_movements[k][st] = old.more_master_movements[k][st];
    }
    song.version = kSongVersionV24;
    return true;
}

bool upgrade(const SongV22 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 22) return false;
    blank(song);
    __builtin_memcpy(&song, &old, __builtin_offsetof(Song, more_master));
    song.version = kSongVersionV24;
    return true;
}

bool upgrade(const SongV21 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 21) return false;
    blank(song);
    __builtin_memcpy(&song, &old, __builtin_offsetof(Song, counts));
    song.version = kSongVersionV24;
    return true;
}

// Before version 22 a row went round on its own length (in steps, kept one after the other) at its steps per
// bar (2-32); now, in each bar of its track, `count` steps (1-16) of `stretch` (1-16), at bar * 16 + step. A row
// shorter than the track is repeated in the bars after; more than 16 a bar: the first 16.
void fit_steps(Song &song) {
    bool old = true;
    for (int t = 0; t < kTrackCount && old; t++)
        for (int r = 0; r < kRows && old; r++)
            for (int b = 0; b < kBars && old; b++) old = song.counts[t][r][b] == 0;
    if (!old) return;
    static int8_t moves[kParamCount][kMaxSteps];
    for (int t = 0; t < kTrackCount; t++) {
        int bars = 1;
        for (int r = 0; r < kRows; r++) {
            const int sr = settings_row(t, r), length = song.lengths[t][sr] ? song.lengths[t][sr] : kSteps;
            const int per = song.steps_per_bar[t][sr] ? song.steps_per_bar[t][sr] : kSteps;
            const int b = (length + per - 1) / per;
            if (b > bars) bars = b;
        }
        bars = bars > kBars ? kBars : bars;
        for (int r = 0; r < kRows; r++) {
            const int sr = settings_row(t, r), length = song.lengths[t][sr] ? song.lengths[t][sr] : kSteps;
            const int per = song.steps_per_bar[t][sr] ? song.steps_per_bar[t][sr] : kSteps;
            const int stretch = per > kSteps ? kSteps : per;
            int row_bars = (length + per - 1) / per;
            row_bars = row_bars < 1 ? 1 : row_bars > kBars ? kBars : row_bars;
            if (per == kSteps && row_bars == bars) {     // as it was: only the last bar's count, if it is shorter
                for (int b = 0; b < kBars; b++) {
                    const int n = length - b * kSteps;
                    song.counts[t][r][b] = uint8_t(b >= bars || n >= kSteps ? kSteps : n < 1 ? 1 : n);
                    song.stretches[t][r][b] = kSteps;
                }
                continue;
            }
            uint16_t words[kBars] = {};
            for (int p = 0; p < kParamCount; p++)
                for (int st = 0; st < kMaxSteps; st++) moves[p][st] = int8_t(kNoMovement);
            for (int b = 0; b < kBars; b++) {
                if (b >= bars) { song.counts[t][r][b] = song.stretches[t][r][b] = kSteps; continue; }
                const int from = (b % row_bars) * per;   // the row's own bar heard here
                int n = length - from;
                n = n > stretch ? stretch : n < 1 ? 1 : n;
                for (int k = 0; k < n; k++) {
                    const int old_step = from + k;
                    if (old_step >= kMaxSteps) break;
                    if ((song.rows[t][r][old_step / kSteps] >> (old_step % kSteps)) & 1u) words[b] = uint16_t(words[b] | (1u << k));
                    for (int p = 0; p < kParamCount; p++) moves[p][b * kSteps + k] = song.movements[t][r][p][old_step];
                }
                song.counts[t][r][b] = uint8_t(n);
                song.stretches[t][r][b] = uint8_t(stretch);
            }
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = words[b];
            for (int p = 0; p < kParamCount; p++)
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = moves[p][st];
        }
        for (int r = 0; r < kRows; r++) song.lengths[t][r] = uint8_t(bars * kSteps), song.steps_per_bar[t][r] = kSteps;
    }
}

// Version 20: as now, but SON's 4 below not on the steps (the same layout, without them at the end).
bool upgrade(const SongV20 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 20) return false;
    static_assert(sizeof(SongV20) <= sizeof(Song), "version 21 only adds at the end");
    blank(song);
    __builtin_memcpy(&song, &old, __builtin_offsetof(Song, tone_movements));   // (not its padding)
    song.version = kSongVersionV24;
    return true;
}

// Version 19: as now, but no DEBUT, FIN for the LOOPER (and ENVERS was the whole track's).
bool upgrade(const SongV19 &old, Song &song) {
    if (old.magic != kSongMagic || old.version != 19) return false;
    blank(song);
    for (int t = 0; t < kTrackCount; t++) {
        for (int r = 0; r < kRows; r++) {
            song.lengths[t][r] = old.lengths[t][r];
            song.steps_per_bar[t][r] = old.steps_per_bar[t][r];
            for (int b = 0; b < kBars; b++) song.rows[t][r][b] = old.rows[t][r][b];
            for (int p = 0; p < kParamsV19; p++) {
                song.params[t][r][p] = old.params[t][r][p];
                for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][p][st] = old.movements[t][r][p][st];
            }
        }
        for (int k = 0; k < kSoundSettings; k++) song.sounds[t][k] = old.sounds[t][k];
        song.instruments[t] = old.instruments[t];
        song.track_volume[t] = old.track_volume[t];
        song.track_pan[t] = old.track_pan[t];
        song.octaves[t] = old.octaves[t];
        for (int b = 0; b < 2; b++) song.track_eq[b][t] = old.track_eq[b][t];
        for (int st = 0; st < kMaxSteps; st++) {
            song.volume_movements[t][st] = old.volume_movements[t][st];
            song.pan_movements[t][st] = old.pan_movements[t][st];
            for (int b = 0; b < 2; b++) song.eq_movements[b][t][st] = old.eq_movements[b][t][st];
        }
    }
    for (int p = 0; p < kMasterCount; p++) {
        song.master[p] = old.master[p];
        for (int st = 0; st < kMaxSteps; st++) song.master_movements[p][st] = old.master_movements[p][st];
    }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    for (int v = 0; v < kVoiceTracks - 1; v++) song.voice_modes[v] = old.voice_modes[v];
    song.volume = old.volume;
    song.echo_time = old.echo_time;
    song.mutes = old.mutes;
    for (int st = 0; st < kMaxSteps; st++) song.mute_set[st] = old.mute_set[st], song.mute_on[st] = old.mute_on[st];
    to_v20(song);
    return true;
}

// Every older song: upgraded as far as version 18, then its settings to 0-32.
bool upgrade(const SongV18 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV2 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV3 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV4 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV5 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV6 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV7 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV8 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV9 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV10 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV11 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV12 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV13 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV15 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV16 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}
bool upgrade(const SongV17 &old, Song &song) {
    if (!upgrade18(old, song)) return false;
    to_v19(song);
    return true;
}

// Before version 19, DUREE went 1-10 (the drums and voices; the bass, pad and piano count as before), the drums' GAIN
// 0-10 and PAN +-5, the SON settings 0-10, the global effects 0-10 (FILTRE +-10), the volumes 0-10, the pans +-5.
void to_v19(Song &song) {
    auto scale = [](int8_t &v, int num, int den) {
        if (v == kNoMovement) return;
        const int x = int(v) * num;
        v = int8_t(x >= 0 ? (x + den / 2) / den : -((-x + den / 2) / den));
    };
    for (int t = 0; t < kTrackCount; t++) {
        const bool stretch = t == kDrums || is_voice(t);
        for (int r = 0; r < kRows; r++) {
            int8_t *params = song.params[t][r];
            if (stretch) scale(params[kLength], 32, 10);
            scale(params[kDrumGain], 32, 10);
            scale(params[kDrumPan], 16, 5);
            for (int st = 0; st < kMaxSteps; st++) {
                if (stretch) scale(song.movements[t][r][kLength][st], 32, 10);
                scale(song.movements[t][r][kDrumGain][st], 32, 10);
                scale(song.movements[t][r][kDrumPan][st], 16, 5);
            }
        }
        for (int k = 0; k < kSoundSettings; k++) scale(song.sounds[t][k], 32, 10);
        scale(song.track_volume[t], 32, 10);
        scale(song.track_pan[t], 16, 5);
        for (int st = 0; st < kMaxSteps; st++) {
            scale(song.volume_movements[t][st], 32, 10);
            scale(song.pan_movements[t][st], 16, 5);
        }
    }
    for (int p = kMasterFilter; p <= kMasterDub; p++) {
        const int num = p == kMasterFilter ? 16 : 32;
        scale(song.master[p], num, 10);
        for (int st = 0; st < kMaxSteps; st++) scale(song.master_movements[p][st], num, 10);
    }
    song.volume = uint8_t((song.volume * 32 + 5) / 10);
    to_v20(song);
}

// Before version 20 the voices' ENVERS was the whole track's (row 0): now each pad's, so each gets it.
void to_v20(Song &song) {
    for (int t : kVoiceTrack)
        for (int r = 1; r < kRows; r++) {
            song.params[t][r][kReverse] = song.params[t][0][kReverse];
            for (int st = 0; st < kMaxSteps; st++) song.movements[t][r][kReverse][st] = song.movements[t][0][kReverse][st];
        }
    song.version = kSongVersionV24;
}

int Groove::sound(int track, int k) const {
    return track < 0 || track >= kTrackCount || k < 0 || k >= kSoundSettings ? 0 : sound_[track][k];
}

void Groove::set_sound(int track, int k, int v) {
    if (track < 0 || track >= kTrackCount || k < 0 || k >= kSoundSettings) return;
    sound_[track][k] = int8_t(v < 0 && (k != 3 || (melodic_slot(track) < 0 && track != kVoice3)) ? 0 : v < -kSoundMax ? -kSoundMax : v > kSoundMax ? kSoundMax : v);   // (k 3: the bass's BALAYE, the LOOPER's ACCELERE, both ways)
}

// ---- ETIREMENT and TRANSPOSE: another sound in a recording's place (shapes.hpp) ----

// The recording itself, as when it was just made (main: its length 0 while it changes).
EASYDAW_SMALL_CODE void Groove::bare(int i, uint32_t frames) {
    const int v = i - kRows, l = v - kVoiceTracks;
    wear_on_[i] = 0, bared_[i] = true;
    volatile uint32_t &length = v < 0 ? sample_length_[i] : l < 0 ? voice_length_[v] : loop_length_[l];
    length = 0;
    made_[i] = frames;
    worn_[i] = made_frames(i);
    heard_pitch_[i] = v < 0 ? nullptr : l < 0 ? voice_pitch_[v] : loop_pitch_[l];
    heard_pitches_[i] = v < 0 ? 0 : l < 0 ? kVoicePitches : kLoopPitches;
    if (v < 0) drums_[i].set_sample(samples_[i], &sample_length_[i]), drums_over_[i].set_sample(samples_[i], &sample_length_[i]);
    if (v < 0) forget_hold(i);
    if (v == 0) for (int r = 0; r < kRows; r++) found_[r] = found_made_[r];
}

EASYDAW_SMALL_CODE void Groove::wear(int i, const float *x, uint32_t frames, float semitones, uint16_t *pitch) {
    wear_on_[i] = 0;
    const int v = i - kRows, l = v - kVoiceTracks;
    Wear &w = wear_[i];
    w = {x ? x : made_frames(i), x ? frames : made_[i], v < 0 ? nullptr : l < 0 ? voice_pitch_[v] : loop_pitch_[l],
         v < 0 ? 0u : l < 0 ? uint32_t(kVoicePitches) : uint32_t(kLoopPitches)};
    if (x && v >= 0 && pitch) {                        // ROBOT's: the recording's own, as far apart and as much higher
        const uint32_t n = wear_pitches(frames);
        const float back = float(made_[i]) / float(frames), up = enaga::dsp::semitones(-semitones);
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t at = uint32_t(float(k) * back);
            const float p = at < w.pitches ? float(w.pitch[at]) * up : 0.0f;
            pitch[k] = uint16_t(p > 65535.0f ? 65535.0f : p);
        }
        w.pitch = pitch, w.pitches = n;
    }
    wear_on_[i] = 1;                                   // (written last: the audio sees the rest with it)
    wear_any_ = 1;
}

// A track about to be computed: the sounds it is to play instead, once what plays the old ones is down to silence.
EASYDAW_STEP_CODE void Groove::take_worn(int track) {
    if (track != kDrums && !is_voice(track)) return;
    const int slot = track == kDrums ? -1 : voice_slot(track);
    bool more = false;
    for (int i = 0; i < kSounds; i++) {
        if (!wear_on_[i]) continue;
        const int v = i - kRows, mine = v < 0 ? -1 : v < kVoiceTracks ? v : voice_slot(kVoice3);
        if (mine != slot || !take_one(i, slot)) more = true;
    }
    if (!more) wear_any_ = 0;
}

// One of them (false: its voices are dipping, next job).
EASYDAW_STEP_CODE bool Groove::take_one(int i, int slot) {
    const int v = i - kRows, l = v - kVoiceTracks;
    const Wear w = wear_[i];
    // (pointers taken first: GCC bumps the address twice otherwise, tools/build.py)
    const float *volatile *const worn = worn_ + i;
    volatile uint8_t *const on = wear_on_ + i;
    const uint32_t made = *(made_ + i);
    const uint16_t **const pitch = heard_pitch_ + i;
    uint32_t *const pitches = heard_pitches_ + i;
    if (v < 0) {
        DrumVoice &d = drums_[i], &over = drums_over_[i];
        if (d.plays_sample()) d.choke();
        if (over.plays_sample()) over.choke();
        volatile uint32_t *const played = sample_length_ + i;
        forget_hold(i);
        d.set_sample(w.x, played), over.set_sample(w.x, played);
        *played = w.frames;
    } else {
        const float *const old = *worn;
        volatile uint32_t *const lengths = l < 0 ? voice_length_ : loop_length_;
        volatile uint32_t &length = *(lengths + (l < 0 ? v : l));
        bool wait = false;
        for (SliceVoice &p : voices_[slot])
            if (p.active() && p.data() == old && !p.dipped()) p.dip(), wait = true;
        if (wait) return false;
        const float scale = length > 1 ? float(w.frames) / float(length) : 1.0f;
        for (SliceVoice &p : voices_[slot]) if (p.active() && p.data() == old) p.wear(w.x, scale, w.pitch, w.pitches);
        length = w.frames;
        if (v == 0) {
            const float far = made > 1 ? float(w.frames) / float(made) : 1.0f;
            for (int r = 0; r < kRows; r++) found_[r] = uint32_t(float(found_made_[r]) * far);
            apply_cuts();
        }
    }
    *worn = w.x, *pitch = w.pitch, *pitches = w.pitches;
    *on = 0;
    return true;
}

bool Groove::plays(const float *x) const {
    for (int i = 0; i < kSounds; i++) if (worn_[i] == x || (wearing(i) && wear_[i].x == x)) return true;
    for (const auto &slot : voices_) for (const SliceVoice &p : slot) if (p.active() && p.data() == x) return true;
    return false;
}

void Groove::apply_cuts() {
    const uint32_t n = voice_length_[0];
    uint32_t before = 0;
    for (int r = 0; r < kRows; r++) {
        uint32_t at = split_cuts_[r] ? uint32_t(uint64_t(n) * uint32_t(split_cuts_[r] - 1) / 254u) : found_[r];
        if (r > 0 && at < before + 64) at = before + 64;   // in order, each a little at least
        if (n > 0 && at >= n) at = n - 1;
        slices_[0][r] = at;
        before = at;
    }
}

}  // namespace easydaw
