    // ---- Mode song on the screen (inside chain.inc). ----
    void tiny_digits(enaga::Canvas &c, int x, int y, int v, uint8_t g) {   // 3 by 5 a digit: rows only 6 apart
        static constexpr uint16_t kD[10] = {0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7292, 0x7bef, 0x7bcf};
        char d[4];
        int n = 0;
        do d[n++] = char(v % 10), v /= 10; while (v && n < 4);
        for (; n > 0; x += 4) { const uint32_t bits = kD[int(d[--n])]; for (int k = 0; k < 15; k++) if (bits >> (14 - k) & 1u) c.pixel(x + k % 3, y + k / 3, g); }
    }
    // A place's number and its letter ("2B", "12B"), 12 wide.
    void place_sign(enaga::Canvas &c, int x, int y, const char *text, uint8_t g) {
        const int n = text_length(text);
        if (n < 3) { c.text(x + 12 - 6 * n, y, text, g); return; }
        static constexpr uint16_t kL[8] = {0x2bed, 0x6bae, 0x3923, 0x6b6e, 0x79a7, 0x79a4, 0x396b, 0x5bed};   // A to H
        for (int i = 0; i < 3; i++, x += 4) {
            if (text[i] >= '0' && text[i] <= '9') { tiny_digits(c, x, y + 1, text[i] - '0', g); continue; }
            const uint32_t bits = kL[text[i] >= 'A' && text[i] <= 'H' ? text[i] - 'A' : text[i] == 'N' ? 7 : 4];
            for (int k = 0; k < 15; k++) if (bits >> (14 - k) & 1u) c.pixel(x + k % 3, y + 1 + k / 3, g);
        }
    }
    static void enter_sign(enaga::Canvas &c, int x, int y, int kind, uint8_t g) {   // 5 by 4: how it begins
        if (kind == chain::kEnterNet) { c.rect(x, y + 1, 5, 2, g); return; }
        if (kind == chain::kEnterFilter) { for (int k = 0; k < 5; k++) { const int h = 1 + k * 3 / 4; c.rect(x + k, y + 4 - h, 1, h, g); } return; }
        for (int k = 0; k < 5; k += 2) { const int h = 1 + k * 3 / 4; c.rect(x + k, y + 4 - h, 1, h, g); }
    }
    static void exit_sign(enaga::Canvas &c, int x, int y, int kind, uint8_t g) {    // 5 by 4: how it ends
        if (kind == chain::kNet) { c.rect(x, y + 1, 5, 2, g); return; }
        if (kind == chain::kTail) { c.rect(x, y + 1, 3, 2, g), c.pixel(x + 4, y + 2, g); return; }
        if (kind == chain::kDub) { for (int k = 0; k < 5; k += 2) c.rect(x + k, y, 1, 4, g); return; }
        for (int k = 0; k < 5; k += kind == chain::kFade ? 2 : 1) { const int h = 4 - k * 3 / 4; c.rect(x + k, y + 4 - h, 1, h, g); }
    }
    // F4's three pages, over the two keys under the screen: one to the left, one to the right.
    static constexpr int kSongTabs[3] = {0, 2, 1};     // (songs_page_ in the order shown)
    void draw_song_tabs(enaga::Canvas &c) {
        const char *const kName[3] = {"MORCEAUX", english() ? "SET" : "SONG", "PRISES"};   // (in English a morceau is a song already)
        const char *name[3];
        int wide = 0, x = 0;
        for (int p = 0; p < 3; p++) name[p] = tr(kName[p]), wide += 6 * text_length(name[p]);
        const int gap = (126 - wide) / 6;
        for (int p = 0; p < 3; p++) {
            const int w = p == 2 ? 128 - x : 6 * text_length(name[p]) + 2 * gap;
            const bool on = kSongTabs[p] == songs_page_;
            c.rect(x, 119, w, 9, on ? 15 : 4);
            put_text(c, x + (w - 6 * text_length(name[p])) / 2 + 1, 120, name[p], on ? 0 : 13);
            x += w + 1;
        }
    }
    void turn_song_tab(int by) {
        int at = 0;
        while (kSongTabs[at] != songs_page_) at++;
        if (songs_page_ == 2) pick_settle(), song_rec(false);
        songs_page_ = kSongTabs[(at + 3 + by) % 3];
        if (songs_page_ == 2) chain_page();
        else if (songs_page_ == 0 && song_cursor_ >= kChainFirst) song_cursor_ = slot() < kSlots ? slot() : 0;
        else chain_stop_hearing();
    }
    void knob_line(enaga::Canvas &c, int y, int k, const char *name, const char *value, bool lit = false) {
        const char letter[2] = {char('A' + k), 0};
        if (lit) c.rect(0, y - 1, 128, 9, 4);
        c.rect(0, y - 1, 9, 9, 15), c.text(2, y, letter, 0);
        say(c, 13, y, name, lit ? 15 : 11), say_right(c, 126, y, value, 15);
    }
    // "5 124 BPM", or its name, "DEPART 124" (the tempo once known; its place says its number).
    void morceau_text(char *out, int which, int number) const {
        if (const char *own = song_name(which)) {
            int n = 0;
            for (; own[n]; n++) out[n] = own[n];
            out[n] = 0;
            if (tempos_[which] >= kTempoMin) out[n++] = ' ', label(out + n, "", tempos_[which], false);
            return;
        }
        label(out, "", number, false);
        int n = 0;
        while (out[n]) n++;
        if (tempos_[which] < kTempoMin) return;
        out[n++] = ' ';
        label(out + n, "", tempos_[which], false);
        while (out[n]) n++;
        copy_bytes(out + n, " BPM", 5);
    }
    static const char *morceau_word() { return english() ? "SONG" : "MORCEAU"; }
    static void loop_card(enaga::Canvas &c, int x, int y, int high, uint8_t g) {   // the end: round again (12 wide)
        c.rect(x, y, 12, high, g);
        y += high / 2 - 5;
        c.rect(x + 3, y + 1, 7, 1, 0), c.rect(x + 9, y + 1, 1, 7, 0), c.rect(x + 2, y + 7, 8, 1, 0), c.rect(x + 2, y + 4, 1, 4, 0);
        c.rect(x + 3, y + 6, 1, 3, 0), c.rect(x + 4, y + 5, 1, 5, 0);   // (the head of the arrow)
    }
    // A place with nothing: A to the right, a morceau; right after the last one, to the left, LOOP.
    void draw_empty_place(enaga::Canvas &c, int y, const char *how) {
        const bool end = chain_.is_end(chain_at_), round = end && chain_.loop, told = now_ < show_until_;
        knob_line(c, y, 0, round ? "LOOP" : morceau_word(), round ? "" : "-");
        if (told) say(c, 2, 110, shown_, 15);
        else if (round) say(c, 2, y + 12, "LA SONG RECOMMENCE", 13), say(c, 2, 111, "CLR: L'OTER", 9);
        else {
            say(c, 2, y + 12, how, 9);
            if (end) say(c, 2, y + 21, "  A GAUCHE: LOOP", 9);
        }
    }
    void draw_places(enaga::Canvas &c, int top, bool one_row) {
        const int first = one_row ? chain_at_ / 8 * 8 : chain_at_ / chain::kPage * chain::kPage;
        for (int k = 0; k < (one_row ? 8 : 16); k++) {
            const int at = first + k, x = (k % 8) * 16, y = top + (k / 8) * 25;
            const chain::Place &p = chain_.places[at];
            const bool here = at == chain_at_, plays = chain_on_ && at == chain_place_, next = chain_on_ && at == (chain_jump_ >= 0 ? chain_jump_ : -2);
            if (here) c.rect(x, y - 1, 16, 25, 15), c.rect(x + 1, y, 14, 23, 0);
            if (!p.slot && !(picking() && here)) {
                if (chain_.loop && chain_.is_end(at)) loop_card(c, x + 2, y + 1, 16, here ? 15 : 8); else c.rect(x + 7, y + 8, 2, 2, here ? 15 : 5);
                continue;
            }
            const bool lit = plays || (next && (now_ / 250) % 2 == 0);
            c.rect(x + 2, y + 1, 12, 16, lit || (here && !chain_on_) ? 15 : 8);
            char n[16];
            if (picking() && here) label(n, "", pick_from_ - pick_first() + 1, false); else place_text(n, p);
            place_sign(c, x + 1, y + 2, n, 0);
            const int times = p.times;                 // how many times: a mark each up to 4, else the number
            if (times <= 4) for (int t = 0; t < times; t++) c.rect(x + 3 + t * 3, y + 11, 2, 3, 0);
            else c.pixel(x + 3, y + 11, 0), c.pixel(x + 5, y + 11, 0), c.pixel(x + 4, y + 12, 0), c.pixel(x + 3, y + 13, 0), c.pixel(x + 5, y + 13, 0), tiny_digits(c, x + 7, y + 10, times, 0);
            if (plays) {
                const chain::Playing &now = decks_.playing();
                const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
                c.rect(x + 2, y + 15, 12, 2, 4);
                if (now.ticks) c.rect(x + 2, y + 15, int(uint64_t(in > now.ticks ? now.ticks : in) * 12 / now.ticks), 2, 0);
            }
            enter_sign(c, x + 2, y + 18, p.enter, here ? 15 : 9), exit_sign(c, x + 9, y + 18, p.pass, here ? 15 : 9);
            if (p.mutes || p.blocks) c.pixel(x + 13, y + 1, 0), c.pixel(x + 12, y + 1, 0), c.pixel(x + 13, y + 2, 0);   // (some of it is cut here: a corner off)
            if (chain_.any_auto(at) || song_notes_.any(at)) c.rect(x + 2, y + 23, 12, 1, 6);
        }
    }
    void draw_chain(enaga::Canvas &c) {
        char song[20];
        chain_name(song, chain_song_, false);
        if (thin_) {                                   // (the help band: over the whole top)
            c.rect(0, 0, 114, kThin, 0);
            char bpm[16];
            label(bpm, "", int((simple() ? 2.0f : 1.0f) * clock_tempo() + 0.5f), false);
            c.text(2, 2, bpm, 15), c.text(23, 2, "BPM", 9);
            c.rect(52, 0, 61, kThin, 15);
            put_text(c, 83 - 3 * text_length(song), 2, song, 0);
            if (recording_ && (now_ / 250) % 2) c.rect(54, 3, 5, 5, 0);
        }
        const int top = thin_ ? 13 : 17;
        c.rect(0, thin_ ? kThin : 16, 128, 128 - (thin_ ? kThin : 16), 0);
        if (chain_view_ == kChainPass && place().slot) { draw_passage(c, top); return; }
        if (chain_view_ == kChainAutos) { if (song_lines_) draw_song_lines(c, top); else if (notes_tab_) draw_song_notes(c, top); else draw_song_autos(c, top); return; }
        if (chain_step_ >= 0 && place().slot && (chain_step_used_ || now_ - chain_step_since_ >= kLongMs)) { draw_place(c, top); return; }
        if (choosing_song()) { draw_song_choice(c, top); return; }
        if (song_plays()) { draw_song_play(c); return; }
        chain_name(song, chain_song_);
        put_text(c, 2, top + 1, song, 15);
        {
            char text[20];
            const int n = chain_.count(), at = 8 + 6 * text_length(song);
            label(text, "", n, false);
            int w = text_length(text);
            if (at + 6 * w + 42 <= 94) {               // (a long name: its length alone)
                c.text(at, top + 1, text, 9);
                say(c, at + 6 + 6 * w, top + 1, n > 1 ? "PLACES" : "PLACE", 9);
            }
            if (song_time(text)) say_right(c, 126, top + 1, text, 9);   // (how long it all is)
        }
        const chain::Place &p = place();
        draw_places(c, 27, false);
        const bool told = now_ < show_until_;
        if (p.slot || picking()) {
            char text[24];
            if (picking()) morceau_text(text, pick_from_, slot_number(pick_from_)); else place_long(text, p);
            knob_line(c, 80, 0, morceau_word(), text, picking());
            label(text, "", p.times, false);
            knob_line(c, 90, 1, "FOIS", text);
            knob_line(c, 100, 2, "ENTREE", kEnterNames[p.enter]);
            if (told) c.rect(0, 108, 128, 11, 0), say(c, 2, 110, shown_, 15);
            else if (bring_from_ >= 0) c.rect(0, 108, 128, 11, 0), say(c, 2, 110, "COPIE...", 15);
            else knob_line(c, 110, 3, "SORTIE", kPassNames[p.pass]);
        } else {
            draw_empty_place(c, 80, "A: QUEL MORCEAU");
            if (!told && !(chain_.loop && chain_.is_end(chain_at_))) say(c, 2, 111, clip_morceau_ && clip_song_ >= 0 ? "FUNC+BAS: LE COLLER" : "OK: EN FAIRE UN", 9);
        }
        draw_song_tabs(c);
    }
    // What a place plays, with its name or its tempo: "2B 100 BPM", "12 DEPART".
    void place_long(char *out, const chain::Place &p) const {
        char n[8];
        place_text(n, p);
        const int which = slot_of(p);
        int at = text_length(n);
        copy_bytes(out, n, uint32_t(at) + 1);
        if (which < 0) return;
        out[at++] = ' ';
        if (const char *own = song_name(which)) { copy_bytes(out + at, own, uint32_t(text_length(own)) + 1); return; }
        out[at] = 0;
        if (tempos_[which] < kTempoMin) return;
        label(out + at, "", tempos_[which], false);
        copy_bytes(out + text_length(out), " BPM", 5);
    }
    static void short_name(char *out, const char *name, int most) {   // "NOTE PEIGNE": "NOTE P."
        int n = text_length(name);
        copy_bytes(out, name, uint32_t(n) + 1);
        if (n <= most) return;
        int gap = 0;
        for (int i = 0; i < n; i++) if (name[i] == ' ') gap = i;
        if (gap > 0 && gap + 3 <= most) out[gap + 2] = '.', out[gap + 3] = 0;
        else out[most] = 0;
    }
    // What the song does to the 4 settings of GLOBAL or of the track held: each a line from its middle, the morceau as it is.
    void draw_song_knobs(enaga::Canvas &c, int y, int owner) {
        for (int k = 0; k < 4; k++) {
            const int x = k % 2 * 64, at = y + k / 2 * 12, l = owner * chain::kKnobs + k;
            const char letter[2] = {char('A' + k), 0};
            const bool lit = l == song_last_ && now_ - song_last_at_ < kSeenSongMs;
            c.rect(x, at - 1, 9, 9, 15), c.text(x + 2, at, letter, 0);
            char name[24];
            short_name(name, tr(lane_name(l, chain_place_)), 8);
            put_text(c, x + 12, at, name, lit ? 15 : 13);
            c.rect(x + 12, at + 8, 49, 1, 4);
            const int middle = x + 36;
            int v = 0;
            if (song_moves_now(l, chain_place_, &v)) {
                const chain::Line *const n = chain_.tracks.line(l, chain_place_);
                const chain::Aim &a = decks_.live().on >> l & 1u ? decks_.live().aim[l] : n ? n->aim : song_hand_[l].aim;
                if (a.fixed()) c.rect(x + 12, at + 8, 49, 2, 11);   // (a choice of the song's: no difference to show)
                else {
                    const int far = within(int(a.high) - int(a.low), 1, 127), by = within(v * 24 / far, -24, 24);
                    c.rect(by < 0 ? middle + by : middle, at + 8, (by < 0 ? -by : by) + 1, 2, 15);
                }
            }
            c.rect(middle, at + 7, 1, 3, 11);
        }
    }
    static constexpr uint32_t kSeenSongMs = 2500;
    // "BRILLANT +20 = 84": the song's difference, and what is heard. A choice: "ARPEGE = HAUT". The volume: "VOLUME 80%".
    void song_says(char *out, int l) {
        const int owner = l / chain::kKnobs, k = l % chain::kKnobs;
        int v = 0, n = 0;
        const bool some = song_moves_now(l, chain_place_, &v);
        const chain::Aim &a = song_hand_[l].aim;
        if (k == chain::kLoud) {
            add_text(out, n, tr("VOLUME")), out[n++] = ' ', out[n] = 0;
            label(out + n, "", 100 + (some ? v : 0), false);
            n = text_length(out), out[n++] = '%', out[n] = 0;
            return;
        }
        char name[24];
        short_name(name, tr(lane_name(l, chain_place_)), 10);
        add_text(out, n, name), out[n++] = ' ', out[n] = 0;
        const int t = a.target;
        if (some && a.fixed()) {
            add_text(out, n, "= ");
            const char *const chosen = as_track(owner, [&] { return choice_long(t, v); });
            const char *value = chosen;
            for (int i = 0; chosen[i]; i++) if (chosen[i] == ' ' && chosen[i + 1]) value = chosen + i + 1;   // (its name is said already)
            add_text(out, n, tr(value)), out[n < 21 ? n : 21] = 0;
            return;
        }
        label(out + n, "", some ? a.by(v) : 0, true);
        n = text_length(out);
        if (t < 0) return;
        add_text(out, n, " = "), out[n] = 0;
        label(out + n, "", song_played(owner, t), as_owner(owner, [&] { return target_signed(t); }));
    }
    // What a track plays in the bar under its head, a column of the screen a byte (its FORCE, 0 none): looked at again a track or two a frame, not
    // the seven (simon's passages: nothing more to read there), and at once when its bar changes.
    static constexpr int kSeenWide = 48;
    uint8_t seen_[kTrackCount][kSeenWide] = {};
    int seen_bar_[kTrackCount] = {}, seen_next_ = 0;
    uint32_t seen_changes_ = 0;
    static void seen_cell(int k, int per, int *x, int *w) { *x = k * kSeenWide / per, *w = (k + 1) * kSeenWide / per - *x; }
    int bar_seen(int t) const { const int at = groove_.playhead(t, 0); return at < 0 ? 0 : at / groove_.steps_per_bar(t, 0); }
    void see_track(int t) {
        uint8_t *const out = seen_[t];
        for (int k = 0; k < kSeenWide; k++) out[k] = 0;
        for (int r = 0; r < kRows; r++) {
            const int per = groove_.steps_per_bar(t, r), all = groove_.length(t, r), at = groove_.playhead(t, r), first = at >= 0 ? at / per * per : 0;
            for (int k = 0; k < per && first + k < all; k++) {
                if (!groove_.step(t, r, first + k)) continue;
                const int f = groove_.value_at(t, r, kVelocity, first + k);
                const uint8_t g = uint8_t(7 + (f < 0 ? 0 : f > 127 ? 8 : f * 8 / 127));
                int x, w;
                seen_cell(k, per, &x, &w);
                for (int c = 0; c < (w > 2 ? w - 1 : w); c++) if (g > out[x + c]) out[x + c] = g;
            }
        }
        seen_bar_[t] = bar_seen(t);
    }
    void see_tracks() {
        if (seen_changes_ != decks_.changes()) {       // (another morceau: nothing of the one before)
            seen_changes_ = decks_.changes();
            for (int &b : seen_bar_) b = -1;
        }
        int left = 2;
        for (int t = 0; t < kTrackCount && left > 0; t++) if (seen_bar_[t] != bar_seen(t)) see_track(t), render_pending(), left--;
        if (left == 2) see_track(seen_next_), seen_next_ = (seen_next_ + 1) % kTrackCount;
    }
    // Its 7 tracks and GLOBAL, as GLOBAL's screen has them (simon, 26 Dec): the line chosen lit; cut, grey and MUET; what the song does to it at the right.
    void draw_song_rows(enaga::Canvas &c, int top) {
        see_tracks();
        const int owner = song_owner_now();
        for (int i = 0; i <= kTrackCount; i++) {
            const int t = i < kTrackCount ? int(kTrackOrder[i]) : int(chain::kGlobal), y = top + i * 8;
            const bool here = owner == t, off = i < kTrackCount && groove_.silent(t);
            if (here) c.rect(0, y, 128, 8, 4), c.rect(0, y, 48, 8, 15);
            const uint8_t ink = here ? 0 : off ? 5 : 12;
            char text[12];
            int v = 0;
            const uint64_t moves = chain_.tracks.used[chain_place_] | decks_.live().on;
            const bool octave = i < kTrackCount && t == track_ && t != kDrums && groove_.octave(t) != 0;   // (the pads', on the track they play)
            if (off) say_right(c, 127, y, "MUET", 15);
            else if (song_moves_now(t * chain::kKnobs + chain::kLoud, chain_place_, &v) && v) percent_text(text, 100 + v), put_text(c, 127 - 6 * text_length(text), y, text, 15);
            else if (i == kTrackCount && song_amplitude(chain_place_) != 100) percent_text(text, song_amplitude(chain_place_)), auto_mark(c, 124 - 6 * text_length(text) - 11, y, 15), put_text(c, 127 - 6 * text_length(text), y, text, 15);   // (AMPLITUDE AUTO)
            else if (!octave && moves >> (t * chain::kKnobs) & ((1u << chain::kKnobs) - 1u)) auto_mark(c, 116, y, 15);
            if (i == kTrackCount) { say(c, 3, y, "GLOBAL", ink); continue; }
            const char number[2] = {char('1' + i), 0};
            c.text(2, y, number, ink);
            const char *const name = tr(kTrackNames[t]);
            const int all = text_length(name);
            copy_bytes(text, name, uint32_t(all <= 6 ? all + 1 : 4));
            if (all > 6) text[4] = '.', text[5] = 0;
            put_text(c, 11, y, text, ink);
            const float m = groove_.take_meter(t);
            float &level = overview_level_[t];
            level = m > level ? m : level * 0.85f;
            const float db = level > 1e-4f ? 20.0f * enaga::dsp::log10(level) : -80.0f;   // -48 dB to 0
            const int h = db <= -48.0f ? 0 : db >= 0.0f ? 7 : int((db + 48.0f) * (7.0f / 48.0f) + 0.5f);
            c.rect(50, y, 2, 7, 3);
            if (h > 0) c.rect(50, y + 7 - h, 2, h, 15);
            const int per = groove_.steps_per_bar(t, 0), at = groove_.playhead(t, 0);
            int x, w;
            if (at >= 0) seen_cell(at % per, per, &x, &w), c.rect(54 + x, y, w, 7, 6);
            const uint8_t *const seen = seen_[t];
            for (int k = 0; k < kSeenWide;) {
                int n = 1;
                while (k + n < kSeenWide && seen[k + n] == seen[k]) n++;
                if (seen[k]) c.rect(54 + k, y + 1, n, 5, off ? uint8_t(4) : seen[k]);
                k += n;
            }
            if (octave) {                              // (left of MUET, or of what else is said there)
                const int o = groove_.octave(t), w = off || song_moves_now(t * chain::kKnobs + chain::kLoud, chain_place_, &v) ? 27 : 0;
                const char oct[3] = {o < 0 ? '-' : '+', char('0' + (o < 0 ? -o : o)), 0};
                c.rect(114 - w, y, 14, 8, 15), put_text(c, 115 - w, y, oct, 0);
            }
        }
    }
    // It plays (simon, 26 Dec): its place large, what comes and in how long, what OK does; its tracks; the line's 4 settings. What was turned last, or
    // what was just done, takes the row of the two knobs that are not in hand.
    void draw_song_play(enaga::Canvas &c) {
        const chain::Playing &now = decks_.playing();
        const uint32_t in = place_in(now, decks_.own(song_clock_.state().position)), all = now.ticks ? now.ticks : 1, done = in < all ? in : all - 1;
        const chain::Place &h = chain_.places[chain_place_];
        const bool band = !thin_ && !simple();
        const int y = band ? 16 : 12, high = band ? 16 : 17;
        char text[40];
        const auto place_name = [&](char *out, int at) {
            if (!simple()) { place_text(out, chain_.places[at]); return; }
            const int which = simple_of(at);
            simple_number(out, which + 1);
        };
        place_name(text, chain_place_);
        int wide = 12 * text_length(text) + 5;
        c.rect(0, y, wide + (simple() ? 9 : 0), high, 15), c.text(3, y + 1, text, 0, 2);
        if (simple()) simple_drawing(c, simple_of(chain_place_), wide, y + 5, 0), wide += 9;
        const int next = chain_jump_ >= 0 ? chain_jump_ : chain_.next(chain_place_, chain_.loop), left = wide + 5;
        const bool some = next >= 0 && chain_.places[next].slot;
        if (some) place_name(text, next); else copy_bytes(text, tr("FIN"), uint32_t(text_length(tr("FIN"))) + 1);
        const char *const then = tr("ENSUITE");
        int x = left;
        if (left + 6 * (text_length(then) + 1 + text_length(text)) <= 98) c.text(x, y, then, 9), x += 6 * (text_length(then) + 1);
        else c.rect(x, y + 3, 5, 1, 9), c.rect(x + 3, y + 1, 1, 5, 9), c.rect(x + 4, y + 2, 1, 3, 9), x += 9;   // (no room: an arrow)
        put_text(c, x, y, text, chain_jump_ >= 0 && (now_ / 250) % 2 ? 4 : 15);
        const int s = int(float(all - done) * 60.0f / (4.0f * float(enaga::clock::sixteenth_ticks) * clock_tempo()) + 0.5f);
        label(text, "", s / 60, false);
        int n = text_length(text);
        text[n++] = ':', text[n++] = char('0' + s % 60 / 10), text[n++] = char('0' + s % 10), text[n] = 0;
        put_text(c, 127 - 6 * n, y, text, 15);
        c.rect(left - 1, y + 8, 14, 9, 15), c.text(left, y + 9, "OK", 0);
        if (chain_at_ == chain_place_) say(c, left + 16, y + 9, left + 16 + 6 * 12 <= 128 ? "ENTRE DEDANS" : "ENTRE", 15);
        else if (chain_.places[chain_at_].slot) {      // (another chosen: that one, at the next round)
            n = 0;
            if (left < 40) add_text(text, n, tr("ENTRE EN")), text[n++] = ' ';
            place_name(text + n, chain_at_);
            put_text(c, left + 16, y + 9, text, 15);
        } else say(c, left + 16, y + 9, "PLACE VIDE", 9);
        if (!band) {
            c.rect(0, 30, 128, 2, 4), c.rect(0, 30, int(uint64_t(done) * 128 / all), 2, 15);
            for (int k = 1; k < h.times; k++) c.rect(k * 128 / h.times, 30, 1, 2, 8);
        }
        draw_song_rows(c, 33);
        const int owner = song_owner_now();
        draw_song_knobs(c, 98, owner);
        const bool turned = song_last_ >= 0 && now_ - song_last_at_ < kSeenSongMs && song_last_ / chain::kKnobs == owner, told = now_ < show_until_;
        if (told || turned) {
            const int at = !told && song_last_ % chain::kKnobs >= 2 && song_last_ % chain::kKnobs < 4 ? 97 : 108;
            c.rect(0, at, 128, at == 97 ? 11 : 10, 0);
            if (told) say(c, 2, at + 1, shown_, 15); else song_says(text, song_last_), put_text(c, 2, at + 1, text, 15);
        }
        if (!simple()) draw_song_tabs(c);
    }
    // VALUE turned: the 16 songs, as the list of morceaux; a STEP picks one.
    void draw_song_choice(enaga::Canvas &c, int top) {
        say(c, 2, top + 1, "QUELLE SONG ?", 15);
        for (int i = 0; i < kChains; i++) {
            const int x = i / 8 * 64, y = 31 + i % 8 * 10;
            const bool here = i == song_shown(), kept = chain_kept_[i] || (i == chain_song_ && !chain_.empty());
            const char *const own = chain_names_.song[i];
            if (here) c.rect(x, y - 1, 63, 9, 15);
            char t[8];
            label(t, "", i + 1, false);
            c.text(x + (i < 9 ? 6 : 0) + (here ? 1 : 0), y, t, here ? 0 : kept ? 9 : 5);
            if (own[0]) c.text(x + 15, y, own, here ? 0 : 15);
            else if (kept) c.text(x + 17, y, english() ? "SET" : "SONG", here ? 0 : 7);
            else c.rect(x + 15, y + 3, 4, 1, here ? 0 : 4);
            if (chain_names_.song_icon[i]) icon(c, x + 56, y, small_icon(kFavouriteIcons[chain_names_.song_icon[i]]), 7, here ? 0 : 15);
        }
        say_pressed(c, 4, 111, "STEP:OUVRE VALUE*NOM", 9, 9);
        draw_song_tabs(c);
    }
    // A STEP held: the tracks and the blocks played at that place.
    void draw_place(enaga::Canvas &c, int top) {
        char text[24];
        show_place_name(text);
        say(c, 2, top + 1, text, 15);
        place_long(text, place());
        put_text(c, 127 - 6 * text_length(text), top + 1, text, 9);
        say(c, 2, 30, "PISTES ICI: TRK", 11);
        for (int i = 0; i < kTrackCount; i++) {
            const int t = kTrackOrder[i], x = 2 + i * 18;
            const bool off = place().mutes >> t & 1u;
            c.rect(x, 41, 16, 25, off ? 2 : 8);
            const Groove *const g = slot() == slot_of(place()) ? &groove_ : other_has(slot_of(place())) ? &decks_.groove[other()] : nullptr;
            icon(c, x + 2, 44, track_icon(g ? g->kind(t) : t), kIconSize, off ? 6 : 0);
            const char n[2] = {char('1' + i), 0};
            c.text(x + 5, 57, n, off ? 6 : 0);
            if (off) c.rect(x, 53, 16, 1, 15);
        }
        say(c, 2, 73, "BLOCS ICI: PADS 1-4", 11);
        for (int b = 0; b < Groove::kBlocks; b++) {
            const bool on = !(place().blocks >> b & 1u);
            c.rect(2 + b * 31, 84, 29, 14, on ? 15 : 3);
            const char n[2] = {char('1' + b), 0};
            c.text(14 + b * 31, 87, n, on ? 0 : 7);
        }
        for (int k = 0; k < 2; k++) {                  // over how long it begins and ends
            const int y = 104 + k * 12, over = k ? place().length : place().enter_over;
            const char l[2] = {char('C' + k), 0};
            c.rect(0, y - 1, 9, 9, 15), c.text(2, y, l, 0);
            say(c, 13, y, k ? "SORTIE" : "ENTREE", 9);
            int n = 0;
            add_text(text, n, english() ? "OVER" : "SUR"), text[n++] = ' ', add_text(text, n, tr(kLengthNames[over])), text[n] = 0;
            put_text(c, 127 - 6 * n, y, text, 15);
        }
    }
    Band chain_band() const {                          // the help on top (band())
        if (notes_here()) {
            if (chain_clr_on()) return {"STEP, ^_:LA MESURE", "TENU:TOUTE LA PLACE"};
            if (note_step_ >= 0) return {"A-D:REGLE LA NOTE", "OCT:SON OCTAVE"};
            if (recording_) return {"TRK TENU+PAD:PISTE", "AUTRE TRK:REMPLACE"};
            return note_at() >= 0 ? Band{"{}:AUTRE CLR:OTE", "A-D:REGLE LA NOTE"} : Band{"STEP:POSE {}:NOTES", "TRK:PISTE ^_:MESURE"};
        }
        if (chain_clr_on()) return {chain_view_ == kChainAutos ? "BOUTON:OTE SON $" : "STEP:SES REGLAGES", chain_view_ == kChainAutos ? "TENU:LES 5 ICI" : chain_view_ == kChainPass ? "TENU:PASSAGE DEFAUT" : "TENU:VIDE LA SONG"};
        if (chain_view_ == kChainPass && chain_.places[chain_at_].slot) return {"PLAY:ECOUTE TRK:COUPE", "{}:FIN/DEBUT ^_:AUTRE"};
        if (chain_view_ == kChainAutos && song_lines_) return song_lines_ == 1 ? Band{"VALUE:AMPLITUDE $", "TRK:SA LIGNE F7:SORT"} : Band{"REC+PLAY:VALUE TRACE", "CLR*OTE OK:RETOUR"};
        if (chain_view_ == kChainAutos) return lane_track_ >= 0 ? Band{"REC PUIS A-D", "F7:GLOBAL"} : Band{"REC PUIS A-D", "TRK:SA PISTE F7:SORT"};
        if (chain_step_ >= 0 && chain_.places[chain_at_].slot) return {"TRK:PISTE PADS:BLOCS", "C,D:LONGUEURS"};
        if (song_held_ >= 0) return {"A-D:SES REGLAGES", "LACHER:SOLO"};
        if (chain_on_) return {"^_:LIGNE TRK:COUPE", "OK:ENTRE STEP:SAUTE"};
        if (choosing_song()) return {"STEP:OUVRE CETTE SONG", "VALUE*SON NOM"};
        return {"STEP:PLACE A:MORCEAU", "C*PASSAGE VALUE:SONG"};
    }
    void show_place_name(char *out) const { label(out, "PLACE", chain_at_ + 1, false); }
    // The passage: the last bar of this one, the first of the next, side by side; what is cut of each; what it does under them.
    void draw_passage(enaga::Canvas &c, int top) {
        const int a = chain_heard_ && chain_first_ >= 0 ? chain_first_ : chain_at_, b = chain_.next(a, true);
        const chain::Place &p = chain_.places[a];
        char text[24];
        say(c, 2, top + 1, "PASSAGE", 15);
        if (b >= 0) {
            place_text(text, p);
            int n = text_length(text);
            text[n++] = ' ', add_text(text, n, tr("VERS")), text[n++] = ' ';
            place_text(text + n, chain_.places[b]);
            say_right(c, 126, top + 1, text, 9);
        }
        for (int side = 0; side < 2; side++) {
            const int x = side * 65, which = side ? (b < 0 ? -1 : slot_of(chain_.places[b])) : slot_of(p);
            const bool on = side == chain_side_;
            c.rect(x, 25, 63, 9, on ? 15 : 4);
            say(c, x + 2, 26, side ? "ENTREE" : "SORTIE", on ? 0 : 13);
            if (which >= 0 && tempos_[which] >= kTempoMin) label(text, "", tempos_[which], false), say_right(c, x + 61, 26, text, on ? 0 : 13);
            if (which < 0) continue;
            const Groove *const g = slot() == which ? &groove_ : other_has(which) ? &decks_.groove[other()] : nullptr;
            const chain::Place &own = chain_.places[side ? b : a];
            const uint8_t cut = side ? own.cut_in : own.cut_out, gone = own.mutes;
            const int over = (side ? own.enter_over : own.length) == 0 ? 8 : 16, from = side ? 74 : 4;   // (how much of the bar the passage takes)
            for (int i = 0; i < kTrackCount; i++) {
                const int t = kTrackOrder[i], y = 37 + i * 6;
                const uint32_t notes = g ? g->bar_picture(t, side == 0) : 0;
                for (int k = 0; k < kSteps; k++) c.rect(from + k * 3 + k / 4, y, 2, 4, gone >> t & 1u ? 1 : notes >> k & 1u ? (side ? 15 : 12) : 3);
                if (cut >> t & 1u) {
                    const int k = side ? 0 : kSteps - over;
                    c.rect(from + k * 3 + k / 4, y - 1, over * 3 + over / 4, 6, 0);
                    c.rect(from + k * 3 + k / 4, y + 1, over * 3 + over / 4 - 1, 2, on ? 15 : 9);
                }
                if (side == 0) tiny_digits(c, 62, y, i + 1, 11);
            }
        }
        if (chain_on_) {                               // where it is, over the bar shown
            const chain::Playing &now = decks_.playing();
            const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
            if (chain_place_ == a && in < now.ticks && now.ticks - in <= kBarTicks) c.rect(4 + int((kBarTicks - (now.ticks - in)) * 52 / kBarTicks), 35, 1, 43, 15);
            else if (chain_place_ == b && in < kBarTicks) c.rect(74 + int(in * 52 / kBarTicks), 35, 1, 43, 15);
        }
        // What each side does over its length, drawn as its volume or its filter goes; then its two knobs.
        for (int side = 0; side < 2; side++) {
            const int x = side ? 74 : 4, kind = side ? (b < 0 ? 0 : int(chain_.places[b].enter)) : int(p.pass);
            const bool on = side == chain_side_;
            const uint8_t g = on ? 11 : 6;
            for (int k = 0; k < 52; k++) {
                const float at = float(side ? k : 51 - k) / 51.0f;
                int h = 8;
                if (side ? kind != chain::kEnterNet : kind == chain::kFilter || kind == chain::kFade) h = 1 + int(at * 7.0f + 0.5f);
                else if (!side && kind == chain::kDub) h = k % 13 < 8 - k / 13 * 2 ? 8 - k / 13 * 2 : 1;
                else if (!side && kind == chain::kTail) h = k < 40 ? 8 : 8 - (k - 40) / 2;
                c.rect(x + k, 90 - h, 1, h, g);
            }
            const char *const what = side ? (b < 0 ? "-" : kEnterNames[kind]) : kPassNames[kind], *const over = side ? (b < 0 ? "-" : kLengthNames[chain_.places[b].enter_over]) : kLengthNames[p.length];
            for (int k = 0; k < 2; k++) {
                const int y = 95 + k * 11, left = side * 65;
                const char letter[2] = {char('A' + side * 2 + k), 0};
                c.rect(left, y - 1, 9, 9, 15), c.text(left + 2, y, letter, 0);
                say(c, left + 12, y, k ? over : what, chain_knob_ == side * 2 + k ? 15 : 11);
            }
        }
        if (now_ < show_until_) say(c, 2, 120, shown_, 15);
        else say(c, 2, 120, chain_heard_ ? (recording_ ? "REC + A-D" : "STOP") : "PLAY:ECOUTE", 15), say(c, 74, 120, "TRK:COUPE", 9);
    }
    // F7: what the song does, from its first place to its last: GLOBAL's A-D and volume, or a track's (TRK).
    void draw_song_autos(enaga::Canvas &c, int top) {
        const int owner = lane_owner(), shown_at = chain_on_ && chain_place_ >= 0 ? chain_place_ : chain_at_;
        say(c, 2, top + 1, lane_track_ >= 0 ? kTrackNames[lane_track_] : "GLOBAL", 15);
        say_right(c, 126, top + 1, recording_ ? "REC" : "REC + A-D", recording_ ? 15 : 9);
        int last = 0;
        for (int k = 0; k < chain::kPlaces; k++) if (chain_.places[k].slot) last = k;
        const int all = last + 1 < 4 ? 4 : last + 1, first = all <= 16 ? 0 : within(shown_at - 7, 0, all - 16), shown = all <= 16 ? all : 16;
        for (int k = 0; k < chain::kKnobs; k++) draw_lane(c, owner * chain::kKnobs + k, 25 + k * 19, first, shown, shown_at, k == chain_knob_);
        const bool told = now_ < show_until_;
        if (told) say(c, 2, 120, shown_, 15); else draw_two_tabs(c, 0);
    }
    // F7 held: one place's own, as the AUTOMATIONS of a morceau. A curve along the place, all its rounds: a line at each of them.
    void song_curve(int owner, int row, int at, int8_t *out, int wide) const {
        if (row == kSongExtra && owner < kTrackCount) {   // (heard: up; cut: down)
            uint16_t when[kAutoWide] = {};
            const uint32_t all = place_ticks(at);
            for (int x = 0; x < wide; x++) out[x] = -1;
            for (int i = 0; i < chain_.tracks.cut_count && all; i++) {
                const chain::Cut &k = chain_.tracks.cuts[i];
                const uint32_t ticks = k.at * chain::kCutTicks;
                if (k.place != at || (k.what & 127) != owner || ticks >= all) continue;
                const int x = int(uint64_t(ticks) * uint32_t(wide) / all);
                if (k.at >= when[x]) when[x] = k.at, out[x] = k.what & 128 ? 0 : 16;
            }
            int8_t v = chain_.places[at].mutes >> owner & 1u ? 0 : 16;
            for (int x = 0; x < wide; x++) { if (out[x] >= 0) v = out[x]; out[x] = v; }
            return;
        }
        const chain::Line *const n = row < kSongExtra ? chain_.tracks.line(owner * chain::kKnobs + row, at) : nullptr;
        const int held = row < kSongExtra ? 0 : chain_.held(chain::kTempo, at);
        for (int x = 0; x < wide; x++) {
            bool none;
            const float to = float(x) / float(wide), v = n ? chain::line_at(*n, to, &none) : row < kSongExtra ? 0.0f : chain::lane_at(chain_.autos[chain::kTempo][at], to, held, true, &none);
            const int shown = int(v < 0.0f ? v - 0.5f : v + 0.5f);
            out[x] = int8_t(n && n->aim.fixed() ? aim_turned(n->aim, shown) : shown);
        }
    }
    uint32_t place_ticks(int at) const {               // (how long it is: its morceau open, or its bars as last heard)
        const int which = slot_of(chain_.places[at]);
        if (which < 0) return 0;
        const int bars = which == slot() ? groove_.round_bars() : other_has(which) ? decks_.groove[1 - deck_at()].round_bars() : int(rounds_[which]);
        return uint32_t(bars) * kBarTicks * chain_.places[at].times;
    }
    void draw_song_lines(enaga::Canvas &c, int top) {
        const int at = chain_at_, own = lane_owner(), rounds = chain_.places[at].times;
        const bool here = song_plays() && at == chain_place_, some = chain_.places[at].slot != 0;
        const int steps = rounds * kSteps, step = here ? within(int(song_along() * float(steps)), 0, steps - 1) : -1;
        int8_t curve[kAutoWide];
        char text[24];
        int n = 0;
        if (thin_) {                                   // (play or stop stay at the right)
            c.rect(0, 0, 113, kThin, 15);
            auto_mark(c, 2, 2, 0);
            if (song_lines_ == 2) {
                if (lane_track_ >= 0) text[n++] = trk_number(lane_track_), text[n++] = ' ';
                text[n] = 0, add_text(text, n, tr(lane_track_ >= 0 ? kTrackNames[lane_track_] : "GLOBAL"));
            } else add_text(text, n, tr("PLACE")), text[n++] = ' ', label(text + n, "", at + 1, false);
            put_text(c, 17, 2, text, 0);
            place_text(text, chain_.places[at]);
            put_text(c, 111 - 6 * text_length(text), 2, text, 0);
        }
        if (!some) say(c, 2, top + 1, "PLACE VIDE", 9);
        else if (song_lines_ == 1) {
            for (int i = 0; i <= kSongLine; i++) {
                if (i & 1) render_pending();
                const int owner = i == kSongLine ? int(chain::kGlobal) : int(kTrackOrder[i]), y = top + i * 13;
                int count = 0, first = -1;
                for (int r = kSongRows - 1; r >= 0; r--) if (song_row_any(owner, r, at)) count++, first = r;
                const uint8_t grey = count ? 12 : 5;
                if (i == kSongLine) c.text(1, y + 2, "GLOB", grey);
                else {
                    const Groove *const g = slot() == slot_of(chain_.places[at]) ? &groove_ : nullptr;
                    icon(c, 2, y, track_icon(g ? g->kind(owner) : owner), kIconSize, grey);
                    const char number[2] = {char('1' + i), 0};
                    c.text(15, y + 2, number, grey);
                }
                if (count) {
                    song_curve(owner, first, at, curve, kAutoWide);
                    draw_curve(c, curve, 27, kAutoWide, y, 11, owner == own ? 15 : 10, steps, step);
                    auto_mark(c, 109, y + 2, 9), number_right(c, 127, y + 2, count, 15);
                } else c.rect(27, y + 5, kAutoWide, 1, 3), c.text(121, y + 2, "-", 5);
                if (owner == own) line_frame(c, y - 1, 13);
            }
        } else {
            for (int r = 0; r < kSongRows; r++) {
                if (r & 1) render_pending();
                const int y = top + 1 + r * 17;
                const bool chosen = r == chain_knob_, moves = song_row_any(own, r, at);
                const char letter[2] = {r == chain::kLoud ? 'V' : char('A' + r), 0};
                if (r < kSongExtra) c.rect(2, y + 3, 7, 9, chosen ? 15 : 9), c.text(3, y + 4, letter, 0);
                char name[24];
                short_name(name, tr(song_row_name(own, r, at)), 8);
                put_text(c, 11, y + 4, name, chosen ? 15 : moves ? 11 : 6);
                if (moves) song_curve(own, r, at, curve, kAutoNarrow), draw_curve(c, curve, 61, kAutoNarrow, y, 15, chosen ? 15 : 9, steps, step);
                else c.rect(61, y + 7, kAutoNarrow, 1, 3);
                int v = 0;
                text[0] = 0;
                if (r == kSongExtra) { if (own == chain::kGlobal && moves) label(text, "", tempo_now_at(at), true); }
                else if (song_moves_now(own * chain::kKnobs + r, at, &v)) {
                    label(text, "", r == chain::kLoud ? 100 + v : v, r != chain::kLoud);
                    if (r == chain::kLoud) { const int l = text_length(text); if (l < 4) text[l] = '%', text[l + 1] = 0; }
                }
                put_text(c, 127 - 6 * text_length(text), y + 4, text, chosen ? 15 : 9);
                if (chosen) line_frame(c, y - 1, 17);
            }
        }
        if (now_ < show_until_) say(c, 1, 121, shown_, 15);
        else if (song_lines_ == 2) band_line(c, 1, 121, recording_ && here ? "OK:RETOUR VALUE:TRACE" : "OK:RETOUR REC:TRACER");
        else {
            band_line(c, 1, 121, "OK:OUVRE");
            n = 0;
            add_text(text, n, "VALUE:"), percent_text(text + n, some ? amp_shown() : 100);
            band_line(c, 128 - 6 * text_length(text), 121, text);
        }
    }
    // One line over the places drawn: up and down from its middle, the morceau as it is; a choice, from the bottom.
    void draw_lane(enaga::Canvas &c, int l, int y, int first, int shown, int at, bool lit) {
        const int k = l % chain::kKnobs;
        const char letter[2] = {k == chain::kLoud ? 'V' : char('A' + k), 0};
        c.rect(0, y, 9, 8, 15), c.text(2, y, letter, 0);
        if (chain_.places[at].slot) {
            say(c, 12, y, k == chain::kLoud && l < kTrackCount * chain::kKnobs ? "VOLUME, MUET" : lane_name(l, at), lit ? 15 : 9);
            int v = 0;
            const bool some = song_moves_now(l, at, &v);
            char text[16];
            if (const chain::Line *const n = chain_.tracks.line(l, at); n && some) v = n->aim.by(v);
            label(text, "", k == chain::kLoud ? 100 + v : v, k != chain::kLoud);
            if (k == chain::kLoud) { const int n = text_length(text); text[n] = '%', text[n + 1] = 0; }
            put_text(c, 127 - 6 * text_length(text), y, text, some ? (lit ? 15 : 11) : 5);
        }
        c.rect(0, y + 9, 128, 9, 2);
        for (int i = 0; i < shown; i++) {
            const int p = first + i, from = i * 128 / shown, to = (i + 1) * 128 / shown;
            if (!chain_.places[p].slot) continue;
            if (p == at) c.rect(from, y + 9, to - from - 1, 9, 4);
            const chain::Line *const n = chain_.tracks.line(l, p);
            const int wide = to - from - 1, owner = l / chain::kKnobs;
            int8_t heard[kAutoWide];                   // (the volume's line of a track: where it is cut, at the bottom)
            const bool cuts = k == chain::kLoud && owner < kTrackCount && wide <= int(sizeof heard) && (chain_.places[p].mutes >> owner & 1u || chain_.tracks.has_cuts(p, uint8_t(1u << owner)));
            if (cuts) song_curve(owner, kSongExtra, p, heard, wide);
            c.rect(from, y + 13, wide, 1, 6);
            if (n) {
                const chain::Aim &a = n->aim;
                const int far = k == chain::kLoud ? 100 : within(int(a.high) - int(a.low), 1, 127);
                for (int x = from; x < to - 1; x++) {
                    bool none;
                    const float v = chain::line_at(*n, float(x - from) / float(to - from), &none);
                    if (none) continue;
                    if (a.fixed()) {
                        const int h = 1 + within(int(float(aim_turned(a, int(v)) - a.low) * 8.0f / float(far) + 0.5f), 0, 8);
                        c.rect(x, y + 18 - h, 1, h, lit ? 13 : 9);
                        continue;
                    }
                    const int h = within(int(v * 4.0f / float(far) + (v < 0.0f ? -0.99f : v > 0.0f ? 0.99f : 0.0f)), -4, 4);
                    c.rect(x, y + 13 - (h > 0 ? h : 0), 1, (h < 0 ? -h : h) + 1, lit ? 15 : 11);
                }
            }
            for (int x = 0; cuts && x < wide; x++) {
                const bool off = heard[x] == 0;
                if (off) c.rect(from + x, y + 9, 1, 8, p == at ? 4 : 2), c.rect(from + x, y + 17, 1, 1, 15);
                if (off != (x > 0 && heard[x - 1] == 0)) c.rect(from + x, y + 13, 1, 5, 15);
            }
            if (chain_on_ && p == chain_place_) {
                const chain::Playing &now = decks_.playing();
                const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
                if (now.ticks && in < now.ticks) c.rect(from + int(uint64_t(in) * uint32_t(to - from - 1) / now.ticks), y + 9, 1, 9, 15);
            }
        }
    }
