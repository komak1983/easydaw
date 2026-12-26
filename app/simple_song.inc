    // ---- MODE SIMPLE's songs (simon: a child who really wants to make one; 4 of them). Included in simple.inc. F4's second page: the mode song's
    // (chain.inc) with the same gestures: STEP a place, A its morceau, B how many times, C how it begins, D how it ends (simon, 26 Dec), a STEP held + C, D over how long, VALUE which song; playing, TRK cuts a track, A-D are GLOBAL's 4, a
    // TRK held its own 4 and its volume, all of it live (nothing recorded: a track cut stays cut over the next ones, the settings are the morceau's again when another one comes; all of it at STOP). After the last place, A to the left: LOOP (chain_round). It plays copies
    // of the 32, never them (simon). No window of the passage (a menu under a menu), no automation.
    static constexpr int kSimpleTimes = 4;
    static constexpr uint32_t kSimpleTurnMs = 1300;
    void simple_page(int page) {
        songs_page_ = page;
        if (page != 2) return;
        if (chain_song_ < kChains) chain_open(kChains + kid_last_);
        songs_until_ = 0, song_held_ = -1;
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
        pick_settle();
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {
            const int at = key - ENAGA_KEY_STEP1;
            if (choosing_song()) { if (at < kKidChains) song_pick(kChains + at), songs_until_ = 0; return true; }
            chain_at_ = at, chain_turned_ = 0;
            simple_place_ = key, chain_step_since_ = now_, chain_step_used_ = false;
            if (chain_on_ && chain_.places[at].slot && at != chain_place_) chain_jump_ = at, show_text("AU TOUR SUIVANT");
            else if (chain_on_) chain_jump_ = -1;
            return true;
        }
        songs_until_ = 0;
        switch (key) {
        case ENAGA_KEY_F5:
            if (ready_on_) return true;                // (while it plays: every track heard again)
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
    // Its 16 STEPs are 2 bars, one of the engine's: 1, 2, 4, 8 bars as the child counts them, or the whole place (16: longer than any).
    static constexpr const char *kSimpleLengths[chain::kLengths] = {"1 MES.", "2 MES.", "4 MES.", "8 MES.", "TOUT", "TOUT"};
    static uint8_t simple_length(int now, int by) { const int to = within((now > 4 ? 4 : now) + by, 0, 4); return uint8_t(to == 4 ? int(chain::kWhole) : to); }
    // A STEP held, stopped: C and D say over how long its place begins and ends.
    int simple_place_ = -1;                            // (that key)
    bool simple_lengths() const { return !song_plays() && simple_place_ == ENAGA_KEY_STEP1 + chain_at_ && chain_.places[chain_at_].slot; }
    void simple_song_turn(int encoder, int delta) {
        if (ready_on_) return;
        if (song_plays()) { if (song_held_ >= 0) song_pads(); song_turn(song_held_ >= 0 ? song_owner_held() : int(chain::kGlobal), encoder, delta); return; }
        if (song_held_ >= 0) { song_held_used_ = true, show_text("PLAY D'ABORD"); return; }
        if (encoder == 4) { song_pick(choosing_song() ? kChains + (chain_song_ - kChains + kKidChains + (delta > 0 ? 1 : -1)) % kKidChains : chain_song_); return; }
        if (encoder < 2 && simple_lengths()) chain_step_used_ = false;   // (A, B: as without it)
        if (encoder > 3) return;
        const bool new_go = encoder != chain_knob_ || chain_turned_ == 0 || now_ - chain_turned_ > 1500;
        chain_knob_ = encoder, chain_turned_ = now_ ? now_ : 1;
        if (encoder == 0) { chain_choose(delta); return; }
        pick_settle();
        if (!place().slot) { show_text("A: TON MORCEAU"); return; }
        if (new_go) chain_edit(); else chain_edited();
        chain::Place &p = place();
        const int one = delta > 0 ? 1 : -1;
        if (encoder == 1) p.times = uint8_t(within(p.times + one, 1, kSimpleTimes));
        else if (simple_lengths()) {
            chain_step_used_ = true;
            if (encoder == 2) p.enter_over = simple_length(p.enter_over, one);
            else p.length = simple_length(p.length, one);
        } else if (encoder == 2) set_enter(p, p.enter + one);
        else set_pass(p, p.pass + one);
    }
    int simple_of(int at) const { const int from = origin(at); return from < 0 ? -1 : from - kSlots; }   // (which of the 32 that place's copy was made from)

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
        { char name[20]; chain_name(name, chain_song_, false), put_text(canvas, 64 - 3 * text_length(name), 2, name, 0); }
        if (playing) for (int i = 0; i < 4; i++) canvas.rect(118 + i, 2 + i, 1, 7 - 2 * i, 0); else canvas.rect(117, 3, 5, 5, 0);
        const int last = chain_.before(chain::kPage, false);
        char text[20];
        if (song_time(text)) put_text(canvas, 2, 2, text, 0);   // (how long it all is)
        const bool plays_now = song_plays();
        for (int k = 0; k < chain::kPage; k++) {       // as the STEP keys lie: 2 rows of 8 (playing: the one of the place chosen)
            if (plays_now && (k >> 3) != (chain_at_ >> 3)) continue;
            const chain::Place &p = chain_.places[k];
            const int x = (k & 7) * 16, y = 18 + (plays_now ? 0 : k >> 3) * 31;
            const bool here = k == chain_at_, plays = chain_on_ && k == chain_place_, asked = chain_on_ && k == chain_jump_ && (now_ / 250) % 2 == 0;
            const bool lit = plays || asked || (here && !chain_on_);
            if (here) canvas.rect(x, y - 2, 16, 32, 15), canvas.rect(x + 1, y - 1, 14, 30, 0);
            const bool chosen = here && picking();
            if (!p.slot && !chosen && chain_.loop && chain_.is_end(k)) { loop_card(canvas, x + 2, y, 18, here ? 15 : 8); continue; }
            if (!p.slot && !chosen) { canvas.rect(x + 7, y + 13, 2, 2, here || k == last + 1 ? 15 : 5); continue; }
            canvas.rect(x + 2, y, 12, 18, lit ? 15 : 8);
            const int which = chosen ? pick_from_ - kSlots : simple_of(k);
            simple_number(text, which + 1);
            canvas.text(x + (which < 9 ? 6 : 2), y + 1, text, 0);
            simple_drawing(canvas, which, x + 4, y + 10, 0);
            for (int t = 0; t < p.times && t < kSimpleTimes; t++) canvas.rect(x + 2 + t * 3, y + 19, 2, 3, lit ? 15 : 8);
            if (p.slot) enter_sign(canvas, x + 2, y + 24, p.enter, here ? 15 : 9), exit_sign(canvas, x + 9, y + 24, p.pass, here ? 15 : 9);
        }
        draw_simple_tabs(canvas);
        if (choosing_song()) { draw_simple_choice(canvas); return; }
        const chain::Place &p = place();
        const bool told = now_ < show_until_;
        if (plays_now) {                               // how far, then its tracks and what the hands do
            const chain::Playing &now = decks_.playing();
            const uint32_t in = place_in(now, decks_.own(song_clock_.state().position)), all = now.ticks ? now.ticks : 1, done = in < all ? in : all - 1;
            const int times = chain_.places[chain_place_].times;
            canvas.rect(2, 50, 124, 3, 4), canvas.rect(2, 50, int(uint64_t(done) * 124 / all), 3, 15);
            for (int k = 1; k < times; k++) canvas.rect(2 + k * 124 / times, 50, 1, 3, 0);
            draw_song_hands(canvas);
            return;
        }
        if (!p.slot && !picking()) { draw_empty_place(canvas, 81, "A: TON MORCEAU"); return; }
        const auto line = [&](int y, int k, const char *name) { const char l[2] = {char('A' + k), 0}; canvas.rect(0, y - 1, 9, 9, 15), canvas.text(2, y, l, 0), say(canvas, 13, y, name, 13); };
        line(81, 0, morceau_word()), line(91, 1, "FOIS");
        if (p.slot || picking()) {
            const int which = picking() ? pick_from_ - kSlots : simple_of(chain_at_);
            simple_number(text, which + 1);
            simple_drawing(canvas, which, 104, 81, 15), say_right(canvas, 126, 81, text, 15);
            simple_number(text, p.times), say_right(canvas, 126, 91, text, 15);
            const bool over = simple_lengths() && (chain_step_used_ || now_ - chain_step_since_ >= kLongMs);   // ("SUR 1 MES.")
            for (int k = 0; k < 2 && !(k && told); k++) {
                line(101 + 10 * k, 2 + k, k ? "SORTIE" : "ENTREE");
                const char *const what = over ? kSimpleLengths[k ? p.length : p.enter_over] : k ? kPassNames[p.pass] : kEnterNames[p.enter];
                char says[20];
                int n = 0;
                if (over) add_text(says, n, english() ? "OVER " : "SUR ");
                add_text(says, n, tr(what)), says[n] = 0;
                put_text(canvas, 127 - 6 * n, 101 + 10 * k, says, 15);
            }
            if (picking()) {          // the one chosen, large
                canvas.rect(20, 28, 88, 54, 15), canvas.rect(22, 30, 84, 50, 0);
                simple_number(text, which + 1);
                big_text(canvas, which < 9 ? 34 : 24, 36, text, 15, which < 9 ? 4 : 3), simple_drawing(canvas, which, 68, 36, 15, 4);
                say_mid(canvas, 64, 70, morceau_word(), 13);
            }
        }
        if (told) say_mid(canvas, 64, 110, shown_, 15);
    }
    void draw_simple_choice(enaga::Canvas &canvas) {   // VALUE turned: the 4 songs, a STEP or VALUE picks one
        canvas.rect(0, 12, 128, 106, 0);
        say(canvas, 2, 16, "QUELLE SONG ?", 15);
        for (int i = 0; i < kKidChains; i++) {
            const int x = i * 32;
            const bool here = kChains + i == chain_song_, kept = chain_kept_[kChains + i] || (here && !chain_.empty());
            canvas.rect(x + 2, 32, 28, 44, here ? 15 : kept ? 8 : 3);
            const char n[2] = {char('1' + i), 0};
            canvas.text(x + 10, 44, n, 0, 2);
        }
        say_mid(canvas, 64, 92, "STEP 1-4: OUVRE", 9);
        draw_simple_tabs(canvas);
    }
