    // ---- The AUTOMATIONS screen (F7 held; simon, 25 Dec): the seven tracks and GLOBAL, a line each: how many settings move and the
    // curve of one of them over its loop. OK: that line's settings one by one. CLR takes away what is chosen, held all that is shown.
    // It is GLOBAL with another drawing (mode_ kOverview, autos_ not 0): UP / DOWN, LEFT / RIGHT, A-D, REC are its own.
    // An automation: a kind and which one (auto_code), as the engine keeps it, so that a setting the instrument chosen now doesn't have is
    // counted and cleared too. Several of one name (the kit's and each drum's own, a voice's pads) are one here, as CLR + the knob does.
    enum AutoKind : int { kAutoParam, kAutoMix, kAutoTone, kAutoSynth, kAutoStrip, kAutoMute, kAutoKnobs, kAutoSong };
    static constexpr int kAutoMost = 48, kAutoWide = 80, kAutoRows = 7, kAutoNarrow = 42;   // (most names a line; points of a curve; of the list's)
    int autos_ = 0;                                    // 0 not shown, 1 the 8 lines, 2 the settings of the line chosen
    int autos_from_ = 0;                               // what F7 goes back to (kPlaying, kOverview)
    int autos_pick_ = 0, autos_top_ = 0;                 // the setting chosen there, the first one shown
    int autos_look_ = 0;                               // what is looked at next: a line, or a setting, a frame
    int16_t autos_count_[kTrackCount + 1] = {};
    int8_t autos_curve_[kTrackCount + 1][kAutoWide] = {};
    uint16_t autos_first_[kTrackCount + 1] = {};       // whose curve that is, on the 8 lines
    uint16_t autos_list_[kAutoMost] = {};              // the line chosen's
    int autos_count() const { int n = 0; for (int i = 0; i <= kSongLine; i++) n += autos_count_[i]; return n; }
    static uint16_t auto_code(int kind, int k) { return uint16_t(kind << 10 | k); }

    // As if that line were the one chosen, its whole track (no pad's own).
    template <class F> void with_line(int i, F f) {
        const int line = line_, track = track_, drum = drum_one_;
        line_ = i, drum_one_ = -1;
        if (i != kSongLine) track_ = kTrackOrder[i];
        f();
        line_ = line, track_ = track, drum_one_ = drum;
    }
    // Whether a target (target_name) is that setting: any drum's or pad's own, or the kit's over them.
    bool target_is(int t, int kind, int k) const {
        const int synth = track_ == kDrums ? drum_k(t) : t >= 8 && t < 12 ? t - 8 : mod2_target(t) ? t - kModT2 + 12 : t >= kModT + 4 && t < kStripT ? t - kModT : -1;
        if (kind == kAutoSynth) return synth == k;
        if (kind == kAutoParam) return t < 8 ? effect_param(t % 4, t >= 4) == k : t >= 20 && t < 25 && kStepParams[t - 20] == k;
        if (kind != kAutoStrip) return false;
        if (k >= Groove::kPadOwn && k < Groove::kDrumCut) return is_voice(track_) && pad_kind(t) == (k - Groove::kPadOwn) % 8;
        const bool drum = t == kSwingT || vary_target(t) || body_target(t) || cut_target(t) || (t >= kFlangeT && t < kFlangeT + 2) || (t >= kRingT && t < kRingT + 2);
        if (track_ != kDrums || !drum) return t >= kStripT && synth < 0 && drum_k(t) < 0 && !clock_target(t) && !(track_ != kDrums && drum && !vary_target(t)) && strip_own(t) == k;
        for (int r = 0; r < kRows; r++) if (drum_strip(t, r) == k) return true;
        return k == (vary_target(t) ? Groove::kGhost + (t - kVaryT) : t == kSwingT ? int(Groove::kKitSwing) : body_target(t) ? Groove::kKitBody + (t - kBodyT)
                     : cut_target(t) ? -1 : t >= kRingT ? Groove::kKitRing + (t - kRingT) : Groove::kKitFlange + (t - kFlangeT));
    }
    // The target a knob turns for it; -1: none (one this instrument doesn't have, MUET, STEP + A-D).
    int auto_target(int code) const {
        int kind = code >> 10, k = code & 1023;
        if (kind == kAutoSong) return k;
        if (kind == kAutoMix) return 16 + k;
        if (kind == kAutoTone) return 12 + k;
        if (kind == kAutoMute || kind == kAutoKnobs) return -1;
        if (track_ == kDrums) {                        // the kit's own go by the names of what they go over
            if (kind == kAutoStrip && k >= Groove::kKit && k < Groove::kKit + Groove::kDrumSynth) kind = kAutoSynth, k -= Groove::kKit;
            for (int p = 0; p < kParamCount && kind == kAutoStrip; p++) if (Groove::kit_move(p) == k) kind = kAutoParam, k = p;
            for (int w = 0; w < kMixCount && kind == kAutoParam; w++) if (kDrumMixOf[w] == k) return 16 + w;
        }
        for (int t = 0; t < 128; t++) if (target_is(t, kind, k)) return t;
        return -1;
    }
    const char *auto_name(int code) {
        const int kind = code >> 10, k = code & 1023;
        if (kind == kAutoSong) return kSongNames[k];
        if (kind == kAutoTone) return kToneNames[k];
        if (kind == kAutoMute) return "MUET";
        if (kind == kAutoKnobs) return "STEP + A-D";
        const int t = auto_target(code);
        if (t < 0) return "AUTRE";                     // (one this instrument doesn't have)
        if (t >= 16 && t < 16 + kMixCount) return kMixNames[t - 16];
        const char *const name = target_name(t);
        return name[0] == '>' ? name + 2 : name;       // ("> REVERB")
    }
    bool auto_moving(int code) const {
        const int kind = code >> 10, k = code & 1023, t = track_;
        switch (kind) {
        case kAutoSong: return groove_.has_master_movements(k);
        case kAutoMix: return groove_.mix_moving(t, k);
        case kAutoTone: return groove_.tone_moving(t, k);
        case kAutoStrip: return groove_.strip_moving(t, k);
        case kAutoMute: return groove_.has_mute_movements(t);
        case kAutoKnobs: return groove_.has_knob_mods(t);
        default: return auto_row(code) >= 0;
        }
    }
    int auto_row(int code) const {                     // the first of its rows that moves; -1: none
        const int k = code & 1023, synth = code >> 10 == kAutoSynth;
        for (int r = 0; r < kRows; r++) if (synth ? (r == 0 || track_ == kDrums) && groove_.synth_moving(track_, r, k) : groove_.has_movements(track_, r, k)) return r;
        return -1;
    }
    template <class F> void each_auto(F f) {           // all that moves on that line (with_line)
        const auto look = [&](int kind, int count) { for (int k = 0; k < count; k++) if (auto_moving(auto_code(kind, k))) f(int(auto_code(kind, k))); };
        if (song_owner()) { look(kAutoSong, kMasterAll); return; }
        look(kAutoMix, kMixCount);
        for (int p = 0; p < kParamCount; p++) if (!note_param(p) && auto_moving(auto_code(kAutoParam, p))) f(int(auto_code(kAutoParam, p)));
        look(kAutoSynth, track_ == kDrums ? int(Groove::kDrumSynth) : melodic_slot(track_) >= 0 ? int(Groove::kMelodicSynth) : 0);
        look(kAutoStrip, Groove::strip_count(track_));
        look(kAutoTone, has_tones() ? int(kToneSettings) : 0);
        look(kAutoMute, 1), look(kAutoKnobs, 1);
    }
    int auto_find(uint16_t *list) {                    // the line's (with_line), a name once; how many
        int n = 0;
        const char *names[kAutoMost];
        each_auto([&](int code) {
            const char *const name = auto_name(code);
            for (int i = 0; i < n; i++) if (same_name(names[i], name)) return;
            if (n < kAutoMost) names[n] = name, list[n++] = uint16_t(code);
        });
        return n;
    }
    void auto_clear(int code) {                        // that one, on the line (with_line)
        const int kind = code >> 10, k = code & 1023, t = track_;
        if (kind == kAutoSong) groove_.clear_master_movements(k);
        else if (kind == kAutoMix) groove_.clear_mix_movements(t, k);
        else if (kind == kAutoTone) groove_.clear_tone_movements(t, k);
        else if (kind == kAutoStrip) groove_.clear_strip_movements(t, k);
        else if (kind == kAutoMute) groove_.clear_mute_movements(t);
        else if (kind == kAutoKnobs) groove_.clear_knob_mods(t);
        else for (int r = 0; r < kRows; r++)
            if (kind == kAutoSynth) { if (r == 0 || t == kDrums) groove_.clear_synth_movements(t, r, k); } else groove_.clear_movements(t, r, k);
    }
    void autos_clear_line(int i) { with_line(i, [&]() { each_auto([&](int code) { auto_clear(code); }); }); }

    // A pad's own ACCELERE (SPLIT, the LOOPER), kept the other way round as the track's (rush_target).
    bool pad_rush(int k) const { return (track_ == kVoice || track_ == kVoice3) && k >= Groove::kPadOwn && k < Groove::kDrumCut && (k - Groove::kPadOwn) % 8 == Groove::kPadSlow; }
    // One curve's own loop (simon, 25 Dec), 1/2 to 16 bars, or its line's (Groove::set_lane_apart, set_auto_apart): its lane in the engine, how
    // long it goes round, where it is. MUET, STEP + A-D stay on the steps.
    int auto_lane(int code, int row) const {
        const int kind = code >> 10, k = code & 1023;
        return kind == kAutoMix ? mix_lane(track_, k) : kind == kAutoTone ? tone_lane(track_, k) : kind == kAutoStrip ? strip_lane(track_, k)
             : kind == kAutoSynth ? synth_lane(track_, row < 0 ? 0 : row, k) : kind == kAutoParam ? groove_.param_lane(track_, row < 0 ? 0 : row, k) : -1;
    }
    int auto_lane(int code) const { return auto_lane(code, code >> 10 == kAutoParam || code >> 10 == kAutoSynth ? auto_row(code) : 0); }
    int auto_apart(int code) const { return code >> 10 == kAutoSong ? groove_.auto_apart(code & 1023) : groove_.lane_apart(auto_lane(code)); }   // 0: its line's
    int auto_steps(int code) const {
        if (code >> 10 == kAutoSong) return groove_.master_steps(code & 1023);
        const int lane = auto_lane(code);
        return lane < 0 ? groove_.song_steps() : groove_.loop_steps(track_, lane);
    }
    int auto_step(int code) const {
        if (code >> 10 == kAutoSong) return groove_.master_step(code & 1023);
        const int lane = auto_lane(code);
        return lane < 0 ? groove_.master_playhead() : groove_.loop_step(track_, lane);
    }
    // LEFT / RIGHT on a line opened: the curve chosen's loop alone, a notch from where it is. On its line's own length it is its line's
    // again, and follows it; the others never move.
    void autos_loop_turn(int by) {
        if (autos_count_[line_] == 0) return;
        with_line(line_, [&]() {
            const int code = autos_list_[autos_pick_], now = auto_steps(code) / Groove::kHalf, line = line_steps() / Groove::kHalf;
            if (!song_owner() && auto_lane(code) < 0) { show_text("SA BOUCLE: LE BLOC"); return; }   // (MUET, STEP + A-D, a note's roll)
            const bool blocks = on_line() && line_halves() == 0;
            int to = halves_by(now, by);
            if (to != now) {
                const int own = to == line ? 0 : to;
                const char *const name = auto_name(code);
                end_touches();
                bool room = true;
                if (song_owner()) groove_.set_auto_apart(code & 1023, own);
                else each_auto([&](int c) {            // (all of that name, as CLR)
                    if (!same_name(auto_name(c), name)) return;
                    const int kind = c >> 10;
                    for (int r = 0; r < kRows; r++) {
                        if (r > 0 && kind != kAutoParam && kind != kAutoSynth) break;
                        if (kind == kAutoSynth ? (r > 0 && track_ != kDrums) || !groove_.synth_moving(track_, r, c & 1023) : kind == kAutoParam && !groove_.has_movements(track_, r, c & 1023)) continue;
                        if (const int lane = auto_lane(c, r); lane >= 0) room = groove_.set_lane_apart(track_, lane, own) && room;
                        render_pending();
                    }
                });
                if (!room) { show_text("$  PLUS DE PLACE"); return; }
                if (own == 0) to = 0;
            } else to = auto_apart(code);
            if (to == 0 && blocks) show_text("COMME LA LIGNE: BLOC");
            else if (to == 0) say_halves("LIGNE: ", line);
            else say_halves("BOUCLE $  ", to);
        });
        autos_fresh();
    }
    // A setting's value at a step of the line's loop: its movement there, else where it is set.
    int auto_value(int code, int row, int step) const {
        const int kind = code >> 10, k = code & 1023, t = track_;
        if (kind == kAutoSong) return or_set(groove_.master_movement(k, step), groove_.master(k));
        if (kind == kAutoMute) return step < kMaxSteps && groove_.mute_written(t, step) ? 1 : 0;
        if (kind == kAutoKnobs) return 0;
        const int lane = auto_lane(code, row), at = lane >= 0 && groove_.lane_own(lane) ? Groove::kExact + step : step;
        if (kind == kAutoMix) return or_set(groove_.mix_movement(t, k, at), groove_.mix(t, k));
        if (kind == kAutoTone) return or_set(groove_.tone_movement(t, k, at), groove_.tone(t, k));
        if (kind == kAutoStrip) { const int v = or_set(groove_.strip_movement(t, k, at), groove_.strip_get(t, k)); return strip_over(k) || pad_rush(k) ? -v : v; }
        if (kind == kAutoSynth) { const int v = or_set(groove_.synth_movement(t, row, k, at), groove_.synth_get(t, row, k)); return t == kDrums ? v : synth_shown(t, k, v); }
        const int length = groove_.length(t, row);
        return or_set(groove_.movement(t, row, k, at >= Groove::kExact || length <= 0 ? at : at % length), groove_.param(t, row, k));
    }
    // VALUE on a line opened (simon, 25 Dec): the curve chosen drawn again where the playhead passes, by the same way as A-D in REC, for
    // what that curve is: the drum's or the pad's whose own it is, else the whole track's, whatever pad is held meanwhile. REC off
    // or stopped, nothing moves: a knob would clear the automation there.
    bool autos_drawing() const { return recording_ && song_clock_.running() && (on_line() ? groove_.rec_step(track_) : groove_.master_step()) >= 0; }
    void autos_draw_turn(int delta) {
        if (autos_count_[line_] == 0) return;
        if (!autos_drawing()) { show_text("REC+PLAY, PUIS VALUE"); return; }
        with_line(line_, [&]() {
            const int code = autos_list_[autos_pick_], kind = code >> 10, k = code & 1023, t = auto_target(code);
            if (t < 0 && kind != kAutoParam) { show_text("PAS AVEC VALUE"); return; }
            const int chosen = selected_[track_], step = step_held_;
            int row = kind == kAutoParam || kind == kAutoSynth ? auto_row(code) : -1, moving = 0;
            for (int r = 0; r < kRows; r++) {
                if (kind == kAutoParam) moving += groove_.has_movements(track_, r, k);
                else if (kind == kAutoStrip && track_ == kDrums && t >= kStripT && drum_strip(t, r) == k) row = r;
            }
            if (kind == kAutoStrip && is_voice(track_) && k >= Groove::kPadOwn && k < Groove::kDrumCut) row = (k - Groove::kPadOwn) / 8;
            const bool own = row >= 0 && (track_ == kDrums || (is_voice(track_) && moving <= 1));   // (KEY's 8 pads together: all of them)
            if (row >= 0) selected_[track_] = row;
            step_held_ = -1, held_as_ = own ? row : kNoneHeld;
            if (t >= 0) target_turn(t, delta); else turn(k, delta, "AUTRE", false);   // (a pad's VOLUME, on a voice)
            selected_[track_] = chosen, step_held_ = step, held_as_ = kHandsHeld;
        });
    }
    int line_steps() const { return on_line() ? groove_.loop_steps(track_) : groove_.master_steps(); }
    int line_step() const { return on_line() ? groove_.loop_step(track_) : groove_.master_step(); }
    void auto_curve(int code, int8_t *out, int wide) const {
        const int steps = auto_steps(code), row = code >> 10 == kAutoParam || code >> 10 == kAutoSynth ? auto_row(code) : 0;
        for (int x = 0; x < wide; x++) {
            int v = row < 0 ? 0 : auto_value(code, row, x * steps / wide);
            if (code == auto_code(kAutoSong, kMasterDub)) v = v * 127 / Dub::kMost;   // (its whole way in a byte)
            out[x] = int8_t(v < -127 ? -127 : v > 127 ? 127 : v);
        }
    }
    // A look a frame, at one line or one setting: all at once would push the sound's code out of the cache.
    void autos_look() {
        if (autos_ == 1) {
            const int i = autos_look_ = (autos_look_ + 1) % (kSongLine + 1);
            with_line(i, [&]() {
                uint16_t list[kAutoMost];
                autos_count_[i] = int16_t(auto_find(list));
                if (autos_count_[i]) autos_first_[i] = list[0], auto_curve(list[0], autos_curve_[i], kAutoWide);
            });
            return;
        }
        const bool drawn = autos_drawing() && (now_ & 32);   // (being drawn: the one chosen half of the time)
        if (!drawn && ++autos_look_ > kAutoRows) autos_look_ = 0;
        const auto look = [&]() {
            if (drawn) { if (autos_pick_ < autos_count_[line_]) auto_curve(autos_list_[autos_pick_], autos_curve_[autos_pick_ - autos_top_], kAutoNarrow); return; }
            if (autos_look_ == 0) { autos_list_look(); return; }
            const int i = autos_top_ + autos_look_ - 1;
            if (i < autos_count_[line_]) auto_curve(autos_list_[i], autos_curve_[autos_look_ - 1], kAutoNarrow);
        };
        with_line(line_, look);
    }
    void autos_list_look() {                           // (the line chosen; its place in the list kept in it)
        autos_count_[line_] = int16_t(auto_find(autos_list_));
        const int n = autos_count_[line_];
        autos_pick_ = autos_pick_ >= n ? (n ? n - 1 : 0) : autos_pick_;
        autos_top_ = autos_pick_ < autos_top_ ? autos_pick_ : autos_pick_ >= autos_top_ + kAutoRows ? autos_pick_ - kAutoRows + 1 : autos_top_;
        if (autos_top_ > 0 && autos_top_ + kAutoRows > n) autos_top_ = n > kAutoRows ? n - kAutoRows : 0;
    }
    void autos_fresh() {                               // everything looked at now (opened, a line chosen, something cleared)
        if (autos_ == 2) { with_line(line_, [&]() { autos_list_look(); }); autos_look_ = 0; for (int i = 0; i < kAutoRows; i++) autos_look(), render_pending(); return; }
        for (int i = 0; i <= kSongLine; i++) autos_look(), render_pending();
    }

    void autos_open() {                                // F7 held, from any screen; again: back
        if (autos_) { autos_close(); return; }
        if (simple() || on_chain()) return;
        autos_from_ = mode_ == kOverview ? kOverview : kPlaying;
        if (mode_ != kOverview) leave_sampling();
        if (mode_ != kOverview) { line_ = kSongLine; for (int i = 0; i < kTrackCount; i++) if (kTrackOrder[i] == track_) line_ = i; }   // (the track played: its line)
        mode_ = kOverview, bank_ = clr_bank_ = -1, autos_ = 1;
        show_until_ = 0;
        autos_fresh();
    }
    void autos_close() { autos_ = 0; mode_ = Mode(autos_from_); bank_ = clr_bank_ = -1; }
    bool autos_shown() const { return autos_ != 0 && mode_ == kOverview; }
    bool autos_key(int key) {                          // the keys that are not GLOBAL's (overview_key)
        switch (key) {
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN: {
            const int by = key == ENAGA_KEY_UP ? -1 : 1;
            if (autos_ == 1) { choose_line(by), line_until_ = 0; return true; }
            const int n = autos_count_[line_];
            if (n > 1) autos_pick_ = (autos_pick_ + by + n) % n, autos_fresh();
            return true;
        }
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT:
            if (autos_ == 2) { autos_loop_turn(key == ENAGA_KEY_LEFT ? -1 : 1); return true; }
            auto_turn(key == ENAGA_KEY_LEFT ? -1 : 1), autos_fresh(); return true;
        case ENAGA_KEY_OK:
            if (autos_ == 1 && autos_count_[line_] == 0) { show_text("PAS D'AUTOMATION ICI"); return true; }
            autos_ = 3 - autos_, autos_pick_ = autos_top_ = 0, autos_fresh();
            return true;
        case ENAGA_KEY_PUSH_VALUE:
            if (autos_ == 1) set_amplitude(amplitude_ ? 0 : amplitude_back_);   // (a line opened: VALUE draws, nothing to push)
            return true;
        case ENAGA_KEY_SELECT_LEFT: case ENAGA_KEY_SELECT_RIGHT: return true;   // (the blocks: not shown here)
        default: return false;
        }
    }
    const char *line_name() { return line_ == kSongLine ? "GLOBAL" : track_title(groove_, track_); }
    void autos_clr_once() {                            // CLR: the line, or the setting, chosen
        autos_fresh();
        if (autos_count_[line_] == 0) { show_text("PAS D'AUTOMATION ICI"); return; }
        end_touches();                                 // (REC on: the hand no longer writes them)
        if (autos_ == 1) { clearing(line_name(), "$  OTEES", [&]() { autos_clear_line(line_); }); autos_fresh(); return; }
        const char *name = "";
        with_line(line_, [&]() { name = auto_name(autos_list_[autos_pick_]); });
        clearing(name, "$  OTEE", [&]() {
            with_line(line_, [&]() { each_auto([&](int code) { if (same_name(auto_name(code), name)) auto_clear(code); }); });
        });
        if (autos_count_[line_] == 1) autos_ = 1;      // (its last one: the 8 lines again)
        autos_fresh();
    }
    void autos_clr_all() {                             // held: all that is shown, asked
        autos_fresh();
        if ((autos_ == 1 ? autos_count() : int(autos_count_[line_])) == 0) { show_text("PAS D'AUTOMATION ICI"); return; }
        ask_row_ = autos_ == 1 ? -1 : line_;
        ask(kAskAutos);
    }
    void autos_answer() {
        end_touches();
        clearing(ask_row_ < 0 ? "AUTOMATIONS" : line_name(), "$  OTEES", [&]() {
            for (int i = 0; i <= kSongLine; i++) if (ask_row_ < 0 || i == ask_row_) autos_clear_line(i), render_pending();
        });
        if (autos_) autos_ = 1, autos_fresh();
    }
    void autos_asked(char *out) const {                // "(13 AUTOMATIONS)"
        int n = 0;
        const int count = ask_row_ < 0 ? autos_count() : int(autos_count_[ask_row_]);
        char number[12];
        label(number, "", count, false);
        add_text(out, n, "("), add_text(out, n, number[0] == ' ' ? number + 1 : number), add_text(out, n, count > 1 ? " AUTOMATIONS)" : " AUTOMATION)");
    }

    // The curve over its loop, a line at each bar, as tall as it moves (a small movement is still seen), and the playhead.
    void draw_curve(enaga::Canvas &canvas, const int8_t *v, int x0, int wide, int y, int h, uint8_t grey, int steps, int step) {
        for (int s = 0; s < steps; s += kSteps) canvas.rect(x0 + s * wide / steps, y, 1, h, 3);
        canvas.rect(x0 + wide - 1, y, 1, h, 3);
        if (step >= 0) canvas.rect(x0 + step * wide / steps, y, 1, h, 8);
        int lo = v[0], hi = v[0];
        for (int x = 1; x < wide; x++) lo = v[x] < lo ? v[x] : lo, hi = v[x] > hi ? v[x] : hi;
        const int middle = lo + hi, span = hi - lo < 16 ? 16 : hi - lo;
        int was = 0;
        for (int x = 0; x < wide; x++) {
            const int at = y + h - 1 - ((2 * v[x] - middle + span) * (h - 1) + span) / (2 * span);
            const int a = x == 0 || was == at ? at : was < at ? was + 1 : at, b = x == 0 || was == at ? at : was < at ? at : was - 1;
            canvas.rect(x0 + x, a, 1, b - a + 1, grey);
            was = at;
        }
    }
    void draw_autos_screen(enaga::Canvas &canvas) {
        autos_look();
        const int top = thin_ ? 13 : 17;               // (the help band is taller)
        if (thin_) canvas.rect(0, 0, 113, kThin, 15);  // (play or stop stay at the right)
        char text[22];
        if (autos_ == 1) {
            if (thin_) canvas.text(2, 2, "AUTOMATIONS", 0);
            for (int i = 0; i <= kSongLine; i++) {
                if (i & 1) render_pending();
                const int y = top + i * 13, n = autos_count_[i];
                const uint8_t grey = n ? 12 : 5;
                if (i == kSongLine) canvas.text(1, y + 2, "GLOB", grey);
                else {
                    icon(canvas, 2, y, track_icon(groove_.kind(kTrackOrder[i])), kIconSize, grey);
                    const char number[2] = {char('1' + i), 0};
                    canvas.text(15, y + 2, number, grey);
                }
                if (n) {
                    const uint8_t line = i == line_ ? 15 : 10;
                    with_line(i, [&]() { draw_curve(canvas, autos_curve_[i], 27, kAutoWide, y, 11, line, auto_steps(autos_first_[i]), auto_step(autos_first_[i])); });
                    if (n < 10) auto_mark(canvas, 109, y + 2, 9);
                    number_right(canvas, 127, y + 2, n, 15);
                } else canvas.rect(27, y + 5, kAutoWide, 1, 3), canvas.text(121, y + 2, "-", 5);
                if (i == line_) line_frame(canvas, y - 1, 13);
            }
        } else {
            const int count = autos_count_[line_];
            int n = 0;
            if (line_ != kSongLine) { const char number[3] = {trk_number(track_), ' ', 0}; add_text(text, n, number); }
            add_text(text, n, tr(line_name()));
            if (thin_) canvas.text(2, 2, text, 0), number_right(canvas, 111, 2, count, 0), auto_mark(canvas, count < 10 ? 92 : 86, 2, 0);
            for (int i = 0; i < kAutoRows && autos_top_ + i < count; i++) {
                if (i & 1) render_pending();
                const int y = top + 1 + i * 14;
                const bool chosen = autos_top_ + i == autos_pick_;
                const char *name = "";
                const int code = autos_list_[autos_top_ + i];
                int steps = kSteps, step = -1, apart = 0;
                with_line(line_, [&]() { name = tr(auto_name(code)), steps = auto_steps(code), step = auto_step(code), apart = auto_apart(code); });
                char short_name[11] = {};
                for (int c = 0; c < 10 && name[c]; c++) short_name[c] = name[c];
                put_text(canvas, 3, y + 3, short_name, chosen ? 15 : 11);
                draw_curve(canvas, autos_curve_[i], 65, kAutoNarrow, y, 12, chosen ? 15 : 9, steps, step);
                char length[8];                        // (its loop in bars: white, its own; grey, its line's)
                const int letters = halves_text(length, steps / Groove::kHalf);
                canvas.text(126 - 6 * letters, y + 3, length, apart ? 15 : 7);
                if (chosen) line_frame(canvas, y - 1, 14);
            }
            if (count > kAutoRows) canvas.rect(127, top + autos_top_ * 98 / count, 1, kAutoRows * 98 / count, 9);
        }
        if (now_ < show_until_) { say(canvas, 1, 121, shown_, 15); return; }
        if (autos_ == 2) { band_line(canvas, 1, 121, autos_drawing() ? "OK:RETOUR VALUE:TRACE" : "OK:RETOUR REC:TRACER"); return; }
        // The line's loop (LEFT / RIGHT), and how much everything moves (VALUE).
        int n = 0;
        text[n++] = '{', text[n++] = '}', text[n++] = ':';
        const int halves = line_halves();
        text[n] = 0;
        if (halves == 0) add_text(text, n, tr("BLOC")); else { n += auto_length(text + n); add_text(text, n, tr(" MES.")); }
        band_line(canvas, 1, 121, text);
        n = 0;
        add_text(text, n, "VALUE:"), percent_text(text + n, amplitude_);
        band_line(canvas, 128 - 6 * text_length(text), 121, text);
    }
