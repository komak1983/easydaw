    // ---- MODE SIMPLE (simon: a child on it, nothing to break): one key, one function; no menu; held, a STEP or CLR as in the whole app.
    // It is on when one of its own 16 songs is open (kSlots and on: folders J01 to J32), so the others can't be touched.
    // In: F4 held, the music stopped. Out: FUNC and F4 held together kSimpleOutMs. Kept when the power goes (JEU.BIN).
    // Included in EasyDaw (app.cpp).
    static constexpr int kKidFirst = kChainFirst + kChains * kChainSlots;   // (then the copies its 4 songs play)
    static bool simple() { return (slot() >= kSlots && slot() < kChainFirst) || slot() >= kKidFirst; }
    int simple_last_ = 0;                                  // the morceau open, 0 to 31; a song's copy open, the one before it
    int simple_now() const { return slot() >= kSlots && slot() < kChainFirst ? slot() - kSlots : simple_last_; }
    static constexpr uint32_t kSimpleOutMs = 3000;
    // 16 STEPs, 2 bars of 8 (clock_tempo): what goes with the STEPs starts twice as fast, to sound as in the whole app.
    static constexpr int kSimpleEcho = 36, kSimpleArp = 84, kSimpleTempoMin = 80;   // (80: a round of 6 s; the echoes know no clock under 40)
    bool simple_func_ = false, simple_f4_ = false, simple_used_ = false;
    uint32_t simple_out_at_ = 0, simple_seen_ = 0, simple_hello_ = 0;
    int simple_knob_ = 0;
    // CLR as in the whole app (simon: this mode may do less, never otherwise): done when let go; held long, or with a STEP, a pad or a
    // knob, it is about something else there, so nothing here.
    uint32_t simple_clr_ = 0, simple_clr_turned_ = 0;      // (CLR down since; a knob turned with it, when)
    bool simple_clr_used_ = false;
    bool simple_clr_with() { if (simple_clr_) simple_clr_used_ = true; return simple_clr_ != 0; }
    void simple_empty() { if (!tape_busy(ENAGA_KEY_CLR) && groove_.loop_length(selected_[kVoice3]) > 1) empty_loop(selected_[kVoice3]), tape_look_ = 0; }
    void simple_clr(bool down) {
        if (down && !simple_func_ && !on_chain() && mode_ == kPlaying) {   // a STEP or a pad held first: about it, as in the whole app
            if (step_held_ >= 0) { clr_step(); return; }
            if (track_ != kVoice3 && pad_held_row() >= 0) { clr_bank_ = -1, clr_pad(pad_held_row()); return; }
        }
        if (down) { simple_clr_ = simple_func_ ? 0 : now_ ? now_ : 1, simple_clr_used_ = false, simple_clr_knob_ = -1; return; }   // (FUNC + CLR undoes: never clears)
        const uint32_t since = simple_clr_;
        simple_clr_ = 0;
        if (!since || simple_clr_used_ || ready_on_) return;
        const bool tapes = mode_ == kPlaying && track_ == kVoice3;
        if (mode_ == kSongs && !on_chain()) {                  // the morceau chosen (as F4 in the whole app: asked first; simple_key answers)
            if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
            if (!simple_there()) { show_text("PLACE VIDE"); return; }
            song_cursor_ = kSlots + simple_at_, ask(kAskSlot);
            return;
        }
        if (!on_chain() && mode_ == kOverview) { show_text("CLR TENU + UN BOUTON"); return; }
        if (!on_chain() && mode_ == kTrack && one_drum() && own_drum(selected_[kDrums])) {   // F8, a pad with the child's own sound: the kit's again
            const int row = selected_[kDrums];
            const uint32_t had = groove_.made_length(row);
            put_drum(row, 0), drum_done(row, had);
            show_text("SON D'ORIGINE");
            return;
        }
        if (!on_chain() && mode_ == kTrack && one_drum()) { show_text("RIEN A EFFACER"); return; }
        if (!on_chain() && mode_ != kPlaying) return;
        if (now_ - since >= kLongMs && !tapes) { show_text("APPUI PLUS COURT"); return; }   // (the song: a place at a time)
        if (on_chain()) chain_clr_once();
        else if (tapes) simple_empty();
        else clr_bank_ = -1, picked_ = -1, clr_once();     // the line shown (FUNC + CLR brings it back)
    }

