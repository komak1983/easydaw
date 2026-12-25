    // ---- K7: the LOOPER as a cassette (simon: "less precise, much more fun"), a second way beside the normal one. F8, third page: MODE
    // (NORMAL, CALEE: on the bars, LIBRE: a tape whose speed is in the hand, read and written), how long, GARDE, VITESSE K7. A pad held
    // records over its loop, let go it plays; what changes is said in Groove::TapeMode and Takes::Tape. Included in EasyDaw (app.cpp),
    // after simple.inc, whose tape (tape_row_, tape_press, tape_off, look_tapes) is the same one.
    static constexpr int kTapeSpeedT = kStripT + Groove::kTapeSpeed, kTapeKeepT = kUnisonGapT;   // (on the LOOPER only)
    bool pencil_tape() const { return pencil_pages() && track_ == kVoice3 && pencil_page_ == 2 && !simple(); }
    bool tape_on() const { return !simple() && groove_.tape_mode() != Groove::kTapeOff; }
    bool tape_free() const { return !simple() && groove_.tape_mode() == Groove::kTapeFree; }
    // The screens where a pad held records: the base screen, and the settings' own page.
    bool tape_here() const { return tape_on() && track_ == kVoice3 && (mode_ == kPlaying || pencil_tape()); }
    bool tape_speed(int t) const { return !song_owner() && track_ == kVoice3 && t == kTapeSpeedT; }
    // SCRATCH's place is the tape's speed as long as it is free (simon): on its knob and in its menu, on the LOOPER only.
    int tape_target(int track, int t) const { return track == kVoice3 && t == kStripT + Groove::kScratch && tape_free() ? int(kTapeSpeedT) : t; }

    // A speed, in semitones and as many times: "+7 X1.50".
    static void tape_text(char *out, int v) {
        int n = 0;
        const int a = v < 0 ? -v : v;
        if (v) out[n++] = v < 0 ? '-' : '+';
        if (a > 9) out[n++] = char('0' + a / 10);
        out[n++] = char('0' + a % 10);
        const int by = int(enaga::dsp::semitones(float(v)) * 100.0f + 0.5f);
        for (const char c : {' ', 'X', char('0' + by / 100), '.', char('0' + by / 10 % 10), char('0' + by % 10)}) out[n++] = c;
        out[n] = 0;
    }
    // A notch a semitone, so that what is laid over is in tune; three only when the knob is spun flat out.
    void tape_speed_turn(int delta, const char *name) {
        const int k = Groove::kTapeSpeed, m = step_held_ >= 0 ? groove_.strip_movement(track_, k, step_held_) : kNoMovement;
        const int was = m != kNoMovement ? m : groove_.master_playhead() >= 0 && recording_ ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k);
        const int far = Groove::kTapeFar, to = was + delta;
        strip_value_turn(k, (to < -far ? -far : to > far ? far : to) - was, name);
    }

    // How a pad's loop is written: as many bars as asked, a longer one kept as it is.
    Takes::Tape tape_how(int row) const {
        Takes::Tape how;
        const int per_bar = groove_.steps_per_bar(kVoice3, 0);
        const bool three = groove_.length(kVoice3, 0) == 3 * per_bar, there = groove_.loop_length(row) > 1;
        how.free = groove_.tape_mode() == Groove::kTapeFree;
        how.keep = float(groove_.strip_now(kVoice3, Groove::kTapeKeep)) * (1.0f / float(kSoundMax));
        how.bars = groove_.tape_bars();
        if (three && how.bars > 1) how.bars = 3;                  // (a track of 3 bars: 1 or 3)
        while (how.bars > takes_.most() && how.bars > 1) how.bars = how.bars == 4 ? 2 : 1;   // (a slow tempo: 16 s at most)
        how.had = there ? loop_bars(row) : how.bars;
        if (there && (how.bars < how.had || how.bars % how.had)) how.bars = how.had;
        for (int st = 0; st < groove_.length(kVoice3, 0) && there; st++)
            if (groove_.step(kVoice3, row, st)) { how.first = st / per_bar % how.bars; break; }
        return how;
    }
    void tape_go(int row) { if (simple()) takes_.tape(row); else takes_.tape(row, tape_how(row)); }
    // Whether that pad can be written over; else why not.
    bool tape_ok(int row) {
        if (song_moves()) { show_text(simple() ? "STOP, PUIS TIENS PAD" : "STOP, PUIS REC + PAD"); return false; }   // (as the usual LOOPER: a song's bars are not the clock's)
        if (chanson_here(row)) { show_text("PAD 8: CHANSON"); return false; }
        if (stems_.holds(row)) { show_text("PISTE EXPORTEE"); return false; }
        if (groove_.loop_length(row) > 1 && !Shapes::plain(shapes_.at(kLoopSound + row))) { show_text("SON ETIRE: PAS DE K7"); return false; }
        return true;
    }
    // A loop with no note (taken off on the grid): it has to go round to be heard on the tape.
    void tape_note(int row) {
        const int per_bar = groove_.steps_per_bar(kVoice3, 0), long_ = loop_bars(row) * per_bar;
        if (groove_.loop_length(row) <= 1) return;
        for (int st = 0; st < groove_.length(kVoice3, 0); st++) if (groove_.step(kVoice3, row, st)) return;
        for (int st = 0; st < groove_.length(kVoice3, 0); st += long_) groove_.set_step(kVoice3, row, st, true), groove_.record_movement(kVoice3, row, kLength, st, note_length_of(long_));
    }
    void tape_pad(int row, int velocity) {
        selected_[kVoice3] = row;
        if (!tape_ok(row)) return;
        groove_.set_row_paused(kVoice3, row, false);
        tape_note(row);
        tape_press(row, velocity);
    }

    // The keys, a cassette on screen. true: nothing more to do.
    bool tape_key(int key, bool down) {
        if (!tape_here()) { if (down && tape_row_ >= 0) tape_off(); return false; }
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) return step_held_ < 0;   // (no steps on this screen)
        const bool arrow = key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT;
        if (func_ && (key == ENAGA_KEY_CLR || key == ENAGA_KEY_OK) && takes_.on()) {
            if (!down) return true;
            func_used_ = true;
            if (tape_row_ >= 0) tape_off(false), show_text("PRISE OUBLIEE"); else tape_then_ = key;   // (being put in place: then undone)
            return true;
        }
        if (func_ && (arrow || (mode_ == kPlaying && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)))) { func_used_ = true; return true; }                                     // (bars copied: not seen here)
        if (tape_row_ >= 0 && key == ENAGA_KEY_F2) return true;                                        // (REC: it records already)
        if (tape_row_ >= 0 && down && !func_) {
            // Held for that key, as on every screen: nothing recorded. Another screen: kept.
            const bool with = arrow || key == ENAGA_KEY_CLR || key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT || key == ENAGA_KEY_F5 || (key == ENAGA_KEY_F6 && now_ - tape_since_ < 600);
            if (with || key == ENAGA_KEY_F3 || key == ENAGA_KEY_F4 || key == ENAGA_KEY_F6 || key == ENAGA_KEY_F7 || key == ENAGA_KEY_F8) tape_off(!with);
        }
        if (mode_ != kPlaying || func_ || pad_held_row() >= 0) return false;
        return key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_OK || key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT;   // (notes, bars: not on this screen)
    }
    int tape_was_ = 0;
    void watch_tape() {                                    // (update())
        const int mode = groove_.tape_mode();
        if (tape_row_ >= 0 && !tape_here()) tape_off();
        if (tape_row_ >= 0 && song_clock_.running() && !takes_.on()) tape_go(tape_row_);
        if (takes_.on()) return;
        if (tape_was_ == Groove::kTapeFree && mode != tape_was_ && song_clock_.running()) takes_.regroup();   // (back on the bars)
        tape_was_ = mode;
        if (tape_then_ >= 0) { const int key = tape_then_; tape_then_ = -1; undo(key == ENAGA_KEY_CLR ? -1 : 1); }
    }

    // ---- Its page (F8): four settings.
    void tape_turn(int k, int delta) {
        const int mode = groove_.tape_mode(), bars = groove_.tape_bars(), by = delta > 0 ? 1 : -1;
        if (k < 2 && takes_.on()) { show_text("PRISE EN COURS"); return; }
        if (k == 0) {
            const int to = mode + by;
            if (to >= 0 && to <= Groove::kTapeFree) groove_.set_tape(to, tape_bars_), tape_look_ = 0;
            return;
        }
        if (mode == Groove::kTapeOff) { show_text("A: CALEE OU LIBRE"); return; }
        if (k == 1) { tape_bars_ = by > 0 ? (bars < 4 ? bars * 2 : 4) : bars > 1 ? bars / 2 : 1, groove_.set_tape(mode, tape_bars_); return; }
        if (k == 3 && mode != Groove::kTapeFree) { show_text("SEULEMENT EN LIBRE"); return; }
        target_turn(k == 2 ? int(kTapeKeepT) : int(kTapeSpeedT), delta);
    }
    int tape_bars_ = 2;
    static const char *tape_setting(int k) { static const char *const kNames[4] = {"MODE", "MESURES", "GARDE", "VITESSE"}; return kNames[k]; }
    void tape_reset(int k, bool reset) {
        if (k >= 2) target_clear(k == 2 ? int(kTapeKeepT) : int(kTapeSpeedT), reset);
        else if (reset && !takes_.on()) tape_bars_ = k ? 2 : tape_bars_, groove_.set_tape(k ? groove_.tape_mode() : int(Groove::kTapeOff), tape_bars_);
    }
    const char *tape_mode_name() const { const int m = groove_.tape_mode(); return m == Groove::kTapeOff ? "NORMAL" : m == Groove::kTapeBars ? "CALEE" : "LIBRE"; }
    void draw_tape_page(enaga::Canvas &canvas) {
        const int mode = groove_.tape_mode();
        if (mode != Groove::kTapeOff) tape_bars_ = groove_.tape_bars();
        for (int k = 0; k < 4; k++) {
            const int y = 30 + k * 10;
            const bool off = k > 0 && (mode == Groove::kTapeOff || (k == 3 && mode != Groove::kTapeFree));
            char letter[2] = {char('A' + k), 0}, text[16];
            canvas.rect(0, y, 9, 9, off ? 5 : 15);
            canvas.text(2, y + 1, letter, 0);
            say(canvas, 11, y + 1, tape_setting(k), off ? 6 : 15);
            if (k == 1) label(text, "", tape_bars_, false);
            else if (k == 2) label(text, "", groove_.strip_now(kVoice3, Groove::kTapeKeep), false);
            else if (k == 3) tape_text(text, groove_.strip_now(kVoice3, Groove::kTapeSpeed));
            say_right(canvas, 128, y + 1, k == 0 ? tape_mode_name() : text, off ? 6 : 15);
        }
        draw_cassette(canvas, 34, 73, 60, 32, mode == Groove::kTapeOff ? 5 : 13);
        const char *const what = mode == Groove::kTapeOff ? "LE LOOPER HABITUEL" : tape_row_ >= 0 ? "J'ENREGISTRE" : "TIENS UN PAD";
        say(canvas, 2, 109, now_ < show_until_ ? shown_ : what, 15);
    }

    // ---- The screen: the 8 pads' tapes, each with its own head, and a cassette that turns as the tape does.
    float reel_at_ = 0.0f;
    uint32_t reel_since_ = 0;
    void draw_reel(enaga::Canvas &canvas, int x, int y, int r, uint8_t grey) {
        for (int dy = -r; dy <= r; dy++) {
            int w = 0;
            while ((w + 1) * (w + 1) + dy * dy <= r * r + r / 2) w++;
            canvas.rect(x - w, y + dy, 2 * w + 1, 1, grey);
        }
        for (int s = 0; s < 3; s++) {                      // three teeth, that show it turning
            const float a = reel_at_ + float(s) * (1.0f / 3.0f), c = enaga::dsp::sin_turns(a - float(int(a)) + 0.25f), d = enaga::dsp::sin_turns(a - float(int(a)));
            for (int i = 1; i < r; i++) canvas.rect(x + int(c * float(i) + 16.5f) - 16, y + int(d * float(i) + 16.5f) - 16, 1, 1, 0);
        }
    }
    void draw_cassette(enaga::Canvas &canvas, int x, int y, int w, int h, uint8_t grey) {
        const uint32_t ms = now_ - reel_since_;
        reel_since_ = now_;
        if (song_clock_.running() && ms < 500) {
            reel_at_ += float(ms) * 0.0006f * (tape_free() ? enaga::dsp::semitones(float(groove_.strip_now(kVoice3, Groove::kTapeSpeed))) : 1.0f);
            reel_at_ -= float(int(reel_at_));
        }
        const bool rec = tape_row_ >= 0 && takes_.state() == Takes::kTape;
        canvas.rect(x + 1, y, w - 2, h, grey), canvas.rect(x, y + 1, w, h - 2, grey);
        canvas.rect(x + 2, y + 2, w - 4, h - 4, rec && (now_ / 250) % 2 ? 6 : 2);
        const int mid = y + h / 2 - 1, r = h / 4;
        canvas.rect(x + w / 4 - r - 2, mid - r - 1, w / 2 + 2 * r + 5, 2 * r + 3, 0);
        draw_reel(canvas, x + w / 4, mid, r, grey), draw_reel(canvas, x + w - w / 4, mid, r, grey);
        canvas.rect(x + w / 4 + 2, y + h - 3, w - w / 2 - 4, 3, grey);
    }
    void draw_tape_screen(enaga::Canvas &canvas) {
        look_tapes();
        const int top = row_top(), high = row_high();
        const bool playing = song_clock_.running(), free = tape_free();
        const double bars = double(song_clock_.state().position) / (double(enaga::clock::sixteenth_ticks) * kSteps);
        for (int r = 0; r < kRows; r++) {
            const int y = top + r * high, mid = y + high / 2 - 1;
            const bool here = r == selected_[kVoice3], on = r == tape_row_, quiet = groove_.row_paused(kVoice3, r);
            if (here) canvas.rect(0, y - 1, 128, high, 3);
            if (stems_.holds(r) || chanson_here(r)) { say(canvas, 2, y, stems_.holds(r) ? "PISTE EXPORTEE" : "CHANSON", here ? 13 : 7); continue; }
            const Takes::Tape how = tape_how(r);
            float at = -1.0f;
            if (playing && free) at = groove_.tape_now(r).at;
            else if (playing) at = float((bars - double(how.first)) / double(how.bars));
            at -= float(int(at < 0.0f ? at - 1.0f : at));
            const int head = playing ? int(at * float(kTapeWide)) & (kTapeWide - 1) : -1;
            if (on && head >= 0 && takes_.state() == Takes::kTape) {
                const float v = takes_.level() * 12.0f;
                tape_wave_[r][head] = uint8_t(v > 9.0f ? 9.0f : v + 0.7f);
            }
            const int part = kTapeWide / how.bars;
            for (int x = 0; x < kTapeWide; x++) {
                const int h = tape_wave_[r][x] * (high - 2) / 9;
                if (h > 1) canvas.rect(2 * x, mid - h / 2, 2, h, on ? 15 : quiet ? 4 : here ? 13 : 9);
                else canvas.pixel(2 * x, mid, here ? 7 : 4);
                if (x && x % part == 0) canvas.rect(2 * x, y, 1, high - 2, here ? 7 : 5);   // (its bars)
            }
            if (head >= 0) canvas.rect(2 * head, y - 1, 2, high, 15);
            if (r & 1) render_pending();
        }
        const int row = selected_[kVoice3];
        if (step_held_ < 0 && band_ && band_func() && now_ >= show_until_) {
            const Band more = band_funcs(true);
            band_line(canvas, 1, 105, more.one), band_line(canvas, 1, 115, more.two);
            return;
        }
        draw_cassette(canvas, 86, 95, 42, 22, 13);
        const bool wait = takes_.on() && takes_.state() == Takes::kPut;
        say(canvas, 2, 96, tape_row_ >= 0 ? "J'ENREGISTRE" : wait ? "UN INSTANT" : groove_.loop_length(row) > 1 ? row_name(row) : "TIENS UN PAD", 15);
        char text[16];
        if (free) tape_text(text, groove_.strip_now(kVoice3, Groove::kTapeSpeed));
        else {
            const int bars = tape_how(row).bars;
            copy_bytes(text, "1 MESURE", 9), text[0] = char('0' + bars);
            if (bars > 1) text[8] = 'S', text[9] = 0;
        }
        say(canvas, 2, 107, text, free ? 15 : 11);
        if (free && groove_.strip_moving(kVoice3, Groove::kTapeSpeed)) auto_mark(canvas, 58, 107, 12);
        if (now_ < show_until_) say(canvas, 2, 118, shown_, 15);
        else say(canvas, 2, 118, free ? "K7 LIBRE   D:VITESSE" : "K7 CALEE", 7);
    }
