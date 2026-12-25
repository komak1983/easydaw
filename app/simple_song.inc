    // ---- MODE SIMPLE's song (simon: a child who really wants to make one). Included in simple.inc. F4's second page: the mode song's (chain.inc) with the
    // same gestures, STEP a place, A its morceau, B how many times, PLAY, STOP; no passage, cuts nor automations. One song, of its 16 morceaux (SONGJ.BIN).
    static constexpr int kSimpleSong = kChains, kSimpleTimes = 4;
    static constexpr int kSimpleSung = 16;             // (J17 on: 81 to 96 in a place would be chain::kOwn's)
    static constexpr uint32_t kSimpleTurnMs = 1300;
    void simple_page(int page) {
        songs_page_ = page;
        if (page != 2) return;
        if (chain_song_ != kSimpleSong) chain_open(kSimpleSong);
        chain_view_ = kChainGrid, chain_step_ = -1, chain_turned_ = 0;
        if (chain_on_) chain_at_ = chain_place_;
    }
    // Between the whole app's song and this one, or one of the 16 opened: the music stopped, the song kept, nothing of it left on what is open.
    void simple_song_off(bool out) {
        if (chain_on_) song_clock_.stop();
        chain_leave();
        songs_page_ = 0;
        if (!out) return;
        song_clock_.stop();
        chain_store();
        chain_song_ = -1, chain_can_undo_ = chain_can_redo_ = false, chain_unsaved_ = false;
    }
    // A screen of one morceau while the song plays: that place goes round until F4 (chain_hold), and can be recorded into.
    bool simple_song_plays(const char *then) {         // recording: not while the song goes on; what to do instead
        if (!song_moves() && !ready_on_) return false;
        show_text(song_moves() ? then : "LA SONG CHARGE");
        return true;
    }
    bool simple_song_key(int key) {                    // true: that page's
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {
            const int at = key - ENAGA_KEY_STEP1;
            chain_at_ = at, chain_turned_ = 0;
            if (chain_on_ && chain_.places[at].slot && at != chain_place_) chain_jump_ = at, show_text("AU TOUR SUIVANT");
            else if (chain_on_) chain_jump_ = -1;
            return true;
        }
        switch (key) {
        case ENAGA_KEY_F5:
            if (chain_on_ || ready_on_) return true;
            chain_play();                              // from the place chosen, as in the whole app
            return true;
        case ENAGA_KEY_F6:
            ready_on_ = false;
            simple_stop();
            return true;
        case ENAGA_KEY_OK:
            if (ready_on_) return true;
            if (place().slot) chain_down(); else show_text("A: TON MORCEAU");
            return true;
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT: chain_at_ = (chain_at_ + (key == ENAGA_KEY_RIGHT ? 1 : 15)) % chain::kPage, chain_turned_ = 0; return true;
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN: chain_at_ = (chain_at_ + 8) % chain::kPage, chain_turned_ = 0; return true;
        case ENAGA_KEY_F2: return true;
        default: return false;
        }
    }
    void simple_song_turn(int encoder, int delta) {
        if (encoder > 1 || ready_on_) return;
        const bool new_go = encoder != chain_knob_ || chain_turned_ == 0 || now_ - chain_turned_ > 1500;
        const int one = delta > 0 ? 1 : -1;
        if (encoder == 1 && !place().slot) { show_text("A: TON MORCEAU"); return; }
        if (encoder == 0 && chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        int to = place().slot ? slot_of(place()) - kSlots : one > 0 ? -1 : kSimpleSung;
        if (encoder == 0) {                            // the next one there is; at the end, it stays
            const int was = to;
            do to += one; while (to >= 0 && to < kSimpleSung && !simple_there(to));
            if (to < 0 || to >= kSimpleSung) to = was;
            if (to < 0 || to >= kSimpleSung) { show_text("AUCUN MORCEAU"); return; }
        }
        if (new_go) chain_edit(); else chain_edited();
        chain_knob_ = encoder, chain_turned_ = now_ ? now_ : 1;
        if (encoder == 1) { place().times = uint8_t(within(place().times + one, 1, kSimpleTimes)); return; }
        if (!place().slot) place() = chain::Place();
        place().slot = uint8_t(kSlots + to + 1);
        chain_next_ = -1;
    }
    bool simple_there(int i) const { return simple_song_[i] || i == slot() - kSlots; }

    static void simple_number(char *out, int n) { int k = 0; if (n > 9) out[k++] = char('0' + n / 10); out[k++] = char('0' + n % 10), out[k] = 0; }
    void simple_drawing(enaga::Canvas &canvas, int which, int x, int y, uint8_t grey, int scale = 1) {   // a morceau's own (VALUE), else a note
        const int own = which >= 0 && which < kSimpleSlots ? simple_icon_[which] : 0;
        icon(canvas, x, y, small_icon(own ? kKidIcons[own] : "NOTE"), 7, grey, scale);
    }
    void draw_simple_tabs(enaga::Canvas &canvas) {     // over the two keys under the screen
        for (int p = 0; p < 2; p++) {
            const bool on = (songs_page_ == 2) == (p == 1);
            canvas.rect(p * 64, 119, p ? 64 : 63, 9, on ? 15 : 4);
            say_mid(canvas, 32 + p * 64, 120, p ? (english() ? "SET" : "SONG") : "MORCEAUX", on ? 0 : 13);
        }
    }
    void draw_simple_song(enaga::Canvas &canvas) {
        const bool playing = song_clock_.running();
        canvas.clear();
        canvas.rect(0, 0, 128, 11, 15);
        say_mid(canvas, 64, 2, english() ? "SET" : "SONG", 0);
        if (playing) for (int i = 0; i < 4; i++) canvas.rect(118 + i, 2 + i, 1, 7 - 2 * i, 0); else canvas.rect(117, 3, 5, 5, 0);
        const int last = chain_.before(chain::kPage, false);
        char text[8];
        for (int k = 0; k < chain::kPage; k++) {       // as the STEP keys lie: 2 rows of 8
            const chain::Place &p = chain_.places[k];
            const int x = (k & 7) * 16, y = 18 + (k >> 3) * 31;
            const bool here = k == chain_at_, plays = chain_on_ && k == chain_place_, asked = chain_on_ && k == chain_jump_ && (now_ / 250) % 2 == 0;
            const bool lit = plays || asked || (here && !chain_on_);
            if (here) canvas.rect(x, y - 2, 16, 32, 15), canvas.rect(x + 1, y - 1, 14, 30, 0);
            if (!p.slot) { canvas.rect(x + 7, y + 13, 2, 2, here || k == last + 1 ? 15 : 5); continue; }
            canvas.rect(x + 2, y, 12, 21, lit ? 15 : 8);
            const int which = slot_of(p) - kSlots;
            simple_number(text, which + 1);
            canvas.text(x + (which < 9 ? 6 : 2), y + 2, text, 0);
            simple_drawing(canvas, which, x + 4, y + 12, 0);
            for (int t = 0; t < p.times && t < kSimpleTimes; t++) canvas.rect(x + 2 + t * 3, y + 23, 2, 4, lit ? 15 : 8);
        }
        draw_simple_tabs(canvas);
        const chain::Place &p = place();
        const bool told = now_ < show_until_, turned = chain_turned_ && now_ - chain_turned_ < kSimpleTurnMs;
        if (chain_on_ && chain_place_ >= 0 && !turned) {   // playing: which one, how far, what comes
            const chain::Place &h = chain_.places[chain_place_];
            const chain::Playing &now = decks_.playing();
            const uint32_t in = place_in(now, decks_.own(song_clock_.state().position)), all = now.ticks ? now.ticks : 1, done = in < all ? in : all - 1;
            const int times = h.times ? h.times : 1, next = chain_jump_ >= 0 ? chain_jump_ : chain_.next(chain_place_, chain_.loop);
            simple_drawing(canvas, slot_of(h) - kSlots, 6, 82, 15, 3);
            say(canvas, 34, 82, "JOUE", 9);
            char turn[12] = "1/1";
            turn[0] = char('1' + int(uint64_t(done) * uint32_t(times) / all)), turn[2] = char('0' + times);
            say_right(canvas, 126, 82, turn, 15), say_right(canvas, 104, 82, "FOIS", 15);
            canvas.rect(34, 95, 92, 6, 4), canvas.rect(34, 95, int(uint64_t(done) * 92 / all), 6, 15);
            for (int k = 1; k < times; k++) canvas.rect(34 + k * 92 / times, 95, 1, 6, 0);
            if (told) { say(canvas, 2, 108, shown_, 15); return; }
            say(canvas, 34, 107, "ENSUITE", 9);
            if (next >= 0 && chain_.places[next].slot) {
                const int which = slot_of(chain_.places[next]) - kSlots;
                simple_number(text, which + 1);
                simple_drawing(canvas, which, 104, 106, 13), say_right(canvas, 126, 107, text, 13);
            } else say_right(canvas, 126, 107, "FIN", 13);
            return;
        }
        const auto line = [&](int y, int k, const char *name) { const char l[2] = {char('A' + k), 0}; canvas.rect(0, y - 1, 9, 9, 15), canvas.text(2, y, l, 0), say(canvas, 13, y, name, 13); };
        line(85, 0, morceau_word()), line(97, 1, "FOIS");
        if (p.slot) {
            const int which = slot_of(p) - kSlots;
            simple_number(text, which + 1);
            simple_drawing(canvas, which, 104, 85, 15), say_right(canvas, 126, 85, text, 15);
            simple_number(text, p.times), say_right(canvas, 126, 97, text, 15);
            if (turned && chain_knob_ == 0) {          // the one chosen, large
                canvas.rect(20, 28, 88, 54, 15), canvas.rect(22, 30, 84, 50, 0);
                simple_number(text, which + 1);
                big_text(canvas, which < 9 ? 34 : 24, 36, text, 15, which < 9 ? 4 : 3), simple_drawing(canvas, which, 68, 36, 15, 4);
                say_mid(canvas, 64, 70, morceau_word(), 13);
            }
        }
        say_mid(canvas, 64, 109, told ? shown_ : p.slot ? "PLAY: D'ICI" : "A: TON MORCEAU", told ? 15 : 9);
    }