#include "simple_song.inc"
    // The question answered yes: that morceau goes. (The songs play copies of it: they stay.)
    void simple_delete() {
        const int which = kSlots + simple_at_;
        if (copy_busy()) return;
        if (which == slot()) in_place_ = -1;
        simple_song_[which - kSlots] = false, simple_icon_[which - kSlots] = 0;
        simple_copied_ = false;
        delete_slot(which);
        if (which == slot()) simple_none_ = true;
        show_text("MORCEAU EFFACE");
        save_simple(true, simple_now(), simple_icon_);
    }
    void simple_enter() {
        if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
        leave_sampling();
        simple_song_off(true);
        const int last = load_simple(nullptr);
        simple_hello_ = now_ + 6000;
        simple_used_ = true;                               // (F4 let go: nothing more)
        choose_slot(kSlots + last);
    }
    void simple_leave() {
        tape_finish();
        leave_sampling();
        simple_song_off(true);
        const int last = load_last_slot();
        save_simple(false, simple_now(), simple_icon_);
        func_ = false, func_used_ = key_long_[ENAGA_KEY_F4] = true, func_since_ = now_;   // (FUNC, F4 let go: nothing more)
        choose_slot(last < 0 ? 0 : last);
    }
    // A-D: 4 settings a sound, each heard alone; > DELAI on C (the drums: B). GLOBAL: FILTRE DUB PEIGNE where they are, TRITURE.
    int simple_target(int k) const {
        if (song_owner()) { static const int8_t kSong[4] = {kMasterFilter, kMasterDub, kMasterStutter, kMasterCrush}; return kSong[k]; }
        const int kind = groove_.kind(track_);
        if (kind == kPad) { static const int8_t kSoft[4] = {kChopT, 6, 5, 39}; return kSoft[k]; }              // HACHE VAGUE REVERB DURETE, VAGUE and DURETE where the whole app has them (simon: brightness, no filter, echo nor arpeggio)
        if (kind == kDrums && (k == 1 || k == 2)) return k == 1 ? 1 : start_knob(track_, 2);                    // > DELAI; TENSION on C, as in the whole app
        if (k == 2) return kind == kBass ? 2 : 1;                                                               // > DELAI; the bass: DUREE (simon)
        if (kind == kVoice3) return k == 0 ? int(kFreqT) : k == 1 ? 6 : voice_star<Groove>(kind);                // FILTRE ROBOT - SCRATCH
        if (kind == kVoice2) return k == 0 ? int(kFreqT) : k == 1 ? 6 : voice_star<Groove>(kind);                // FILTRE GRAIN - SCRATCH
        if (kind == kVoice) return k == 0 ? 0 : k == 1 ? 7 : voice_star<Groove>(kind);                          // HAUTEUR ROBOT - SCRATCH
        if (kind == kDrums) return k == 0 ? int(kFreqT) : 6;                                                    // FILTRE - - CRUNCH
        if (kind == kPiano && (k == 1 || k == 3)) return k == 1 ? 9 : 7;                                        // RELACHE (simon: rather than TREMOLO), ARPEGE
        return start_knob(track_, k);
    }
    const char *simple_name(int k) {
        const int t = simple_target(k);
        if (length_target(t)) return "DUREE";
        if (!song_owner() && track_ == kVoice && k == 0) return "HAUTEUR";
        return target_name(t);
    }
    // Never a range that silences or shouts: the ends of some knobs are left to the whole app.
    void simple_range(int k, int *lo, int *hi) const {
        const int t = simple_target(k);
        target_range(t, lo, hi);
        const auto within = [&](int a, int b) { if (*lo < a) *lo = a; if (*hi > b) *hi = b; };
        if (song_owner()) { if (t == kMasterFilter) within(-44, 44); if (t == kMasterCrush) within(-90, 90); return; }
        if (t == kFreqT || t == 3) within(*lo < 0 ? -44 : 40, *lo < 0 ? 44 : 127);
        else if (t == kChopT) within(0, 127);
        else if (t == 0) within(-12, 12);
        else if (length_target(t)) within(-8, 8);          // (2 STEPs either way)
        else if (t == 1 || t == 5) within(0, 90);
        else if (track_ == kDrums && t == 6) within(0, 127);   // (CRUNCH: the kit's goes under each drum's own, where there is nothing: not a sound changed on the left)
    }
    // What moves behind a knob, one track at a time (simon): a filter being closed has its peak (wide open, none: the sound as made);
    // KEY's grains, the more of them, the more scattered, so softer, and always a little FLOU; a bass and a pad
    // without what their knobs no longer turn; the arpeggio's speed.
    static constexpr int kSimplePeak = 60, kSimpleBlur = 24;
    int simple_next_ = 0;
    void simple_param(int t, int p, int v) { for (int r = 0; r < kRows; r++) if (groove_.param(t, r, p) != v) groove_.set_param(t, r, p, v); }
    // A track's FILTRE, one knob as GLOBAL's (simon): the highs cut to the left, nothing in the middle, the lows cut to the right. In the
    // song it is the whole app's FILTRE and TYPE FILTRE: LP24 as ever, HP24 on the right. Here from 0: how far the cutoff is moved.
    static constexpr int kSimplePeakLows = 20;             // (a high-pass's peak swells what it is about to take away: hardly any)
    bool simple_filter(int k) const { const int t = song_owner() ? -1 : simple_target(k); return t == kFreqT || t == 3; }
    int filter_most(int t) const { return melodic_slot(t) >= 0 ? kParamMax[kFilter] : int(kSoundMax); }
    int filter_far(int t, bool lows) const { const int most = filter_most(t); return !lows ? most - 40 : groove_.kind(t) == kBass ? most * 42 / 100 : most * 55 / 100; }
    int filter_at(int t) const {
        const int v = melodic_slot(t) >= 0 ? groove_.param(t, 0, kFilter) : groove_.strip_get(t, Groove::kFreq);
        return filter_family(groove_.strip_get(t, Groove::kLowCut)) == 2 ? v : v - filter_most(t);
    }
    void filter_put(int t, int at) {
        const int low = -filter_far(t, false), high = filter_far(t, true);
        at = at < low ? low : at > high ? high : at;
        const bool was = filter_family(groove_.strip_get(t, Groove::kLowCut)) == 2, lows = at > 0 || (at == 0 && was);   // (0: the side it comes from, both let all through)
        const int v = lows ? at : at + filter_most(t);
        if (lows != was) groove_.set_strip(t, Groove::kLowCut, lows ? 127 : 0);
        if (melodic_slot(t) >= 0) simple_param(t, kFilter, v); else groove_.set_strip(t, Groove::kFreq, v);
        simple_follow(t);
    }
    // As it plays now, its automation included (`t`: the track open): the cutoff, its TYPE and its peak are written together.
    int filter_hand_ = 0;                                  // the hand's, while it is being recorded
    bool filter_held(int t) const { for (const Lane &l : lanes_) if (l.active && l.kind == kLaneStrip && l.track == t && l.k == Groove::kLowCut) return true; return false; }
    int filter_now(int t) const {
        if (filter_held(t)) return filter_hand_;
        const int v = melodic_slot(t) >= 0 ? value_now(selected_[t], kFilter) : groove_.strip_now(t, Groove::kFreq);
        return filter_family(groove_.strip_now(t, Groove::kLowCut)) == 2 ? v : v - filter_most(t);
    }
    bool filter_moving(int t) const { return groove_.strip_moving(t, Groove::kLowCut) || (melodic_slot(t) >= 0 ? moving(kFilter) : groove_.strip_moving(t, Groove::kFreq)); }
    void filter_still(int t) {                             // its automation gone
        for (int k : {int(Groove::kLowCut), int(Groove::kLowReso), int(Groove::kFreq)}) groove_.clear_strip_movements(t, k);
        if (melodic_slot(t) >= 0) clear_moves(kFilter);
    }
    void rec_strip(int t, int k, int v) {                  // REC: that value on the step playing, and the next ones (hold_recording_touches)
        const int step = groove_.rec_lane(t, strip_lane(t, k));
        if (step < 0) return;
        Lane &l = lane_touch(kLaneStrip, t, 0, k, v, step);
        record_lane(l, step), l.value = v, groove_.record_strip(t, k, step, v);
    }
    void rec_param(int p, int v) {
        const bool exact = exact_turn_;
        exact_turn_ = true;
        turn(p, 0, "", false), turn(p, v - touch_[p].value, "", false);
        exact_turn_ = exact;
    }
    void filter_turn(int t, int delta) {
        const bool rec = simple_writes();
        const int was = rec ? filter_now(t) : filter_at(t);
        if (fast_ < 3) fast_ = 3;
        int at = was + delta * accel(filter_far(t, false) + filter_far(t, true));
        if ((was < 0 && at > 0) || (was > 0 && at < 0)) at = 0;   // (the middle is never jumped over)
        if (rec) {
            const int low = -filter_far(t, false), high = filter_far(t, true);
            at = at < low ? low : at > high ? high : at;
            const bool lows = at > 0 || (at == 0 && was > 0);
            const int v = lows ? at : at + filter_most(t);
            rec_strip(t, Groove::kLowCut, lows ? 127 : 0);
            rec_strip(t, Groove::kLowReso, at < 0 ? kSimplePeak : at > 0 ? kSimplePeakLows : 0);
            if (melodic_slot(t) >= 0) rec_param(kFilter, v); else rec_strip(t, Groove::kFreq, v);
            filter_hand_ = at;
            return;
        }
        filter_put(t, at);
    }
    bool simple_writes() const { return recording_ && song_clock_.running() && groove_.master_playhead() >= 0; }
    // Knob k's automation (4: the volume). KEY's GRAIN scatters them too (simple_follow): both together.
    bool simple_grain(int k) const { return !song_owner() && track_ == kVoice2 && k == 1; }
    bool simple_moving(int k) const { return k == 4 ? !song_owner() && groove_.mix_moving(track_, kMixVolume) : simple_filter(k) ? filter_moving(track_) : target_moving(simple_target(k)); }
    void simple_still(int k) {
        if (k == 4) groove_.clear_mix_movements(track_, kMixVolume);
        else if (simple_filter(k)) filter_still(track_);
        else target_clear(simple_target(k), false);
        if (simple_grain(k)) clear_moves(kFx2);
    }
    // CLR held and a knob turned, as in the whole app: its automation goes, the setting stays (FUNC + CLR brings it back).
    int simple_clr_knob_ = -1;
    void simple_clr_turn(int k) {
        if (simple_clr_knob_ == k) return;
        simple_clr_knob_ = k, simple_seen_ = 0;
        if (on_chain() || (mode_ != kPlaying && mode_ != kOverview)) return;
        if (!simple_moving(k)) { show_text("PAS D'AUTOMATION ICI"); return; }
        clearing("", "", [&]() { simple_still(k); });
    }
    void simple_follow(int t) {
        const int kind = groove_.kind(t);
        if (filter_at(t) > filter_far(t, true)) groove_.set_strip(t, Groove::kLowCut, 0);   // (a setting put back as made: open, never shut)
        const int at = filter_at(t);
        if (const int peak = at < 0 ? kSimplePeak : at > 0 ? kSimplePeakLows : 0; groove_.strip_get(t, Groove::kLowReso) != peak) groove_.set_strip(t, Groove::kLowReso, peak);
        if (kind == kBass || kind == kPad) simple_param(t, kEcho, 0);
        if (kind == kPad) simple_param(t, kFx2, 0), simple_param(t, kFilter, kParamMax[kFilter]);
        if (kind == kPiano) simple_param(t, kFx1, 0);      // (TREMOLO, no longer on a knob)
        if (is_voice(t)) for (int k = 0; k < kRows * 8; k++) if (groove_.strip_get(t, Groove::kPadOwn + k)) groove_.set_strip(t, Groove::kPadOwn + k, 0);   // (a pad's own, set while it was held)
        if (kind == kPiano && groove_.strip_get(t, Groove::kArpSpeed) != kSimpleArp) groove_.set_strip(t, Groove::kArpSpeed, kSimpleArp);
        if (kind == kVoice2) simple_param(t, kReverb, kSimpleBlur), simple_param(t, kFx2, groove_.param(t, 0, kFx1) / 2);
    }
    // F8 on KEY (simon): its sound, as in the whole app: B DEBUT, C FIN, D HAUTEUR (here by semitones, the 8 pads together), and ENVERS on A,
    // where VOLUME is there (VALUE has it). Never silent: at least kSimpleHeard of it left, or an eighth of a shorter one.
    static constexpr int kSimpleSound[4] = {kReverse, kStart, kEnd, kPitch};
    static constexpr const char *kSimpleSoundName[4] = {"ENVERS", "DEBUT", "FIN", "HAUTEUR"};
    static constexpr uint32_t kSimpleHeard = ENAGA_SAMPLE_RATE / 10;
    bool simple_sound_page() const { return mode_ == kTrack && track_ == kVoice2; }
    int simple_least() const {                             // the least between DEBUT and FIN, in their 254ths
        const uint32_t n = groove_.voice_length(voice_slot(kVoice2)), whole = 2 * kFineMax;
        const uint32_t least = n > 1 ? (kSimpleHeard * whole + n - 1) / n : whole;
        return int(least < 4 ? 4 : least > whole / 8 ? whole / 8 : least);
    }
    void simple_sound_set(int k, int v) {
        const int p = kSimpleSound[k];
        if (k == 0) v = v > 0;
        else if (k == 1) { const int most = groove_.param(kVoice2, 0, kEnd) - simple_least(); v = v > most ? most : v; }
        else if (k == 2) { const int least = groove_.param(kVoice2, 0, kStart) + simple_least(); v = v < least ? least : v; }
        else v = v < -12 ? -12 : v > 12 ? 12 : v;
        simple_param(kVoice2, p, v < kParamMin[p] ? kParamMin[p] : v > kParamMax[p] ? kParamMax[p] : v);
    }
    void simple_sound_turn(int k, int delta) {
        const int p = kSimpleSound[k];
        simple_sound_set(k, k == 0 ? delta > 0 : groove_.param(kVoice2, 0, p) + (k == 3 ? delta : delta * accel(2 * kFineMax)));
    }
    void draw_simple_sound(enaga::Canvas &canvas) {
        const float *data = nullptr;
        uint32_t n = 0;
        canvas.rect(0, 12, 128, 116, 0), canvas.rect(0, 12, 128, 10, 15);
        say_mid(canvas, 64, 14, "LE SON", 0);
        if (!pad_sound(kVoice2, 0, &data, &n)) return;
        for (int k = 0; k < 4; k++) {
            const int y = 26 + k * 11, v = groove_.param(kVoice2, 0, kSimpleSound[k]);
            const char letter[2] = {char('A' + k), 0};
            canvas.rect(0, y - 1, 9, 9, 15);
            say(canvas, 2, y, letter, 0);
            named(canvas, 11, y, kSimpleSoundName[k], 15);
            char text[16];
            if (k == 0) { say_right(canvas, 128, y, v ? "OUI" : "NON", 15); continue; }
            if (k < 3) seconds(text, kVoice2, 0, v, n); else label(text, "", v, true);
            const int most = k < 3 ? int(kFineMax) : 12;
            canvas.rect(62, y + 2, 26, 3, 3);
            canvas.rect(62 + (v + most) * 25 / (2 * most), y + 1, 1, 5, 15);
            say_right(canvas, 128, y, text, 15);
        }
        uint32_t from = 0, to = 0;
        pad_span(kVoice2, 0, -1, n, &from, &to);
        const int a = int(uint64_t(from) * 124 / n), b = int(uint64_t(to) * 124 / n);
        draw_wave(canvas, 0, 79, data, n, 15, a, b);
        canvas.rect(2 + (a > 123 ? 123 : a), 77, 1, 26, 15);      // where it starts: a bar
        if (groove_.param(kVoice2, 0, kReverse)) say(canvas, 58, 70, "<<", 15);   // (as in the whole app)
        if (now_ < show_until_) say(canvas, 2, 115, shown_, 15); else say(canvas, 2, 108, "PADS: ECOUTE", 9), say(canvas, 2, 118, "OK: SORTIE", 9);
    }
    void simple_octave(int by) {                           // the black keys, as in the whole app; the drums and the LOOPER have none
        if (mode_ == kOverview) trk_with(), trk_choose();
        if ((mode_ != kPlaying && mode_ != kTrack && mode_ != kOverview) || track_ == kDrums || track_ == kVoice3) return;
        groove_.set_octave(track_, groove_.octave(track_) + by);
        if (mode_ == kOverview) say_octave(); else show_value("OCTAVE", groove_.octave(track_), true);
        simple_seen_ = 0;
    }
    void draw_simple_octave(enaga::Canvas &canvas) {       // the octave between its two keys, as in the whole app
        const int o = groove_.octave(track_);
        if (is_voice(track_)) return;                      // (said at the top: the line says REC there)
        canvas.rect(90, 94, 38, 10, 0);
        for (int i = 0; i < 5; i++) {
            const int half = i < 3 ? i : 2;
            canvas.rect(92 + i, 98 - half, 1, 2 * half + 1, o > -kPageMax ? 13 : 4);
            canvas.rect(126 - i, 98 - half, 1, 2 * half + 1, o < kPageMax ? 13 : 4);
        }
        const char says[3] = {o > 0 ? '+' : o < 0 ? '-' : '0', char(o ? '0' + (o < 0 ? -o : o) : 0), 0};
        say_mid(canvas, 109, 95, says, o ? 15 : 9);
    }
    void simple_turn(int encoder, int delta) {
        if (simple_clr_with()) { simple_clr_turned_ = now_ ? now_ : 1, simple_clr_turn(encoder); return; }
        if (simple_clr_turned_ && now_ - simple_clr_turned_ < kClrAfterMs) return;   // (the hand still going, CLR just let go)
        simple_clr_turned_ = 0;
        if (simple_func_) simple_used_ = true;             // (FUNC let go: nothing said)
        if (mode_ == kHelp) { if (encoder == 4) set_language(!english()); return; }
        if (step_held_ >= 0 && !simple_func_) {
            if (no_note_held()) return;
            if (encoder == 4) turn(kVelocity, delta, "FORCE", false), say_step(kVelocity); else show_text("LACHE LE STEP D'ABORD");
            return;
        }
        if (on_chain()) { simple_song_turn(encoder, delta); return; }
        if (simple_func_ && encoder == 4) {                // FUNC + VALUE: the speed, on every screen, as in the whole app
            const int to = tempo_ + delta * tempo_fast();
            set_tempo(to < kSimpleTempoMin ? kSimpleTempoMin : to > 180 ? 180 : to);
            tempo_until_ = now_ + 2000;
            return;
        }
        if (mode_ == kSongs && encoder == 4) {             // VALUE: the icon of the one chosen, as in the whole app
            if (!simple_there() && kSlots + simple_at_ != slot()) { show_text("PLACE VIDE"); return; }
            uint8_t &icon = simple_icon_[simple_at_];
            icon = uint8_t((icon + kKidDrawings + (delta > 0 ? 1 : -1)) % kKidDrawings);
            keep_small(kSmallSimple);
            return;
        }
        if (simple_sound_page() && encoder < 4) { simple_push_ = -1, simple_sound_turn(encoder, delta); return; }
        if (mode_ != kPlaying && mode_ != kOverview && !simple_sound_page()) return;
        const bool gone = !simple_writes() && simple_moving(encoder);
        if (simple_writes() || gone) pass_begin(), pass_at_ = now_;
        if (gone) end_touches(), simple_still(encoder);    // REC off, a knob that moved by itself is the hand's again (FUNC + CLR: both back)
        if (encoder == 4 && song_owner()) {                // (AMPLITUDE AUTO there in the whole app: nothing here)
        } else if (encoder == 4) {                         // the track's volume, never louder than as made
            mix_turn(kMixVolume, delta);
            fast_ = 1, full_ = false;                      // (put back by just so much: turned fast, it went down to 0, simon)
            const int v = simple_writes() && mix_touch_[kMixVolume].active ? mix_touch_[kMixVolume].value : groove_.mix(track_, kMixVolume);
            if (v > kSimpleVolume) mix_turn(kMixVolume, kSimpleVolume - v);
        } else if (simple_filter(encoder)) {
            simple_push_ = -1;
            filter_turn(track_, delta);
            simple_knob_ = encoder, simple_seen_ = now_ + 1300;
        } else {
            const int t = simple_target(encoder);
            simple_push_ = -1;                             // (turned while pushed: only turned)
            int lo, hi;
            simple_range(encoder, &lo, &hi);
            // A wide setting goes 3 a detent at least: from one end to the other in two turns of the hand (simon: slow, late; most start at 0, where nothing is heard yet).
            if (hi - lo >= 60 && fast_ < 3 && !scratch_target(t)) fast_ = 3;
            target_turn(t, delta);
            const int v = target_value(t);
            if (v < lo || v > hi) {
                const int by = fast_;
                const bool full = full_;
                fast_ = 1, full_ = false, exact_turn_ = true;
                target_turn(t, (v < lo ? lo : hi) - v);
                fast_ = by, full_ = full, exact_turn_ = false;
            }
            if (simple_grain(encoder) && simple_writes()) rec_param(kFx2, touch_[kFx1].value / 2);
            simple_knob_ = encoder, simple_seen_ = now_ + 1300;
        }
        if (gone) show_text("$  EFFACEE");
    }
    static constexpr int kSimpleVolume = 80;
    // The journal: as the whole app's E lines, then the track, what the knob sets and where it is now, and how late the hand was followed (ms).
    void log_simple(int encoder, int delta, const KnobTurn &turn) {
        const uint32_t gap = turn.gap;
        lg("E", int(turn.at)), lg(" m", int(mode_)), lg(" ", encoder), lg(" ", delta), lg(">", delta), lg(" ", int(gap > 99999 ? 99999 : gap)), lg(" x", turn.full ? 99 : turn.by);
        int shown = 0;                                     // (TRK 1 to 7 as on the unit; 0: GLOBAL)
        for (int i = 0; i < kTrackCount && !song_owner(); i++) if (kTrackOrder[i] == track_) shown = i + 1;
        lg(" T", shown);
        if (encoder < 4 && simple_sound_page()) lg(" S", encoder), lg("=", groove_.param(kVoice2, 0, kSimpleSound[encoder]));
        else if (encoder < 4) lg(" ", simple_target(encoder)), lg("=", target_value(simple_target(encoder)));
        lg(" +", int(enaga::event_ms() - turn.at)), lg_end();
    }

    void simple_sound(int by) {                            // the next kit, or instrument of the track's family: loaded and heard at once
        if (one_drum()) { instru_key(by > 0 ? ENAGA_KEY_DOWN : ENAGA_KEY_UP); return; }   // (a pad touched: that drum alone, as in the whole app; simon, 26 Dec)
        if (track_ == kDrums) { choose((groove_.instrument(kDrums) + by + kKitCount) % kKitCount); return; }
        const int kind = groove_.kind(track_), n = kInstrumentCount[kind];
        instru_cursor_ = instru_of(kind, (groove_.instrument(track_) + by + n) % n);
        instru_key(ENAGA_KEY_OK);
    }
    // ---- TRK 7, a cassette (simon): the 2 bars go round, a pad held records on its own over what was there, let go it plays.
    int tape_row_ = -1;
    uint32_t tape_since_ = 0;
    static constexpr uint32_t kTapeTap = 200;          // shorter: only chosen, nothing recorded
    void tape_press(int row, int velocity) {
        if (up_held_[row] && tape_row_ == row) { up_held_[row] = false; return; }   // (a pad lands in two goes)
        if (simple_song_plays("STOP, PUIS TIENS PAD")) return;
        tape_off(), keep_all();
        pad_hit_at_[row] = enaga::event_ms(), pad_hit_vel_[row] = velocity;
        pad_down_[row] = true, pad_track_[row] = kVoice3;
        selected_[kVoice3] = tape_row_ = row, tape_since_ = now_;
        open_mic();
        if (song_clock_.running()) tape_go(row); else simple_play();
    }
    void tape_off(bool keep = true) {
        if (tape_row_ < 0) return;
        tape_row_ = -1;
        takes_.tape_end(keep && now_ - tape_since_ >= kTapeTap);
        tape_look_ = 0;
    }
    // Put in place a little an update (Takes::put_some): what needs the loops or the recorder waits for it, half a second at most.
    static constexpr int kTapeUndo = 1000, kTapeRedo = 1001;   // (no keys: the two gestures, once the take is in its place)
    int tape_then_ = -1;
    bool tape_busy(int key) {
        tape_off();
        if (takes_.on()) tape_then_ = key;
        return takes_.on();
    }
    void tape_finish() {                               // all of it now: the music stopped first, the processor free
        tape_off();
        tape_then_ = -1;
        if (takes_.on()) song_clock_.stop(), takes_.finish();
    }
    // How loud each pad's tape is along the 16 STEPs: a little a frame, off its loop.
    static constexpr int kTapeWide = 64;
    uint8_t tape_wave_[kRows][kTapeWide] = {};
    int tape_look_ = 0;
    void look_tapes() {
        for (int k = 0; k < 24; k++, tape_look_ = (tape_look_ + 1) % (kRows * kTapeWide)) {
            const int row = (selected_[kVoice3] + tape_look_ / kTapeWide) % kRows, x = tape_look_ % kTapeWide;
            if (row == tape_row_ || (takes_.on() && row == takes_.row())) continue;
            const uint32_t n = groove_.loop_length(row), part = n / kTapeWide;
            float most = 0.0f;
            if (n > 1) for (uint32_t i = 0; i < 48; i++) { const float v = groove_.loop_frames(row)[part * uint32_t(x) + part * i / 48], a = v < 0.0f ? -v : v; most = a > most ? a : most; }
            tape_wave_[row][x] = uint8_t(most > 1.0f ? 9 : most * 9.0f + 0.7f);
        }
    }
    void draw_tapes(enaga::Canvas &canvas) {
        look_tapes();
        const int top = row_top(), high = row_high();
        const bool playing = song_clock_.running();
        const double tick = double(song_clock_.state().position) / (double(enaga::clock::sixteenth_ticks) * kSteps);
        const int head = playing ? int((tick - double(int(tick))) * kTapeWide) & (kTapeWide - 1) : -1;
        if (head >= 0 && tape_row_ >= 0 && takes_.state() == Takes::kTape) {
            const float v = takes_.level() * 12.0f;
            tape_wave_[tape_row_][head] = uint8_t(v > 9.0f ? 9.0f : v + 0.7f);
        }
        for (int r = 0; r < kRows; r++) {
            const int y = top + r * high, mid = y + high / 2 - 1;
            const bool here = r == selected_[kVoice3], on = r == tape_row_;
            if (here) canvas.rect(0, y - 1, 128, high, 3);
            for (int x = 0; x < kTapeWide; x++) {
                const int h = tape_wave_[r][x] * (high - 2) / 9;
                if (h > 1) canvas.rect(2 * x, mid - h / 2, 2, h, on ? 15 : here ? 13 : 9);
                else if (x % 8 == 3) canvas.rect(2 * x, mid, 2, 1, here ? 7 : 4);
            }
            if (r == 3) render_pending();
        }
        if (head >= 0) canvas.rect(2 * head, top - 1, 1, kRows * high, 15);
    }

    // ---- The drums' own sounds, a game (simon): REC held, the pad chosen; 1 2 3 4, then the sound in the window, just after. It is put in
    // place by itself (its start, its end); too soon or too late, the pad keeps the sound it had. The count's ticks are over before the
    // microphone is listened to.
    enum : int { kGameOff, kGameCount, kGameWon, kGameEarly, kGameLate, kGameNothing };
    static constexpr int kGameBeat = 600, kGameFrom = 2040;                // ms: a beat; when listening begins, after the 1
    static constexpr uint32_t kGameFrames = 72000, kGameOpen = 17280, kGameShut = 46080, kGameSoon = 7200, kGameLong = 34560;   // the window, in what is recorded
    int game_ = kGameOff, game_beat_ = -1, game_row_ = 0, game_drawn_ = 0;
    uint32_t game_at_ = 0;
    bool game_armed_ = false;
    uint8_t game_wave_[128] = {};
    void game_start() {
        simple_stop();
        keep_all();
        open_mic();
        for (uint8_t &w : game_wave_) w = 0;
        game_ = kGameCount, game_beat_ = -1, game_drawn_ = 0, game_armed_ = false;
        game_row_ = selected_[kDrums];
        game_at_ = enaga::ms() + 500;
        mode_ = kChoosePad;
    }
    void watch_game() {
        if (game_ == kGameOff) return;
        if (mode_ != kChoosePad) {
            if (game_ == kGameCount && game_armed_) recorder_.cancel();
            game_ = kGameOff;
            return;
        }
        if (game_ != kGameCount) return;
        const int at = int32_t(enaga::ms() - game_at_), beat = at < 0 ? -1 : at / kGameBeat;
        if (beat != game_beat_ && beat < 4) groove_.hit(kDrums, 3, 45), groove_.release(kDrums, 3);
        game_beat_ = beat;
        if (!game_armed_ && at >= kGameFrom) recorder_.arm(kGameFrames, 0xffffffffu, true), game_armed_ = true;
        if (game_armed_ && recorder_.state() == Recorder::kDone) game_judge();
    }
    void game_judge() {
        const float *const x = recorder_.data();
        const uint32_t n = recorder_.length(), each = n / 128;
        for (int i = 0; i < 128; i++) {
            float most = 0.0f;
            for (uint32_t k = 0; k < each; k += 6) { const float v = x[uint32_t(i) * each + k], a = v < 0.0f ? -v : v; most = a > most ? a : most; }
            game_wave_[i] = game_high(most);
        }
        render_pending();
        if (!recorder_.heard()) { game_ = kGameNothing; return; }
        const uint32_t from = sound_start(x, n, true);
        if (from + kGameSoon < kGameOpen || from >= kGameShut) { game_ = from >= kGameShut ? kGameLate : kGameEarly; return; }
        const int row = game_row_;
        const uint32_t had = own_drum(row) ? kDrumGone : 0;
        groove_.set_sample_length(row, 0);
        shapes_.reset(row);
        drum_whole(row);
        const uint32_t kept = trim(x + from, n - from < kGameLong ? n - from : kGameLong, groove_.sample_frames(row), kRecordMaxFrames);
        groove_.set_sample_length(row, kept);
        game_ = kGameWon;
        keep_sound(sound_file_name(row), groove_.sample_frames(row), kept);
        groove_.hit(kDrums, row, 90);                      // hear it
        drum_done(row, had);
    }
    static uint8_t game_high(float v) { v = v * 22.0f + 0.6f; return uint8_t(v > 21.0f ? 21.0f : v); }
    void game_key(int key) {
        if (game_ != kGameCount && key == ENAGA_KEY_F2) { game_start(); return; }
        mode_ = kPlaying;
        if (key == ENAGA_KEY_F5) simple_play();
        if (key != ENAGA_KEY_CLR || !own_drum(game_row_)) return;
        const uint32_t had = groove_.made_length(game_row_);   // CLR: the kit's drum again (REC held, then CLR: as in the whole app)
        put_drum(game_row_, 0);
        drum_done(game_row_, had);
        show_text("SON D'ORIGINE");
    }
    bool own_drum(int row) const { return groove_.made_length(row) > 0; }
    // A pad's own sound taken away or given back: its frames stay where they are, only their number says it is there.
    void put_drum(int row, uint32_t n) {
        groove_.set_sample_length(row, 0);
        shapes_.reset(row);
        drum_whole(row);
        groove_.set_sample_length(row, n);
        keeper_.mark(sound_file_name(row), n ? groove_.sample_frames(row) : nullptr, n);
        groove_.hit(kDrums, row, 80);
    }
    // FUNC + CLR, just after a pad's sound changed: as it was (over another of the child's own, the first is gone: nothing undone).
    static constexpr uint32_t kDrumGone = 0xffffffffu;
    int drum_undo_ = -1;
    uint32_t drum_had_ = 0, drum_changes_ = 0;
    void drum_done(int row, uint32_t had) { check_history(true), drum_undo_ = row, drum_had_ = had, drum_changes_ = changes_; }
    bool undo_drum() {
        check_history(true);
        const int row = drum_undo_;
        drum_undo_ = -1;
        if (row < 0 || drum_changes_ != changes_) return false;
        if (drum_had_ == kDrumGone) { show_text("RIEN A ANNULER"); return true; }
        put_drum(row, drum_had_);
        show_text(drum_had_ ? "TON SON" : "SON D'ORIGINE");
        return true;
    }
    void draw_game(enaga::Canvas &canvas) {
        canvas.clear();
        canvas.rect(0, 0, 128, 11, 15);
        icon(canvas, 2, 0, track_icon(kDrums), kIconSize, 0);
        say(canvas, 16, 2, "TON SON", 0);
        char pad[8];
        label(pad, "PAD ", game_row_ + 1, false);
        say_right(canvas, 126, 2, pad, 0);
        const int at = int32_t(enaga::ms() - game_at_);
        for (int i = 0; i < 4; i++) {
            const int x = 14 + i * 26;
            const bool on = game_ != kGameCount || at >= i * kGameBeat;
            canvas.rect(x, 18, 22, 20, on ? 15 : 5);
            if (!on) canvas.rect(x + 1, 19, 20, 18, 0);
            const char c[2] = {char('1' + i), 0};
            big_text(canvas, x + 6, 21, c, on ? 0 : 7, 2);
        }
        constexpr int y = 46, h = 44, x0 = int(kGameOpen * 128 / kGameFrames), x1 = int(kGameShut * 128 / kGameFrames);
        canvas.rect(0, y, 128, h, 2), canvas.rect(x0, y, x1 - x0, h, 0);
        canvas.rect(x0, y - 3, 2, h + 6, 15), canvas.rect(x1 - 2, y - 3, 2, h + 6, 15);
        for (int e = 0; e < 2; e++) canvas.rect(x0, e ? y + h + 1 : y - 3, 7, 2, 15), canvas.rect(x1 - 7, e ? y + h + 1 : y - 3, 7, 2, 15);
        const int head = game_ != kGameCount ? 128 : at < kGameFrom ? 0 : (at - kGameFrom) * 48 * 128 / int(kGameFrames);
        if (game_ == kGameCount) for (; game_drawn_ < head && game_drawn_ < 128; game_drawn_++) game_wave_[game_drawn_] = game_high(recorder_.level());
        const uint8_t ink = game_ == kGameCount || game_ == kGameWon ? 15 : 9;
        for (int i = 0; i < head && i < 128; i++) canvas.rect(i, y + h / 2 - game_wave_[i], 1, 1 + 2 * game_wave_[i], ink);
        if (game_ == kGameCount) {
            canvas.rect(head > 126 ? 126 : head, y, 2, h, 15);
            if (at >= kGameBeat * 4) { say_mid(canvas, 64, 105, "A TOI !", 15); return; }
            if (at < kGameFrom) say_mid(canvas, (x0 + x1) / 2, y + 18, "ICI", 9);
            say_mid(canvas, 64, 95, "PREPARE-TOI", 15);
            say_mid(canvas, 64, 105, !mic_inside_ ? "BRANCHE UN CASQUE" : "FAIS TON SON A 5", mic_inside_ ? 9 : 15);
            if (own_drum(game_row_)) say_mid(canvas, 64, 118, "CLR: SON D'ORIGINE", 11);
        } else if (game_ == kGameWon) {
            big_text(canvas, 8, 98, tr("REUSSI !"), 15, 2);
            icon(canvas, 110, 97, small_icon("@smile"), 7, 15, 2);
            say(canvas, 2, 118, "PAD:JOUE  REC:ENCORE", 9);
        } else {
            say_mid(canvas, 64, 97, game_ == kGameEarly ? "TROP TOT" : game_ == kGameLate ? "TROP TARD" : mic_inside_ ? "JE N'ENTENDS RIEN" : "BRANCHE UN CASQUE", 11);
            say_mid(canvas, 64, 107, "RECOMMENCE !", 15);
            say_mid(canvas, 64, 118, "TOUCHE UN PAD", 9);
        }
    }
    // ---- SPLIT's voice shown as it comes, then its 8 pieces, one a pad (simon: only shown), until a key.
    bool simple_cuts_ = false, cuts_wait_ = false;
    int cuts_seen_ = 0;
    bool simple_split() const { return mode_ == kSampling && !taking_ && sample_row_ < 0 && sample_voice_ == kVoice; }
    void watch_cuts() {
        if (simple_split()) {
            if (!recorder_.heard() && recorder_.progress() < 0.02f) cuts_seen_ = 0;
            cuts_wait_ = simple_cuts_ = false;
        } else if (keeping_ && sample_row_ < 0 && sample_voice_ == kVoice) cuts_wait_ = true;
        else if (cuts_wait_) cuts_wait_ = false, cuts_seen_ = 0, simple_cuts_ = groove_.voice_length(0) > kRows * 16;
    }
    void draw_cuts(enaga::Canvas &canvas) {
        canvas.clear();
        canvas.rect(0, 0, 128, 11, 15);
        icon(canvas, 2, 0, track_icon(kVoice), kIconSize, 0);
        say(canvas, 16, 2, "TA VOIX", 0);
        constexpr int y = 30, h = 50;
        const uint32_t n = groove_.voice_length(0);
        int cut[kRows + 1], down = -1;
        for (int r = 0; r < kRows; r++) {
            cut[r] = simple_cuts_ && n ? int(uint64_t(groove_.slice_start(r, 0)) * 128 / n) : 0;
            if (pad_down_[r]) down = r;
        }
        cut[kRows] = 128;
        if (!simple_cuts_) {                               // as it comes: what the microphone hears
            const int head = simple_split() ? int(recorder_.progress() * 128.0f) : cuts_seen_;
            for (; cuts_seen_ < head && cuts_seen_ < 128; cuts_seen_++) game_wave_[cuts_seen_] = game_high(recorder_.level());
            canvas.rect(head > 126 ? 126 : head, y, 2, h, 15);
        } else {
            const float *const x = groove_.voice_frames(0);
            const uint32_t each = n / 128;
            for (int c = 0; c < 32 && cuts_seen_ < 128; c++, cuts_seen_++) {
                float most = 0.0f;
                for (uint32_t k = 0; k < 64; k++) { const float v = x[uint32_t(cuts_seen_) * each + k * each / 64], a = v < 0.0f ? -v : v; most = a > most ? a : most; }
                game_wave_[cuts_seen_] = game_high(most);
            }
            render_pending();
        }
        for (int r = 0; r < kRows; r++) {
            const bool on = r == down && simple_cuts_;
            const int left = r * 16;
            const char c[2] = {char('1' + r), 0};
            if (simple_cuts_) {
                if (cut[r + 1] - cut[r] > 1) canvas.rect(cut[r], y, cut[r + 1] - cut[r] - 1, h, on ? 15 : 3);
                const int mid = (cut[r] + cut[r + 1]) / 2;
                for (int i = 0; i < 8; i++) canvas.pixel(mid + (left + 7 - mid) * i / 7, y + h + i, on ? 15 : 7);   // (from its piece to its pad)
                canvas.rect(left + 1, y + h + 8, 13, 13, on ? 15 : 9);
                canvas.text(left + 5, y + h + 11, c, 0);
            } else {
                canvas.rect(left + 1, y + h + 8, 13, 13, 5), canvas.rect(left + 2, y + h + 9, 11, 11, 0);
                canvas.text(left + 5, y + h + 11, c, 7);
            }
        }
        for (int i = 0; i < cuts_seen_; i++) canvas.rect(i, y + h / 2 - game_wave_[i], 1, 1 + 2 * game_wave_[i], simple_cuts_ && down >= 0 && i >= cut[down] && i < cut[down + 1] ? 0 : 15);
        say_mid(canvas, 64, 17, simple_cuts_ ? "COUPE EN 8 !" : simple_split() ? mic_inside_ ? "PARLE, CHANTE..." : "BRANCHE UN CASQUE" : "...", 15);
        say_mid(canvas, 64, 112, simple_cuts_ ? "UN BOUT PAR PAD" : "REC: C'EST FINI", 9);
    }

    void simple_stop() {
        const bool played = song_clock_.running();
        tape_finish();
        play_waits_ = false;
        leave_mic();
        song_clock_.stop();
        if (!song_clock_.running()) keep_later(played);
        groove_.reset_playhead();
        recording_ = false;
    }
    void simple_play() {
        leave_mic();
        play_waits_ = !song_clock_.running() && !song_there();
        play_unmutes();                                    // (while it plays: every track heard again, as in the whole app; FUNC + CLR gives the cuts back)
        if (!play_waits_) start_song();
    }
    uint32_t simple_rec_ = 0;                              // REC down on a voice track, since when
    void simple_notes() {
        recording_ = !recording_;                          // (stopped: ready for PLAY, as in the whole app)
        if (mode_ == kOverview || track_ == kVoice3) show_text(recording_ ? "REC: LES BOUTONS" : "REC: FINI");   // (no blinking icon there)
    }
    // F4, the songs, as in the whole app (simon, 26 Dec): the arrows choose one, OK opens it, a STEP opens it at once. FUNC + UP copies the
    // one chosen, FUNC + DOWN pastes it on the place chosen, FUNC + < > copies it at once onto the next free place. Never onto a song:
    // only an empty place takes it. Once copied, a STEP chooses a place and opens nothing.
    int simple_at_ = 0;                                    // the one chosen, 0 to 31 (its 16 are shown)
    void simple_show(int which) { simple_at_ = which < kChainFirst ? which - kSlots : simple_last_; }
    void simple_move(int key) {                            // as the cards lie: 2 rows of 8 a page, the other page past an edge
        const int by = key == ENAGA_KEY_LEFT ? -1 : key == ENAGA_KEY_RIGHT ? 1 : key == ENAGA_KEY_UP ? -kBankSlots / 2 : kBankSlots / 2;
        simple_at_ = (simple_at_ + by + kSimpleSlots) % kSimpleSlots;
        show_until_ = now_;
    }
    // A morceau there: on the card, on its way to it (pasted while the music plays), or the one open with something in it.
    bool simple_there(int i) const {
        const int which = kSlots + i;
        return has_song_[which] || (copy_state_ != kNoCopy && copy_to_ == which) || (which == slot() ? !simple_blank() : taken(which));
    }
    bool simple_there() const { return simple_there(simple_at_); }
    void simple_open(int i) {
        simple_at_ = i;
        tape_finish();
        if (in_place_ >= 0 || chain_on_ || kSlots + i != slot()) simple_song_off(false);
        choose_slot(kSlots + i);
    }
    bool simple_copied_ = false;                           // (FUNC + UP since F4)
    bool simple_blank() const {
        if (!groove_.empty()) return false;
        for (int i = 0; i < kLoopSound + kRows; i++) if (groove_.made_length(i) > 1) return false;
        return true;
    }
    void simple_paste(int from, int to) {
        copy_asked_ = to + 1, copy_asked_mode_ = kPasteAll, copy_asked_at_ = now_;   // (nothing there: no second press)
        if (!ask_copy(from, to, kPasteAll)) return;
        simple_icon_[to - kSlots] = simple_icon_[from - kSlots];
        simple_show(to), simple_copied_ = false;
        keep_small(kSmallSimple);
        if (!song_clock_.running()) show_value("COPIE EN", slot_number(to), false);
    }
    void simple_copy_key(int key) {
        const int at = kSlots + simple_at_;
        const bool mine = clip_song_ >= kSlots && clip_song_ < kSlots + kSimpleSlots;
        if (key == ENAGA_KEY_DOWN) {
            if (!mine || !simple_there(clip_song_ - kSlots)) show_text("RIEN A COLLER");
            else if (clip_song_ == at) show_text("CHOISIS UNE PLACE");
            else if (simple_there()) show_text("PLACE PRISE");
            else simple_paste(clip_song_, at);
            return;
        }
        if (!simple_there()) { show_text("RIEN A COPIER"); return; }
        if (key == ENAGA_KEY_UP) { clip_song_ = at, clip_morceau_ = simple_copied_ = true, show_value("COPIE", slot_number(at), false); return; }
        for (int i = 1; i < kSimpleSlots; i++) {
            const int to = kSlots + (simple_at_ + (key == ENAGA_KEY_RIGHT ? i : kSimpleSlots - i)) % kSimpleSlots;
            if (!simple_there(to - kSlots)) { simple_paste(at, to); return; }
        }
        show_text("PLUS DE PLACE");
    }
    // FUNC + CLR, FUNC + OK: undone, redone, as in the whole app (simon, 26 Dec: FUNC alone undoes nothing).
    void simple_undo(int by) {
        if (ready_on_) return;
        if (mode_ == kHelp) mode_ = help_back_;            // (seen)
        simple_hold_off();
        if (on_chain()) { chain_undo(by); return; }
        if (mode_ == kSongs) { show_text(by < 0 ? "RIEN A ANNULER" : "RIEN A REFAIRE"); return; }   // (a morceau deleted doesn't come back)
        if (tape_busy(by < 0 ? kTapeUndo : kTapeRedo) || (by < 0 && undo_drum())) return;
        undo(by);
    }
    void simple_key(int key, bool down) {
        if (key == ENAGA_KEY_F1 || key == ENAGA_KEY_F4) {  // on letting go: FUNC + CLR said, and the songs; both held: out (simple_watch)
            bool &mine = key == ENAGA_KEY_F1 ? simple_func_ : simple_f4_;
            const bool other = key == ENAGA_KEY_F1 ? simple_f4_ : simple_func_;
            mine = down;
            tape_off();
            if (down && key == ENAGA_KEY_F1) simple_clr_with();   // (CLR first, then FUNC: nothing cleared either)
            if (down) { if (other) simple_used_ = true, simple_out_at_ = now_; else simple_used_ = false; return; }
            if (simple_used_ || mode_ == kSampling) return;
            if (key == ENAGA_KEY_F1) { if (mode_ != kChoosePad && asking_ == kAskNone && !ready_on_) show_text("FUNC+CLR: ANNULER"); return; }   // (alone it does nothing; simon, 26 Dec)
            if (mode_ == kSongs) { chain_out(); return; }
            settle_place();
            for (int i = 0; i < kSimpleSlots; i++) simple_song_[i] = has_song_[kSlots + i];   // (known.inc: never off the card)
            simple_page(chain_on_ || in_place_ >= 0 ? 2 : 0);   // (from a place of the song: back up to it, as in the whole app)
            if (in_place_ >= 0) chain_at_ = in_place_, in_place_ = -1;
            simple_none_ = simple_blank(), simple_show(slot());
            mode_ = kSongs, simple_copied_ = false;
            return;
        }
        if (key == ENAGA_KEY_F2 && !down) {                // (a voice track's REC, let go early: its notes)
            if (simple_rec_ && mode_ == kPlaying) simple_notes();
            simple_rec_ = 0;
            return;
        }
        if (!down && key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) simple_push_ = -1;
        if (key == ENAGA_KEY_CLR && !down) { simple_clr(false); return; }
        if (!down) { if (key == simple_arrow_ || key == step_key_) simple_arrow_ = -1; let_go_step(key); return; }
        if (asking_ != kAskNone) { answer(key == ENAGA_KEY_OK); return; }   // (OK: yes, any other: no)
        if (key != ENAGA_KEY_F5) tape_off();               // (the pad still held: what it had recorded is kept)
        note_until_ = 0;
        simple_cuts_ = false;
        if (mode_ == kChoosePad) { game_key(key); return; }
        if (mode_ == kSampling) {                          // the voice being recorded: REC or STOP ends it, the rest waits
            if (key == ENAGA_KEY_F2 || key == ENAGA_KEY_F6) recorder_.stop();
            return;
        }
        if (simple_func_ && mode_ == kSongs && !on_chain() && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) {
            simple_used_ = true, simple_copy_key(key);
            return;
        }
        if (simple_func_ && (key == ENAGA_KEY_CLR || key == ENAGA_KEY_OK)) { simple_used_ = true, simple_undo(key == ENAGA_KEY_CLR ? -1 : 1); return; }
        if (simple_func_ && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) simple_used_ = true;   // (a bar doubled in the whole app: here nothing)
        if (key == ENAGA_KEY_CLR) { simple_clr(true); return; }
        if (simple_func_) simple_used_ = true;             // (FUNC + a key: FUNC let go says nothing)
        if (simple_func_ && !on_chain()) {
            if (key == ENAGA_KEY_F5) {                     // TAP TEMPO, as in the whole app
                tap_tempo();
                if (tempo_ < kSimpleTempoMin) set_tempo(kSimpleTempoMin); else if (tempo_ > 180) set_tempo(180);
                return;
            }
        }
        if (key == ENAGA_KEY_F3) {                         // the help of this screen, F3 again: back
            if (mode_ == kHelp) mode_ = help_back_; else simple_hold_off(), help_back_ = mode_, help_bank_ = -1, help_enc_ = help_func_ = false, help_scroll_ = 0, mode_ = kHelp;
            return;
        }
        if (mode_ == kHelp) {                              // UP / DOWN go through it; the music's keys work; another closes it
            if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
                const int most = help_count() - kHelpRows, to = help_scroll_ + (key == ENAGA_KEY_DOWN ? 1 : -1);
                help_scroll_ = to > most ? (most > 0 ? most : 0) : to < 0 ? 0 : to;
                return;
            }
            if (key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6) { mode_ = help_back_; return; }
        }
        // FUNC + a key that does something else in the whole app (a bar copied, a WAV recorded, a knob's setting): not here, and never what it does alone.
        if (simple_func_ && (key == ENAGA_KEY_F2 || key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT ||
                             key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT || (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D))) { show_text("PAS EN MODE SIMPLE"); return; }
        if (step_held_ >= 0 && simple_step_key(key)) return;
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D && simple_clr_with()) return;
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps && simple_clr_) {   // CLR held + a STEP: its settings, the note stays
            simple_clr_used_ = true;
            if (on_chain()) { if (!choosing_song() && !ready_on_) chain_at_ = key - ENAGA_KEY_STEP1, chain_clr_step(); return; }   // (the place's; its morceau stays)
            if (mode_ != kPlaying || track_ == kVoice3) return;
            hold_step(key), simple_held();
            if (step_held_ >= 0) step_since_ = now_ - kLongMs, take_note(), clr_step();
            return;
        }
        if (mode_ == kSongs && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)) { simple_page(key == ENAGA_KEY_SELECT_RIGHT ? 2 : 0); return; }
        if (on_chain() && simple_song_key(key)) return;
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) {   // a knob held: as made (simple_watch); only pushed, nothing (its menu in the whole app)
            if (mode_ != kPlaying && mode_ != kOverview && !simple_sound_page()) return;
            simple_push_ = key - ENAGA_KEY_PUSH_A, simple_push_at_ = now_;
            return;
        }
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {
            if (mode_ == kSongs) {
                const int n = simple_at_ / kBankSlots * kBankSlots + key - ENAGA_KEY_STEP1;
                if (simple_copied_) simple_at_ = n, show_until_ = now_; else simple_open(n);
            }
            else if (mode_ == kPlaying && track_ != kVoice3) hold_step(key), simple_held();   // (a note on or off as it is let go)
            return;
        }
        const bool up = key == ENAGA_KEY_UP || key == ENAGA_KEY_LEFT;
        switch (key) {
        case ENAGA_KEY_F5: if (!ready_on_) simple_play(); break;
        case ENAGA_KEY_F6: simple_stop(); break;
        case ENAGA_KEY_F2:                                 // REC: what you play; a voice or the drums (simon): that as it is let go; held, the voice (as in the whole app), a drum's own sound (game_start)
            if (mode_ == kOverview) { simple_notes(); break; }
            if (mode_ != kPlaying) break;
            if (track_ == kVoice3) { simple_notes(); break; }   // (its knobs; its loops: a pad held)
            if (is_voice(track_) || track_ == kDrums) { simple_rec_ = now_ ? now_ : 1, show_text("TIENS: MICRO"), show_until_ = now_ + kLongMs; break; }
            simple_notes();
            break;
        case ENAGA_KEY_F7: if (to_global()) break; mode_ = mode_ == kOverview ? kPlaying : kOverview, line_ = kSongLine; break;   // (always on the whole song's line, as in the whole app)
        case ENAGA_KEY_F8:
            if (mode_ == kTrack) { mode_ = kPlaying; break; }
            if (track_ == kVoice2 && groove_.voice_length(voice_slot(kVoice2)) > 1) wave_key_[0] = 0xffffffffu;   // (its sound: draw_simple_sound)
            else if (is_voice(track_)) { mode_ = kPlaying; break; }   // (no sound to choose: the screen says REC)
            mode_ = kTrack, drum_one_ = -1;
            break;
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN: case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT:
            if (simple_sound_page()) break;
            if (mode_ == kSongs) { simple_move(key), simple_arrow_ = key, repeat_at_ = now_ + 350; break; }
            if (mode_ == kOverview) {                      // a track's line, or the whole song's: A-D and VALUE are its own
                if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) choose_line(up ? -1 : 1), simple_seen_ = 0;
                break;
            }
            if (mode_ == kTrack && one_drum()) instru_key(key), simple_arrow_ = key, repeat_at_ = now_ + 350;   // (LEFT, RIGHT: the next family)
            else if (mode_ == kTrack) simple_sound(up ? -1 : 1);
            else if (mode_ == kPlaying && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN))
                selected_[track_] = (selected_[track_] + (up == notes_up() ? 1 : kRows - 1)) % kRows;
            break;
        case ENAGA_KEY_OCTAVE_LEFT: case ENAGA_KEY_OCTAVE_RIGHT: if (simple_func_) simple_used_ = true; else simple_octave(key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1); break;
        case ENAGA_KEY_OK: if (mode_ == kSongs && (simple_at_ + kSlots != slot() || chain_on_)) simple_open(simple_at_); else if (mode_ == kSongs) mode_ = kPlaying; else if (mode_ == kTrack) mode_ = kPlaying; break;
        default: break;                                    // (the two keys under the screen, F3, VALUE pushed: nothing)
        }
    }
    // An upper pad: true when it is one of the TRK (nothing more to do).
    bool simple_pad(int pad, int velocity) {
        for (int i = 0; i < kTrackCount; i++) {
            if (kTrackPad[i] != pad) continue;
            if (velocity < kTrackPadFloor || mode_ == kSampling) return true;
            const uint32_t at = enaga::event_ms();
            if (at - trk_hit_at_[i] < kMergeMs) return true;
            trk_hit_at_[i] = at;
            knobs_going();
            if (on_chain() && !ready_on_) { if (simple_clr_with()) song_clr_track(kTrackOrder[i]); else chain_trk(i); return true; }
            if (simple_clr_with()) return true;
            if (asking_ != kAskNone) { answer(false); return true; }
            tape_off();
            simple_trk_ = i, simple_trk_at_ = now_, simple_trk_used_ = simple_trk_long_ = false;   // (let go, held alone: SOLO; in GLOBAL, touched: off or on: simple_watch)
            if (mode_ == kOverview) return true;
            track_ = kTrackOrder[i];
            drum_one_ = -1;                                // (F8: TRK 1 again, the whole kit)
            simple_cuts_ = false;
            if (mode_ == kSongs && (chain_on_ || slot() >= kChainFirst)) chain_out();   // (down into it, as F4)
            track_ = kTrackOrder[i];
            if (mode_ == kSongs || mode_ == kChoosePad || is_voice(track_)) mode_ = kPlaying;
            return true;
        }
        if (row_of_pad(pad) >= 0 && simple_clr_with()) {   // CLR held + a pad: its notes, asked
            if (velocity > 0 && !on_chain() && mode_ == kPlaying && track_ != kVoice3 && asking_ == kAskNone) clr_bank_ = -1, clr_pad(row_of_pad(pad));
            return true;
        }
        if (row_of_pad(pad) >= 0 && mode_ == kChoosePad) { // (the game: missed, a pad is another go; done, it is played)
            if (game_ == kGameWon) { mode_ = kPlaying; return false; }
            if (game_ != kGameCount) game_start();
            return true;
        }
        if (row_of_pad(pad) >= 0 && track_ == kVoice3 && !on_chain()) {
            if (mode_ == kPlaying) tape_press(row_of_pad(pad), velocity);
            return true;
        }
        return false;
    }
    // The help (F3), a list a screen: the same signs and the same words as the whole app's (help_lists).
    const char *const *simple_help() const {
        static const char *const kTrackS[] = {"MODE SIMPLE", "PAD: JOUE", "STEP: POSE UNE NOTE", "STEP=REGLE SA NOTE", "  HAUT/BAS: 1/2 TON", "  {}: DUREE", "  VALUE: FORCE", "  OCTAVE <>: SON OCT.",
            "  CLR: COMME AVANT", "HAUT/BAS: LIGNE", "OCTAVE <>: LES PADS", "A-D: 4 REGLAGES", "A-D=DEFAUT", "VALUE: VOLUME", "REC*PUIS PLAY:", "  GARDE LES PADS", "  ET LES BOUTONS", "REC=SON AU MICRO", "  (TRK1, TRK5, TRK6)",
            "CLR*LA LIGNE", "CLR=TOUT L'ECRAN", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + STEP: SON REGLAGE", "  + PAD: SES NOTES", nullptr};
        static const char *const kLooperS[] = {"LOOPER (TRK7)", "PAD=ENREGISTRE", "  PAR-DESSUS", "PAD LACHE: IL JOUE", "HAUT/BAS: LIGNE", "CLR: L'EFFACER", "A-D: 4 REGLAGES", "A-D=DEFAUT", "VALUE: VOLUME",
            "REC*PUIS PLAY:", "  GARDE LES BOUTONS", "CLR TENU + BOUTON:", "  ENLEVE SON $", nullptr};
        static const char *const kGlobalS[] = {"GLOBAL (F7)", "F7: GLOBAL, PUIS SORT", "A-D: 4 REGLAGES", "  DU MORCEAU", "A-D=DEFAUT", "HAUT/BAS: LIGNE", "  PISTE OU GLOBAL", "  OU TRK TENU + A-D", "  A-D: SES REGLAGES", "TRK*MUET =SOLO", "REC*PUIS PLAY:", "  GARDE LES BOUTONS",
            "CLR TENU + BOUTON:", "  ENLEVE SON $", nullptr};
        static const char *const kSoundS[] = {"INSTRUMENT (F8)", "HAUT/BAS: UN PAR UN", "PAD: L'ECOUTER", "OK: LE CHOISIR", "TRK1, UN PAD: SON SON", "  HAUT/BAS: UN AUTRE", "  {}: LA FAMILLE", "  TRK1: TOUT LE KIT", "KEY: SON ENREGISTRE", "  A ENVERS  B DEBUT", "  C FIN  D HAUTEUR", nullptr};
        static const char *const kSongsS[] = {"MORCEAUX (F4)", "FLECHES: CHOISIR", "OK: OUVRIR", "STEP: OUVRIR AUSSI", "  (COPIE: CHOISIR)", "VALUE: SON ICONE", "FUNC+HAUT: COPIER", "FUNC+BAS: COLLER", "FUNC+{}: DOUBLER", "CLR: EFFACER", "SOUS ECRAN &:SONG", nullptr};
        static const char *const kSongS[] = {"SONG (F4)", "DES MORCEAUX DE SUITE", "STEP: UNE PLACE", "A: QUEL MORCEAU ICI", "A LA FIN, A GAUCHE:", "  LOOP, SANS FIN", "B: COMBIEN DE FOIS", "C: SON ENTREE", "D: SA SORTIE", "STEP TENU + C, D:", "  LEUR DUREE", "OK: OUVRE SA COPIE", "CLR: OTE LA PLACE", "CLR TENU + STEP:", "  PLACE PAR DEFAUT", "VALUE: SONG 1 A 4", "QUAND LA SONG JOUE:",
            "  TRK: COUPE, REMET", "  PLAY: TOUT SE JOUE", "  TRK=SOLO", "  HAUT/BAS: LIGNE", "  OU TRK TENU + A-D", "  A-D, VALUE, PADS:", "  POUR CETTE LIGNE", "  OCTAVE <>: LES PADS", "  F7: GLOBAL REVIENT", nullptr};
        if (help_back_ == kSongs) return songs_page_ == 2 ? kSongS : kSongsS;
        if (help_back_ == kOverview) return kGlobalS;
        if (help_back_ == kTrack) return kSoundS;
        return track_ == kVoice3 ? kLooperS : kTrackS;
    }
    const char *const *simple_everywhere() const {
        static const char *const kAll[] = {"=PARTOUT", "F3: CETTE AIDE", "F4: MORCEAUX", "F7: GLOBAL", "F8*INSTRUMENT", "TRK*PISTE =SOLO", "TRK TENU + PADS:", "  JOUER, SANS SOLO", "TRK+STOP: MUET", "TRK+PLAY: ON ENTEND", "FUNC+CLR: ANNULER", "FUNC+OK: REFAIRE",
            "FUNC+VALUE: TEMPO", "FUNC+PLAY: TAP TEMPO", "FUNC+F4=SORTIR", nullptr};
        return kAll;
    }
    // A STEP held, as in the whole app: its note (UP / DOWN), its length (LEFT / RIGHT), its octave, its FORCE (VALUE). No pages A-D.
    // Every octave is on the screen here: the note held is the one of the pads' octave, else the nearest shown (main_page).
    void simple_held() {
        if (!simple() || step_held_ < 0 || !groove_.by_pages(track_)) return;
        const uint32_t notes = groove_.shown_pages(track_, selected_[track_], step_held_);
        const int pads = groove_.octave(track_);
        held_page_ = notes == 0 || (notes >> (pads + kPageMax) & 1u) ? pads : main_page(notes);
    }
    void simple_hold_off() { if (step_held_ >= 0) step_turned_ = true, let_go_step(step_key_); }
    bool simple_step_key(int key) {
        const bool octave = key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT;
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) {
            simple_step_arrow(key), simple_arrow_ = key, repeat_at_ = now_ + 350;
            return true;
        }
        if (octave) {
            const int by = key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1;
            if (no_note_held()) return true;
            if (track_ == kDrums) { show_text("SANS OCTAVE"); return true; }
            if (!groove_.by_pages(track_)) { step_octave(by); return true; }
            if (held_page_ + by < -kPageMax || held_page_ + by > kPageMax) return true;
            if (!groove_.move_shown(track_, selected_[track_], step_held_, held_page_, by)) { show_text(groove_.paged(track_) ? "DEJA UNE NOTE LA" : by > 0 ? "TROP HAUT" : "TROP BAS"); return true; }
            held_page_ += by;
            arrow_say(by > 0 ? "NOTE +12" : "NOTE -12");
            return true;
        }
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) { step_turned_ = true; return true; }
        if (key < ENAGA_KEY_STEP1 || key >= ENAGA_KEY_STEP1 + kSteps) { if (key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6) simple_hold_off(); return false; }
        let_go_step(step_key_);                            // (another STEP: this one as let go)
        return false;
    }
    int simple_arrow_ = -1;                                // an arrow held with it: again and again
    void simple_step_arrow(int key) {
        if (no_note_held()) return;
        const int kind = groove_.kind(track_), v = groove_.step_value(track_, selected_[track_], kLength, step_held_, shown_page());
        if (key == ENAGA_KEY_RIGHT && steps_long(kind) && note_quarters(kind, v) >= 4 * kSteps) { step_turned_ = true, say_step(kLength), show_note_length(v); return; }   // (the 16 steps at most)
        step_arrow(key);
    }
    int simple_push_ = -1;                                 // A-D held, since when
    uint32_t simple_push_at_ = 0;
    int simple_trk_ = -1;                                  // the TRK pad down, since when
    uint32_t simple_trk_at_ = 0;
    bool simple_trk_long_ = false, simple_trk_used_ = false;   // held long; something else touched meanwhile (trk_with)
    void simple_watch() {                                  // (update(): the way out; the tape waiting for the music)
        if (pass_ && !simple_writes() && now_ - pass_at_ > 1000) pass_end();
        if (simple_arrow_ >= 0 && mode_ == kSongs && !on_chain() && now_ >= repeat_at_) simple_move(simple_arrow_), repeat_at_ = now_ + 110;
        if (simple_arrow_ >= 0 && mode_ == kTrack && one_drum() && now_ >= repeat_at_) instru_key(simple_arrow_), repeat_at_ = now_ + 200;
        if (simple_arrow_ >= 0 && step_held_ >= 0 && now_ >= repeat_at_) simple_step_arrow(simple_arrow_), repeat_at_ = now_ + 110;
        if (simple_clr_ && !simple_clr_used_ && !on_chain() && mode_ == kPlaying && track_ != kVoice3 && now_ - simple_clr_ >= kLongMs)
            simple_clr_used_ = true, clr_bank_ = -1, clr_all();   // CLR held: all the notes shown, asked
        if (simple_rec_ && now_ - simple_rec_ >= kLongMs) {
            simple_rec_ = 0;
            if (simple_song_plays("STOP, PUIS TIENS REC")) return;
            if (mode_ == kPlaying && track_ == kDrums) game_start();
            else if (mode_ == kPlaying && is_voice(track_) && track_ != kVoice3) record_voice();
        }
        if (simple_trk_ >= 0) {
            const int i = simple_trk_;
            const bool held = now_ - simple_trk_at_ >= kLongMs;
            if (!trk_down_[i]) {
                simple_trk_ = -1;
                if (!simple_trk_used_ && (simple_trk_long_ ? !on_chain() : mode_ == kOverview)) mute_track(i, simple_trk_long_);
            } else if (held && !simple_trk_long_) {
                simple_trk_long_ = true;
                if (!simple_trk_used_ && !on_chain()) show_text(groove_.solo() == kTrackOrder[i] ? "LACHE: FIN DU SOLO" : "LACHE: SOLO");
            }
        }
        if (simple_push_ >= 0 && now_ - simple_push_at_ >= kLongMs) {
            const int k = simple_push_;
            simple_push_ = -1;
            if (simple_sound_page()) simple_sound_set(k, k == 1 ? -kFineMax : k == 2 ? int(kFineMax) : 0);
            else if (mode_ == kPlaying || mode_ == kOverview) {
                clearing("", "", [&]() {
                    simple_still(k);
                    if (simple_filter(k)) filter_put(track_, 0); else target_clear(simple_target(k), true);
                });
                simple_knob_ = k, simple_seen_ = now_ + 900;
            }
        }
        for (int i = 0; i < kSimpleSlots; i++) if (has_song_[kSlots + i]) simple_song_[i] = true;   // (a copy just made)
        watch_game();
        watch_cuts();
        if (go_slot_ < 0) simple_follow(simple_next_), simple_next_ = (simple_next_ + 1) % kTrackCount;
        if (tape_row_ >= 0 && song_clock_.running() && !takes_.on()) takes_.tape(tape_row_);
        if (tape_then_ >= 0 && !takes_.on()) {
            const int key = tape_then_;
            tape_then_ = -1;
            if (key == kTapeUndo || key == kTapeRedo) undo(key == kTapeUndo ? -1 : 1); else if (key == ENAGA_KEY_CLR) simple_empty(); else simple_key(key, true);
        }
        if (simple_func_ && simple_f4_ && now_ - simple_out_at_ >= kSimpleOutMs) simple_func_ = simple_f4_ = false, simple_leave();
    }

    // A setting's small picture; those that have none in the whole app: BRILLANT the filter's, HAUTEUR the octave's, ARPEGE steps.
    Picture simple_look(int k) {
        const int t = simple_target(k);
        if (!song_owner() && t == 1) return kPicDelay;
        if (t == 39 && groove_.kind(track_) == kPad) return kPicFilter;
        if (!song_owner() && k == 0 && groove_.kind(track_) != kPad) return track_ == kVoice ? kPicOctave : kPicFilter;
        return length_target(t) ? kNoPicture : picture_of(target_name(t));
    }
    // What the large picture shows beside the setting's own value (as picture_values).
    PictureValues simple_values(int k, int v) {
        const int t = simple_target(k), at = target_value(t);
        PictureValues of;
        of.a = v;
        switch (simple_look(k)) {
        case kPicFilter:                                   // (GLOBAL's: left closes from above, right from below)
            of.b = 0, of.c = 0;
            if (simple_filter(k)) { const int f = filter_now(track_); of.a = f <= 0 ? v * 2 : (v - 64) * 2, of.c = f > 0 ? 2 : 0, of.b = f < 0 ? kSimplePeak : 0; }
            else if (song_owner()) of.a = at <= 0 ? v * 2 : (v - 64) * 2, of.c = at > 0 ? 2 : 0;
            else if (v < 127) of.b = kSimplePeak;
            break;
        case kPicDelay: of.b = Groove::echo_knob(groove_.echo_time()); break;
        case kPicChop: of.a = Groove::chop_choice(at), of.b = at < 0; break;
        case kPicCrush:                                    // (TRITURE's: in the song's place, or on the left added to it)
            of.b = 0, of.c = song_owner() && at < 0;
            if (song_owner()) of.a = at < 0 ? 127 - 2 * v : at > 0 ? 2 * v - 127 : 0;
            break;
        default: break;
        }
        return of;
    }
    // GLOBAL's FILTRE, small: as it is set (the plain one's icon is the low pass's alone, simon).
    void simple_two_way(enaga::Canvas &canvas, int x, int y, int v, uint8_t grey) {
        const int by = (v - 64) * 9 / 64;
        for (int i = 0; i < 11; i++) {
            const int off = by <= 0 ? i - (10 + by) : by - i, down = by == 0 || off <= 0 ? 0 : off * 3;
            const int top = down > 7 ? 7 : down;
            canvas.rect(x + i, y + 1 + top, 1, 8 - top, uint8_t(grey / 2));
            canvas.pixel(x + i, y + 1 + top, grey);
        }
    }
    // The bass's DUREE: notes on the beat, as long as they are made.
    static void simple_length(enaga::Canvas &canvas, int x, int y, int wide, int high, int notes, int v, uint8_t grey) {
        const int each = wide / notes, on = 2 + v * (each - 3) / 127;
        for (int i = 0; i < notes; i++) canvas.rect(x + i * each, y + (i % 2 ? 0 : high), on, high, grey), canvas.rect(x + i * each, y + 2 * high + 1, 1, 2, grey);
    }
    bool simple_arp(int k) const { return !song_owner() && k == 3 && is_arp(simple_target(k)); }
    // The screens: the grid or the tracks as ever, and under them the 4 knobs in pictures; one turned, large.
    void simple_picture(enaga::Canvas &canvas, int k, int *v127) {
        if (simple_filter(k)) {                            // (0 in the middle, each side its own course)
            const int at = filter_now(track_);
            *v127 = at <= 0 ? 64 + at * 64 / filter_far(track_, false) : 64 + at * 63 / filter_far(track_, true);
            if (*v127 < 0) *v127 = 0; else if (*v127 > 127) *v127 = 127;
            return;
        }
        int lo, hi;
        simple_range(k, &lo, &hi);
        const int v = target_value(simple_target(k));
        const int a = hi > lo ? (v - lo) * 127 / (hi - lo) : 0;
        *v127 = a < 0 ? 0 : a > 127 ? 127 : a;
        (void)canvas;
    }
    void draw_simple(enaga::Canvas &canvas) {
        render_pending();
        if (mode_ == kChoosePad) { draw_game(canvas); return; }
        if (simple_split() || (track_ == kVoice && mode_ == kPlaying && (cuts_wait_ || simple_cuts_))) { draw_cuts(canvas); return; }
        if (on_chain()) { draw_simple_song(canvas); return; }
        if (mode_ == kSongs) { draw_simple_songs(canvas); return; }
        if (simple_sound_page()) { draw_simple_sound(canvas); return; }
        if (mode_ == kTrack) { draw_simple_sounds(canvas); return; }
        canvas.rect(0, mode_ == kOverview ? 104 : 94, 128, 34, 0);
        if (mode_ == kOverview) canvas.rect(0, 103, 128, 1, line_ == kSongLine ? 15 : 0);   // (the song's line chosen, UP / DOWN)
        if (mode_ == kPlaying) canvas.rect(63, row_top() - 1, 1, 8 * row_high(), 6);   // (the 2nd bar)
        if (mode_ == kPlaying) {
            const bool held = step_held_ >= 0 && (step_turned_ || now_ - step_since_ >= kLongMs) && now_ >= show_until_;
            char note[12];
            if (held && tuned(track_) && note_held()) own_name(selected_[track_], step_held_, shown_page(), note); else note[0] = 0;
            const char *name = now_ < show_until_ && now_ >= simple_seen_ ? shown_
                : held ? (!note_held() ? "PAS DE NOTE ICI" : note[0] ? note : row_name(selected_[track_]))
                : track_ == kVoice3 ? (tape_row_ >= 0 ? "J'ENREGISTRE" : groove_.loop_length(selected_[kVoice3]) > 1 ? row_name(selected_[kVoice3]) : "TIENS UN PAD")
                : !is_voice(track_) ? row_name(selected_[track_]) : groove_.voice_length(voice_slot(track_)) == 0 ? "=REC: TA VOIX" : "*REC:NOTES =VOIX";
            if (press_sign(name[0])) say_pressed(canvas, 2, 95, name, 15, 11); else say(canvas, 2, 95, name, 13);
            if (held && note_held()) {                     // what the arrows and VALUE do to it, the last change a moment
                char force[16];
                label(force, "FORCE", groove_.step_value(track_, selected_[track_], kVelocity, step_held_, shown_page()), false);
                say_right(canvas, 126, 95, arrow_at_ && now_ - arrow_at_ < 1500 ? arrow_text_ : force, 15);
            } else if (track_ == kDrums && now_ >= show_until_ && !held) canvas.rect(68, 94, 60, 9, 0), say_pressed(canvas, 69, 95, "=TON SON", 15, 11);
            if (!held && track_ != kDrums && track_ != kVoice3 && !(name == shown_ && text_length(tr(name)) > 14)) draw_simple_octave(canvas);
            if (track_ == kDrums) for (int k = 0; k < kRows; k++) if (own_drum(k)) canvas.rect(0, row_top() + k * row_high(), 1, row_high() - 1, 15);   // (a pad with a sound of the child's own)
        }
        for (int k = 0; k < 4; k++) {
            const int x = k * 32, t = simple_target(k);
            int lo, hi, v;
            simple_range(k, &lo, &hi);
            simple_picture(canvas, k, &v);
            const bool sweep = simple_filter(k), moved = sweep ? filter_at(track_) != 0 : target_changed(t);
            const char letter[2] = {char('A' + k), 0};
            const bool moves = simple_moving(k);           // it moves on its own: the automations' sign by its letter
            canvas.text(moves ? x : x + 2, 109, letter, 9);
            if (moves) auto_mark(canvas, x + 6, 109, 15);
            const int px = moves ? x + 19 : x + 13;
            const Picture p = simple_look(k);
            if (length_target(t)) simple_length(canvas, px, 108, moves ? 12 : 16, 3, 2, v, moved ? 15 : 10);
            else if ((song_owner() || sweep) && p == kPicFilter) simple_two_way(canvas, px, 107, v, moved ? 15 : 10);
            else if (simple_arp(k)) for (int i = 0; i < 4; i++) canvas.rect(px + 3 * i, 113 - 2 * i, 2, 2, moved ? 15 : 10);
            else if (p != kNoPicture) picture_icon(canvas, p, px, 107, moved ? 15 : 10);
            canvas.rect(x + 1, 119, 30, 8, 5), canvas.rect(x + 2, 120, 28, 6, 0);
            const int at = v * 28 / 127, mid = lo < 0 || sweep ? 14 : 0;
            canvas.rect(x + 2 + (at < mid ? at : mid), 120, at < mid ? mid - at : at - mid, 6, 13);
            if (mid) canvas.rect(x + 16, 119, 1, 8, 15);
        }
        if (mode_ == kOverview && now_ < show_until_ && now_ >= simple_seen_) {   // (no line for it there)
            const int wide = text_length(tr(shown_)) * 6 + 12;
            canvas.rect(64 - wide / 2, 88, wide, 15, 15), canvas.rect(65 - wide / 2, 89, wide - 2, 13, 0);
            say_mid(canvas, 64, 92, shown_, 15);
        }
        if (now_ < simple_seen_) {                         // the one in the hand, large
            int v;
            simple_picture(canvas, simple_knob_, &v);
            canvas.rect(8, 22, 112, 78, 15), canvas.rect(10, 24, 108, 74, 0);
            const PictureValues of = simple_values(simple_knob_, v);
            const char *name = simple_name(simple_knob_);
            const Picture p = simple_look(simple_knob_);
            const int said = target_value(simple_target(simple_knob_));
            if (simple_arp(simple_knob_)) draw_arpeggio(canvas, 20, 28, 88, 46, 2, Groove::arp_mode(said), 1, groove_.strip_get(track_, Groove::kArpSpeed));
            else if (length_target(simple_target(simple_knob_))) simple_length(canvas, 22, 34, 84, 12, 3, v, 15);
            else if (p != kNoPicture && p != kPicOctave) draw_picture(canvas, p, 20, 28, 88, 46, 2, of);
            else {
                char text[16];
                target_text(text, simple_target(simple_knob_));
                big_text(canvas, 64 - text_length(text) * 9, 42, text, 15, 3);
            }
            if (shown_[0] == '$' && now_ < show_until_) name = shown_;   // (its automation just gone, REC off)
            const int wide = name == shown_ ? 200 : text_length(tr(name)) * 12;
            if (wide <= 104) big_text(canvas, 64 - wide / 2, 79, tr(name), 15, 2); else say_mid(canvas, 64, 82, name, 15);
        }
        if (simple_func_ && simple_f4_ && now_ - simple_out_at_ > 700) {
            canvas.rect(10, 44, 108, 32, 15), canvas.rect(12, 46, 104, 28, 0);
            say_mid(canvas, 64, 50, "SORTIR...", 15);
            canvas.rect(16, 63, int((now_ - simple_out_at_) * 96 / kSimpleOutMs), 6, 15);
        } else if (int32_t(simple_hello_ - now_) > 0 && now_ >= simple_seen_) {   // (for the grown up, as it opens)
            canvas.rect(3, 28, 122, 58, 15), canvas.rect(5, 30, 118, 54, 0);
            say_mid(canvas, 64, 35, "MODE SIMPLE", 15);
            say_mid(canvas, 64, 49, "POUR EN SORTIR:", 9);
            say_mid(canvas, 64, 60, "FUNC + F4 TENUS", 15);
            say_mid(canvas, 64, 71, "3 SECONDES", 15);
        }
    }
    void draw_simple_sounds(enaga::Canvas &canvas) {
        const int kind = groove_.kind(track_), n = kInstrumentCount[kind], now = groove_.instrument(track_), high = 114 / n < 14 ? 114 / n : 14;
        canvas.rect(0, 12, 128, 116, 0);
        if (one_drum()) {                                  // a pad touched: every kit's sounds, its family first (as the whole app's list)
            const int row = selected_[kDrums], all = int(kKitCount) * int(kSoundCount);
            int order[int(kKitCount) * int(kSoundCount)];
            drum_order(row, order);
            const int cursor = drum_place(row, order), first = cursor < 4 ? 0 : cursor > all - 4 ? all - 7 : cursor - 3;
            for (int line = 0; line < 7; line++) {
                const int o = order[first + line], y = 14 + line * 14;
                const bool at = first + line == cursor;
                if (at) canvas.rect(0, y, 128, 14, 15);
                say(canvas, 2, y + 4, kKitNames[o / kSoundCount], at ? 0 : 6);
                say(canvas, 64, y + 4, kDrumNames[o / kSoundCount][o % kSoundCount], at ? 0 : 11);
            }
            char hint[22] = "{}:";
            const char *f = tr(kFamilyNames[family_of(order[cursor])]);
            for (int k = 0; f[k] && k < 17; k++) hint[k + 3] = f[k], hint[k + 4] = 0;
            if (now_ < show_until_) say(canvas, 2, 117, shown_, 15); else band_line(canvas, 2, 117, own_drum(row) ? "CLR:OTE TON SON" : hint);
            return;
        }
        if (track_ == kDrums) { if (now_ < show_until_ && own_sounds()) say(canvas, 2, 117, shown_, 15); else say(canvas, 2, 117, "TOUCHE UN PAD: SON", 9); }
        for (int i = 0; i < n; i++) {
            const int y = 14 + i * high;
            if (i == now) canvas.rect(0, y, 128, high, 15);
            named(canvas, 22, y + (high - 7) / 2, track_ == kDrums ? kKitNames[i] : instru_name(instru_of(kind, i)), i == now ? 0 : 9);
        }
    }
    void draw_simple_songs(enaga::Canvas &canvas) {        // as the STEP keys lie: 2 rows of 8
        canvas.clear();
        say(canvas, 2, 3, "MES MORCEAUX", 15);
        const char page[4] = {char('1' + simple_at_ / kBankSlots), '/', char('0' + kSimpleSlots / kBankSlots), 0};   // (the arrows go on to the other 16)
        say_mid(canvas, 107, 3, page, 15);
        for (int i = 0; i < 5; i++) {
            const int half = i < 3 ? i : 2;
            canvas.rect(88 + i, 6 - half, 1, 2 * half + 1, simple_at_ >= kBankSlots ? 15 : 4);
            canvas.rect(126 - i, 6 - half, 1, 2 * half + 1, simple_at_ < kSimpleSlots - kBankSlots ? 15 : 4);
        }
        for (int k = 0; k < kBankSlots; k++) {
            const int i = simple_at_ / kBankSlots * kBankSlots + k, x = (k & 7) * 16, y = 14 + (k >> 3) * 31;
            const bool here = i == slot() - kSlots, kept = simple_song_[i] || (copy_state_ != kNoCopy && copy_to_ == kSlots + i);
            canvas.rect(x + 1, y, 14, 28, here ? 15 : kept ? 9 : 4);
            if (!here && !kept) canvas.rect(x + 2, y + 1, 12, 26, 0);
            if (i == simple_at_ && (now_ / 300) % 2) {     // the one chosen: framed, as in the whole app
                const uint8_t g = here ? 5 : 15;
                canvas.rect(x + 1, y, 14, 2, g), canvas.rect(x + 1, y + 26, 14, 2, g), canvas.rect(x + 1, y, 2, 28, g), canvas.rect(x + 13, y, 2, 28, g);
            }
            char n[3] = {};
            simple_number(n, i + 1);
            canvas.text(x + (i < 9 ? 6 : 3), y + 4, n, here || kept ? 0 : 7);
            if (const int own = simple_icon_[i]) icon(canvas, x + 4, y + 16, small_icon(kKidIcons[own]), 7, here || kept ? 0 : 11);
            else if (kept || (here && !simple_none_)) icon(canvas, x + 4, y + 16, small_icon("NOTE"), 7, 0);
        }
        if (now_ < show_until_) {                          // (copied, pasted, a place taken)
            canvas.rect(0, 77, 128, 13, 15), say_mid(canvas, 64, 80, shown_, 0);
        } else if (copy_state_ != kNoCopy) {
            char t[24];
            copy_waits_text(t), say_mid(canvas, 64, 80, t, 15);
        } else if (asking_ == kAskNone) {                  // (the question is over them)
            say_mid(canvas, 64, 75, simple_copied_ ? "CHOISIS UNE PLACE" : "FLECHES, PUIS OK", 15);
            say_mid(canvas, 64, 84, "VALUE: TON DESSIN", 9);
        }
        say_mid(canvas, 64, 93, "FUNC+HAUT: COPIER", 9);
        say_mid(canvas, 64, 102, "FUNC+BAS: COLLER", 9);
        say_mid(canvas, 64, 111, "CLR: EFFACER", 9);
        draw_simple_tabs(canvas);
    }
    bool simple_none_ = false;                             // (the one open: nothing in it yet)
    bool simple_song_[kSimpleSlots] = {};
    uint8_t simple_icon_[kSimpleSlots] = {};               // (kept in JEU.BIN)
