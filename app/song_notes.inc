    // ---- The notes played over the song (inside chain.inc; simon, 26 Dec): one long track along it. With REC, what the pads play (TRK held: which track)
    // is kept with the place where it is, at its exact moment: the same TRK adds to what is there, another one takes the bar for itself. They sound over the
    // morceaux's own notes, never in their place; a TRK cut cuts the morceau's alone. F7, tab NOTES: chosen one by one, laid with the STEPs, set with A-D.
    static constexpr uint32_t kNoNote = 0xffffffffu, kNoteStep = kBarTicks / kSteps;
    bool notes_tab_ = false;
    uint32_t note_key_ = kNoNote;                      // the note chosen (chain::Note::key)
    int note_bar_ = 0;                                 // the bar of the place shown, the STEPs' own
    int note_knob_ = -1;
    uint32_t note_turned_ = 0, note_seen_ = 0;         // (when the hand was last on them: else the screen follows the song)
    bool notes_taken_ = false;                         // this go with REC has notes already: FUNC + CLR takes all of it back
    struct NoteHand { bool on = false; uint32_t key = 0, from = 0, left = 0; };   // held now; since when, how much of the place was left
    NoteHand note_hand_[kTrackCount][kRows];
    int note_step_ = -1, note_ask_ = -1;               // the STEP held there; the one whose bar is another TRK's (asked)
    bool note_was_ = false, note_step_used_ = false;
    uint32_t note_step_at_ = 0;
    bool notes_here() const { return on_chain() && chain_view_ == kChainAutos && notes_tab_ && !song_lines_; }

    // ---- played with REC ----
    void note_down(int t, int row, int velocity, int shift) {   // (shift: over the octave of the pads, a MIDI note's)
        if (!recording_ || !song_plays() || simple() || decks_.changes() != chain_changes_) return;
        const enaga::clock::State st = song_clock_.state();
        const chain::Playing &p = decks_.playing();
        // Heard with the song as it sounds now, which was sequenced kStepsLate ago: there it will play again.
        const float late = float(Groove::kStepsLate) * st.tempo * (float(kBarTicks) / (240.0f * float(ENAGA_SAMPLE_RATE)));
        const float x = float(song_ticks()) + st.fraction - late;
        const uint32_t at = x > 0.0f ? uint32_t(x) : 0;
        if (at >= p.ticks) return;
        if (!notes_taken_) chain_edit(); else chain_edited();
        notes_taken_ = true;
        const bool gone = notes_clear_bar(chain_place_, int(at / kBarTicks), t) > 0;
        chain::Note n;
        n.key = chain::Note::key_of(chain_place_, at, x > 0.0f ? int((x - float(at)) * 8.0f) : 0, t, row);
        n.velocity = uint8_t(within(velocity, 1, 127)), n.shift = int8_t(within(12 * groove_.octave(t) + shift, -60, 60)), n.length = kNoteStep;
        if (song_notes_.add(n) < 0) { show_text("SONG: PLUS DE PLACE"); return; }
        note_hand_[t][row] = {true, n.key, uint32_t(st.position), p.ticks - at};
        if (gone) show_text("MESURE REMPLACEE");
        note_key_ = kNoNote;
    }
    void note_up(int t, int row) {
        NoteHand &h = note_hand_[t][row];
        if (!h.on) return;
        h.on = false;
        const int i = note_find(h.key);
        if (i < 0) return;
        chain::Note n = song_notes_.all()[i];
        const uint32_t now = uint32_t(song_clock_.state().position), long_ = now > h.from ? now - h.from : 1;
        n.length = uint16_t(long_ > 0xffffu ? 0xffffu : long_);
        song_notes_.put(i, n);
        chain_edited();
    }
    void notes_up_all() { for (int t = 0; t < kTrackCount; t++) for (int r = 0; r < kRows; r++) note_up(t, r); }
    // Another morceau has begun: a note held ends with the one before; hit just before it, a hair early, it is the new one's first.
    void notes_passed(bool same) {
        if (same) return;                              // (the same morceau goes on: so does the note)
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++) {
                NoteHand &h = note_hand_[t][r];
                if (!h.on) continue;
                const int i = h.left <= kNoteStep / 2 ? note_find(h.key) : -1;
                if (i < 0) { note_up(t, r); continue; }
                chain::Note n = song_notes_.all()[i];
                song_notes_.take(i);
                notes_clear_bar(chain_place_, 0, t);
                n.key = chain::Note::key_of(chain_place_, 0, 0, t, r);
                if (song_notes_.add(n) < 0) { h.on = false; continue; }
                h.from += h.left, h.key = n.key, h.left = decks_.playing().ticks;
            }
    }
    int notes_clear_bar(int place, int bar, int but) {   // that bar's, but those of a track (-1: all)
        const uint32_t from = uint32_t(bar) * kBarTicks;
        return song_notes_.drop([=](const chain::Note &n, int) { return n.place() == place && n.at() >= from && n.at() < from + kBarTicks && n.track() != but; });
    }

    // ---- the screen's hand ----
    int note_find(uint32_t key) const {
        if (key == kNoNote) return -1;
        const int i = song_notes_.find(key);
        return i < song_notes_.count() && song_notes_.all()[i].key == key ? i : -1;
    }
    int note_at() const { return note_find(note_key_); }
    int note_bars(int place) const { const int n = int(place_ticks(place) / kBarTicks); return n < 1 ? 1 : n; }
    int note_octave(const chain::Note &n) const { const int s = n.shift; return s >= 0 ? (s + 6) / 12 : -((6 - s) / 12); }
    void note_choose(int i) {                          // its place and bar shown; its track, its line, its octave are the STEPs' and the pads'
        if (i < 0 || i >= song_notes_.count()) { note_key_ = kNoNote; return; }
        const chain::Note &n = song_notes_.all()[i];
        note_key_ = n.key, chain_at_ = n.place(), note_bar_ = int(n.at() / kBarTicks), note_seen_ = now_, note_knob_ = -1;
        if (any_pad_down() >= 0) return;
        track_ = n.track(), selected_[track_] = n.row();
        if (track_ != kDrums && note_octave(n) != groove_.octave(track_)) groove_.set_octave(track_, note_octave(n));
    }
    void note_next(int by) {                           // the one before, the next one, all along the song
        const int n = song_notes_.count();
        if (n == 0) { show_text("PAS DE NOTE"); return; }
        int i = note_at();
        if (i >= 0) i += by;
        else i = by > 0 ? song_notes_.first(chain_at_, uint32_t(note_bar_) * kBarTicks) : song_notes_.first(chain_at_, uint32_t(note_bar_ + 1) * kBarTicks) - 1;
        note_choose((i + n) % n);
    }
    void note_bar_move(int by) {
        note_seen_ = now_, note_key_ = kNoNote;
        note_bar_ += by;
        if (note_bar_ >= 0 && note_bar_ < note_bars(chain_at_)) return;
        const int to = by < 0 ? chain_.before(chain_at_, true) : chain_.next(chain_at_, true);
        if (to < 0) { note_bar_ = 0; return; }
        chain_at_ = to, note_bar_ = by < 0 ? note_bars(to) - 1 : 0;
    }
    void watch_notes() {                               // (each update) the song goes on under them, unless the hand was there a moment ago
        if (!notes_here()) { note_step_ = -1; return; }
        if (!song_plays() || note_step_ >= 0 || asking_ != kAskNone || (note_seen_ && now_ - note_seen_ < 4000)) return;
        const uint32_t late = kNoteStep / 2, at = song_ticks();
        chain_at_ = chain_place_, note_bar_ = int((at > late ? at - late : 0) / kBarTicks), note_key_ = kNoNote;
    }
    // The 16 STEPs on the bar shown, swung as the morceau's: a note played between two is seen on the nearest, and stays where it is.
    SwingClock note_clock() const { return SwingClock(float(groove_.swing() - kSwingStraight)); }
    uint32_t note_tick(int step) const { return uint32_t(step) / 4 * SwingClock::kBeat + (step % 4 ? note_clock().offset(step % 4) : 0); }
    int note_step_of(const chain::Note &n) const {     // of the place
        const int step = int(note_clock().step_at(n.at() + kNoteStep / 2)), most = note_bars(n.place()) * kSteps;
        return step < most ? step : most - 1;
    }
    bool note_mine(const chain::Note &n) const { return n.track() == track_ && n.row() == selected_[track_] && (track_ == kDrums || note_octave(n) == groove_.octave(track_)); }
    template <typename F> void each_note(int place, F f) const {
        const chain::Note *const all = song_notes_.all();
        const int end = song_notes_.end(place);
        for (int i = song_notes_.first(place); i < end; i++) f(i, all[i]);
    }
    int note_on_step(int step) const {                 // the pad's own there, or -1
        int found = -1;
        each_note(chain_at_, [&](int i, const chain::Note &n) { if (found < 0 && note_mine(n) && note_step_of(n) == step) found = i; });
        return found;
    }
    void notes_step(int k, bool down) {
        const int step = note_bar_ * kSteps + k;
        note_seen_ = now_;
        if (!down) {
            if (note_step_ != k) return;
            note_step_ = -1;
            if (!note_was_ || note_step_used_ || now_ - note_step_at_ >= kLongMs) return;
            if (const int i = note_on_step(step); i >= 0) chain_edit(), song_notes_.take(i), note_key_ = kNoNote;
            return;
        }
        if (!place().slot) { show_text("PLACE VIDE"); return; }
        if (chain_clr_with()) {                        // CLR held: all that starts there
            chain_edit();
            const int at = chain_at_;
            if (!song_notes_.drop([&](const chain::Note &n, int) { return n.place() == at && note_step_of(n) == step; })) show_text("PAS DE NOTE ICI");
            note_key_ = kNoNote;
            return;
        }
        note_step_ = k, note_step_at_ = now_, note_step_used_ = false;
        const int i = note_on_step(step);
        note_was_ = i >= 0;
        if (i >= 0) { note_choose(i); return; }
        bool other = false;
        each_note(chain_at_, [&](int, const chain::Note &n) { other = other || (n.at() / kBarTicks == uint32_t(note_bar_) && n.track() != track_); });
        if (other) { note_ask_ = k, note_step_ = -1, ask(kAskNoteBar); return; }
        chain_edit();
        note_lay(step);
    }
    void note_lay(int step) {
        chain::Note n;
        n.key = chain::Note::key_of(chain_at_, note_tick(step), 0, track_, selected_[track_]);
        n.length = kNoteStep, n.velocity = 100, n.shift = int8_t(within(12 * groove_.octave(track_), -60, 60));
        const int i = song_notes_.add(n);
        if (i < 0) show_text("SONG: PLUS DE PLACE"); else note_choose(i);
    }
    void note_hear(const chain::Note &n) {             // (stopped, its morceau open)
        if (song_clock_.running() || !open_at(n.place()) || n.track() == kVoice3) return;
        if (preview_.active) end_preview();
        groove_.hit_shifted(n.track(), n.row(), n.velocity, n.shift - 12 * groove_.octave(n.track()));
        preview_ = {true, n.track(), n.row(), now_ + kPreviewMs};
    }
    int note_pitch(int t, int row, int shift) const { return groove_.note(t, row) + (melodic_slot(t) >= 0 ? 0 : 48) + shift; }
    void note_turn(int k, int delta) {                 // A HAUT, B DUREE, C FORCE, D TEMPS
        const int i = note_at();
        note_seen_ = now_;
        if (i < 0) { show_text("{}:CHOISIS UNE NOTE"); return; }
        const bool new_go = k != note_knob_ || now_ - note_turned_ > 1500;
        chain::Note n = song_notes_.all()[i];
        const chain::Note was = n;
        const int t = n.track(), way = delta > 0 ? 1 : -1;
        int left = delta > 0 ? delta : -delta;
        if (k == 0) {
            const bool notes = tuned(t);
            for (; left > 0; left--) {                 // the scale's next note, on the next octave past the last line
                int row = n.row(), shift = n.shift;
                const int from = note_pitch(t, row, shift);
                do {
                    row += way;
                    if (row < 0 || row >= kRows) {
                        if (!notes) break;
                        row = way > 0 ? 0 : kRows - 1, shift += 12 * way;
                    }
                } while (notes && shift >= -36 && shift <= 36 && (note_pitch(t, row, shift) - from) * way <= 0);
                if (row < 0 || row >= kRows || shift < -36 || shift > 36) break;
                n.key = (n.key & ~7u) | uint32_t(row), n.shift = int8_t(shift);
            }
        } else if (k == 1) {
            for (int v = n.length; left > 0; left--) {
                const int by = v + (way < 0 ? -1 : 0) < int(kNoteStep) ? int(kNoteStep) / 8 : v + (way < 0 ? -1 : 0) < 4 * int(kNoteStep) ? int(kNoteStep) / 4 : int(kNoteStep);
                v = way > 0 ? (v / by + 1) * by : (v + by - 1) / by * by - by;
                n.length = uint16_t(v = within(v, int(kNoteStep) / 8, 64 * int(kBarTicks)));
            }
        } else if (k == 2) n.velocity = uint8_t(within(n.velocity + delta, 1, 127));
        else {
            const int at = within(int(n.at()) + delta, 0, int(note_bars(n.place()) * kBarTicks) - 1);
            bool other = false;                        // (a bar is one TRK's)
            if (uint32_t(at) / kBarTicks != n.at() / kBarTicks) each_note(n.place(), [&](int, const chain::Note &x) { other = other || (x.at() / kBarTicks == uint32_t(at) / kBarTicks && x.track() != t); });
            if (!other) n.key = chain::Note::key_of(n.place(), uint32_t(at), 0, t, n.row());
        }
        if (n == was) return;
        if (n.key != was.key && note_find(n.key) >= 0) { show_text("DEJA UNE NOTE LA"); return; }
        if (new_go) chain_edit(); else chain_edited();
        const int step = note_step_;
        note_choose(song_notes_.put(i, n));
        note_step_ = step, note_step_used_ = true, note_knob_ = k, note_turned_ = now_;
        if (k == 0 && !note_heard_) note_heard_ = now_ ? now_ : 1;
    }
    uint32_t note_heard_ = 0;                          // (a turn is heard, a note every so often)
    void watch_note_heard() {
        if (!note_heard_ || now_ - note_heard_ < 60) return;
        note_heard_ = 0;
        if (const int i = note_at(); i >= 0 && notes_here()) note_hear(song_notes_.all()[i]);
    }
    bool notes_key(int key, bool down) {
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { notes_step(key - ENAGA_KEY_STEP1, down); return true; }
        if (key == ENAGA_KEY_PUSH_VALUE || (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D)) return true;
        if (!down || func_) return false;
        switch (key) {
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT: note_next(key == ENAGA_KEY_LEFT ? -1 : 1); return true;
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN:
            if (chain_clr_with()) {                    // CLR held: the bar shown
                const int at = chain_at_, bar = note_bar_;
                bool any = false;
                each_note(at, [&](int, const chain::Note &n) { any = any || int(n.at() / kBarTicks) == bar; });
                if (!any) { show_text("PAS DE NOTE ICI"); return true; }
                chain_edit();
                notes_clear_bar(at, bar, -1);
                note_key_ = kNoNote;
                said("MESURE", "SES NOTES OTEES", true);
                return true;
            }
            note_bar_move(key == ENAGA_KEY_UP ? -1 : 1);
            return true;
        case ENAGA_KEY_OCTAVE_LEFT: case ENAGA_KEY_OCTAVE_RIGHT:
            if (track_ == kDrums) return true;
            if (note_step_ >= 0 && note_at() >= 0) {   // a STEP held: its note, an octave
                const int i = note_at(), by = key == ENAGA_KEY_OCTAVE_RIGHT ? 12 : -12;
                chain::Note n = song_notes_.all()[i];
                if (n.shift + by < -36 || n.shift + by > 36) return true;
                chain_edit();
                n.shift = int8_t(n.shift + by), song_notes_.put(i, n), note_choose(i), note_step_used_ = true;
                note_hear(n);
                return true;
            }
            groove_.set_octave(track_, groove_.octave(track_) + (key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1));
            show_value("OCTAVE", groove_.octave(track_), true);
            note_key_ = kNoNote;
            return true;
        default: return false;
        }
    }
    void notes_clr() {                                 // CLR once: the note chosen
        const int i = note_at();
        if (i < 0) { show_text("{}:CHOISIS UNE NOTE"); return; }
        chain_edit();
        song_notes_.take(i);
        note_key_ = kNoNote;
        said("NOTE", "OTEE", true);
        if (i < song_notes_.count() && song_notes_.all()[i].place() == chain_at_) note_choose(i);
        else if (i > 0 && song_notes_.all()[i - 1].place() == chain_at_) note_choose(i - 1);
    }
    void notes_answer(int what) {
        chain_edit();
        note_key_ = kNoNote;
        if (what == kAskNoteBar) notes_clear_bar(chain_at_, note_bar_, track_), note_lay(note_bar_ * kSteps + note_ask_);
        else song_notes_.clear(chain_at_), said("NOTES", "OTEES DE CETTE PLACE", true);
    }
    void notes_lights() {
        const int at = int(song_ticks() / kNoteStep), head = song_plays() && chain_at_ == chain_place_ && at / kSteps == note_bar_ ? at % kSteps : -1;
        uint8_t mine[kSteps] = {};
        bool others[kSteps] = {};
        each_note(chain_at_, [&](int, const chain::Note &n) {
            const int s = note_step_of(n) - note_bar_ * kSteps;
            if (s < 0 || s >= kSteps) return;
            if (note_mine(n)) mine[s] = uint8_t(3 + n.velocity * 7 / 127); else others[s] = true;
        });
        for (int s = 0; s < kSteps; s++) {
            if (s == note_step_) enaga::step_led(s + 1, 10, 5);
            else enaga::step_led(s + 1, s == head ? 10 : others[s] && !mine[s] ? 2 : 0, mine[s] ? mine[s] : others[s] ? 2 : 0);
        }
    }

    // ---- the screen ----
    void draw_two_tabs(enaga::Canvas &c, int on) {
        static const char *const kName[2] = {"REGLAGES", "NOTES"};
        for (int p = 0; p < 2; p++) c.rect(p * 64, 119, p ? 64 : 63, 9, on == p ? 15 : 4), say_mid(c, 32 + p * 64, 120, kName[p], on == p ? 0 : 13);
    }
    bool note_cut(int t) const {                       // the morceau's own notes of that track aren't heard there
        if (song_plays() && chain_at_ == chain_place_) return groove_.silent(t);
        uint8_t off = chain_.places[chain_at_].mutes, out, in;
        chain_.tracks.cuts_at(chain_at_, uint32_t(note_bar_) * kBarTicks, &out, &in);
        off = uint8_t((off | out) & ~in);
        return (off >> t & 1u) || (open_at(chain_at_) && groove_.muted(t) && !(in >> t & 1u));
    }
    void draw_song_notes(enaga::Canvas &c, int top) {
        const int count = song_notes_.count(), chosen = note_at(), last = last_place();
        const chain::Note *const all = song_notes_.all();
        const bool plays = song_plays() && chain_at_ == chain_place_, cut = note_cut(track_);
        char text[24];
        int n = 0;
        text[n++] = trk_number(track_), text[n++] = ' ';
        add_text(text, n, tr(kTrackNames[track_])), text[n] = 0;
        put_text(c, 2, top + 1, text, 15);
        if (cut) say(c, 8 + 6 * n, top + 1, "MUET", 9);
        if (recording_) say_right(c, 126, top + 1, "REC", 15);
        else {
            n = 0;
            if (chosen >= 0 && count < 1000) label(text, "", chosen + 1, false), n = text_length(text), text[n++] = '/';
            label(text + n, "", count, false);
            put_text(c, 127 - 6 * text_length(text), top + 1, text, 9);
        }
        // The places, as long as they are; under them, whose notes each bar has.
        uint32_t from[chain::kPlaces + 1] = {};
        for (int p = 0; p < chain::kPlaces; p++) {
            const uint32_t ticks = p <= last && chain_.places[p].slot ? place_ticks(p) : 0;
            from[p + 1] = from[p] + (p <= last && chain_.places[p].slot ? (ticks ? ticks : 4 * kBarTicks) : 0);
        }
        const uint32_t whole = from[chain::kPlaces] ? from[chain::kPlaces] : 1;
        const auto along = [&](uint32_t ticks) { return int(uint64_t(ticks > whole ? whole : ticks) * 128 / whole); };
        for (int p = 0; p <= last; p++) {
            const int x = along(from[p]), w = along(from[p + 1]) - x;
            if (w <= 0) continue;
            const bool here = p == chain_at_;
            c.rect(x, 27, w > 1 ? w - 1 : 1, 9, here ? 15 : 4);
            place_text(text, chain_.places[p]);
            if (const int l = text_length(text); w >= 6 * l + 2) put_text(c, x + 1, 28, text, here ? 0 : 13);
            else if (w >= 10) { int v = 0; for (int k = 0; text[k] >= '0' && text[k] <= '9'; k++) v = 10 * v + text[k] - '0'; if (v) tiny_digits(c, x + 1, 29, v, here ? 0 : 13); }
        }
        uint8_t whose[128] = {};
        for (int i = 0; i < count; i++) {
            const uint32_t bar = from[all[i].place()] + all[i].at() / kBarTicks * kBarTicks;
            for (int x = along(bar), to = along(bar + kBarTicks), k = x; k < (to > x ? to : x + 1) && k < 128; k++) whose[k] = uint8_t(all[i].track() + 1);
        }
        c.rect(0, 37, 128, 9, 2);
        const int shown = along(from[chain_at_] + uint32_t(note_bar_) * kBarTicks);
        for (int x = 0; x < 128;) {
            int to = x;
            while (to < 128 && whose[to] == whose[x]) to++;
            if (whose[x]) {
                c.rect(x, 37, to - x > 2 ? to - x - 1 : to - x, 9, shown >= x && shown < to ? 15 : 9);
                const char number[2] = {trk_number(whose[x] - 1), 0};
                if (to - x >= 7) c.text((x + to) / 2 - 3, 38, number, 0);
            }
            x = to;
        }
        if (const int x = plays ? along(from[chain_at_] + song_ticks()) : shown; x < 128) c.rect(x, 37, 1, 9, whose[x] ? 0 : 12);
        // Two bars: the STEPs' own marked on top. Behind, dim, the morceau's notes of that track.
        const int first = note_bar_ / 2 * 2, bars = note_bars(chain_at_);
        const uint32_t start = uint32_t(first) * kBarTicks;
        for (int s = 0; s < 32 && s < (bars - first) * kSteps; s++) c.rect(s * 4, 50, 1, 47, s % 16 == 0 ? 8 : s % 4 == 0 ? 3 : 1);
        c.rect((note_bar_ - first) * 64, 48, 64, 1, 15);
        const bool up = notes_up();
        const auto line = [&](int row) { return 51 + 6 * (up ? kRows - 1 - row : row); };
        const uint32_t blocks = groove_.playing_mask();
        if (open_at(chain_at_) && !cut && (blocks & (blocks - 1)) == 0)
            for (int r = 0; r < kRows; r++)
                for (int s = 0, length = groove_.length(track_, r); s < 32 && s < (bars - first) * kSteps && length > 0; s++)
                    if (groove_.step(track_, r, (first * kSteps + s) % length)) c.rect(s * 4 + 1, line(r) + 1, 3, 2, 5);
        each_note(chain_at_, [&](int i, const chain::Note &x) {
            uint32_t length = x.length;
            for (const auto &rows : note_hand_) for (const NoteHand &h : rows) if (h.on && h.key == x.key) length = uint32_t(song_clock_.state().position) - h.from;   // (still held)
            if (x.at() >= start + 2 * kBarTicks || x.at() + length <= start) return;
            const int a = x.at() > start ? int((x.at() - start) / 6) : 0, b = int((x.at() + length - start) / 6), w = (b > 128 ? 128 : b) - a, y = line(x.row());
            const bool mine = x.track() == track_ && (track_ == kDrums || note_octave(x) == groove_.octave(track_));
            const uint8_t grey = i == chosen ? 15 : mine ? 11 : 7;
            if (i == chosen) c.rect(a - 2 < 0 ? 0 : a - 2, y - 2, (w < 2 ? 2 : w) + 4, 8, 15), c.rect(a - 1 < 0 ? 0 : a - 1, y - 1, (w < 2 ? 2 : w) + 2, 6, 0);
            c.rect(a, mine || i == chosen ? y : y + 1, w < 2 ? 2 : w, mine || i == chosen ? 4 : 2, grey);
        });
        if (plays) { const int x = int((int32_t(song_ticks()) - int32_t(start)) / 6); if (x >= 0 && x < 128) c.rect(x, 50, 1, 47, 15); }
        if (count == 0) {
            c.rect(6, 62, 116, 21, 0);
            say_mid(c, 64, 64, "REC + PLAY, PUIS", 11), say_mid(c, 64, 74, "TRK TENU + UN PAD", 11);
        }
        if (now_ < show_until_) say(c, 2, 104, shown_, 15);
        else if (chosen >= 0) {
            const chain::Note &x = all[chosen];
            static const char *const kOwn[4] = {"HAUT", "DUREE", "FORCE", "TEMPS"};
            for (int k = 0; k < 4; k++) {
                const int left = k % 2 * 65, y = 99 + k / 2 * 10;
                const char letter[2] = {char('A' + k), 0};
                c.rect(left, y - 1, 9, 9, 15), c.text(left + 2, y, letter, 0);
                text[0] = 0;
                int aside = 0;
                if (k == 0) {
                    char name[12];
                    if (tuned(x.track())) {
                        note_name(note_pitch(x.track(), x.row(), x.shift), name);
                        const char *const said = tr(name);
                        n = 0;
                        for (int j = 0; said[j] && n < 6; j++) if (said[j] != ' ') text[n++] = said[j];
                        text[n] = 0;
                    } else label(text, "PAD", x.row() + 1, false);
                } else if (k == 1) {                   // in steps: "1/2", "1.5", "12"
                    const int q = int((x.length + kNoteStep / 8) / (kNoteStep / 4));
                    if (q <= 4 || q >= 40 || q % 4 == 0) quarters_text(text, q < 4 ? (q ? q : 1) : q / 4 * 4);
                    else text[0] = char('0' + q / 4), text[1] = '.', text[2] = "0257"[q % 4], text[3] = 0;
                }
                else if (k == 2) label(text, "", x.velocity, false);
                else {                                 // beat, 16th of the beat; a small + or -: a little after that STEP, or before
                    const uint32_t in = x.at() % kBarTicks, s = note_step_of(x) % kSteps;
                    text[0] = char('1' + s / 4), text[1] = '.', text[2] = char('1' + s % 4), text[3] = 0;
                    const int off = int(in) - int(note_tick(int(s)));
                    aside = off == 0 || off <= -int(kNoteStep) || off >= int(kNoteStep) ? 0 : off > 0 ? 1 : -1;
                }
                if (aside) c.rect(left + 60, y + 3, 3, 1, 15);
                if (aside > 0) c.rect(left + 61, y + 2, 1, 3, 15);
                const char *const own = k == 0 && english() ? tr("HAUTEUR") : kOwn[k];
                const int from = left + (aside ? 60 : 63) - 6 * text_length(text);
                if (left + 11 + 6 * text_length(tr(own)) <= from + 1) say(c, left + 11, y, own, 9);   // ("SOL#-1": the note says it all)
                put_text(c, from, y, text, 15);
            }
        } else if (recording_ || count == 0) {
            say(c, 2, 99, "PAR-DESSUS LE MORCEAU", 13);
            say(c, 2, 109, recording_ ? "MEME TRK: AJOUTE" : "OU STEP: POSE", 9);
        } else band_line(c, 2, 99, "{}:NOTE ^_:MESURE"), band_line(c, 2, 109, "STEP:POSE CLR:OTE");
        draw_two_tabs(c, 1);
    }
    int last_place() const { int last = -1; for (int k = 0; k < chain::kPlaces; k++) if (chain_.places[k].slot) last = k; return last; }
