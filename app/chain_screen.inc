    // ---- Mode song on the screen (inside chain.inc). ----
    void tiny_digits(enaga::Canvas &c, int x, int y, int v, uint8_t g) {   // 3 by 5 a digit: rows only 6 apart
        static constexpr uint16_t kD[10] = {0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7292, 0x7bef, 0x7bcf};
        char d[4];
        int n = 0;
        do d[n++] = char(v % 10), v /= 10; while (v && n < 4);
        for (; n > 0; x += 4) { const uint32_t bits = kD[int(d[--n])]; for (int k = 0; k < 15; k++) if (bits >> (14 - k) & 1u) c.pixel(x + k % 3, y + k / 3, g); }
    }
    void pass_sign(enaga::Canvas &c, int x, int y, int kind, uint8_t g) {   // 12 by 4: how the place ends
        if (kind == chain::kNet) { c.rect(x, y + 1, 11, 2, g), c.rect(x + 11, y, 1, 4, g); return; }
        if (kind == chain::kTail) { c.rect(x, y + 1, 7, 2, g); for (int k = 8; k < 12; k += 2) c.pixel(x + k, y + 2, g); return; }
        if (kind == chain::kFilter) { for (int k = 0; k < 12; k++) c.rect(x + k, y + k / 3, 1, 4 - k / 3, g); return; }
        if (kind == chain::kDub) { for (int k = 0; k < 12; k += 3) c.rect(x + k, y, 2, 4 - k / 4, g); return; }
        for (int k = 0; k < 12; k++) c.pixel(x + k, y + k / 3, g), c.pixel(x + k, y + 3 - k / 3, g);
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
        songs_page_ = kSongTabs[(at + 3 + by) % 3];
        if (songs_page_ == 2) chain_page();
        else if (songs_page_ == 0 && song_cursor_ >= kSlots) song_cursor_ = slot() < kSlots ? slot() : list_was_;   // (it was in a song's 16)
        else chain_stop_hearing();
    }
    void knob_line(enaga::Canvas &c, int y, int k, const char *name, const char *value, bool lit = false) {
        const char letter[2] = {char('A' + k), 0};
        if (lit) c.rect(0, y - 1, 128, 9, 4);
        c.rect(0, y - 1, 9, 9, 15), c.text(2, y, letter, 0);
        say(c, 13, y, name, lit ? 15 : 11), say_right(c, 126, y, value, 15);
    }
    // "5 124 BPM", or its name, "DEPART 124" (the tempo once known; its place says its number).
    void morceau_text(char *out, int which) const {
        if (const char *own = song_name(which)) {
            int n = 0;
            for (; own[n]; n++) out[n] = own[n];
            out[n] = 0;
            if (tempos_[which] >= kTempoMin) out[n++] = ' ', label(out + n, "", tempos_[which], false);
            return;
        }
        label(out, "", slot_number(which), false);
        int n = 0;
        while (out[n]) n++;
        if (tempos_[which] < kTempoMin) return;
        out[n++] = ' ';
        label(out + n, "", tempos_[which], false);
        while (out[n]) n++;
        copy_bytes(out + n, " BPM", 5);
    }
    static const char *morceau_word() { return english() ? "SONG" : "MORCEAU"; }
    void draw_places(enaga::Canvas &c, int top, bool one_row) {
        const int first = one_row ? chain_at_ / 8 * 8 : chain_at_ / chain::kPage * chain::kPage;
        for (int k = 0; k < (one_row ? 8 : 16); k++) {
            const int at = first + k, x = (k % 8) * 16, y = top + (k / 8) * 25;
            const chain::Place &p = chain_.places[at];
            const bool here = at == chain_at_, plays = chain_on_ && at == chain_place_, next = chain_on_ && at == (chain_jump_ >= 0 ? chain_jump_ : -2);
            if (here) c.rect(x, y - 1, 16, 25, 15), c.rect(x + 1, y, 14, 23, 0);
            if (!p.slot) {
                c.rect(x + 7, y + 8, 2, 2, here ? 15 : 5);
                if (chain_.loop && at > 0 && chain_.places[at - 1].slot && chain_.next(at - 1, false) < 0)   // the end: round again
                    c.rect(x + 4, y + 4, 8, 1, 9), c.rect(x + 4, y + 13, 8, 1, 9), c.rect(x + 11, y + 4, 1, 10, 9), c.rect(x + 2, y + 13, 4, 1, 9), c.rect(x + 3, y + 12, 1, 3, 9);
                continue;
            }
            const bool lit = plays || (next && (now_ / 250) % 2 == 0);
            c.rect(x + 2, y + 1, 12, 16, lit || (here && !chain_on_) ? 15 : 8);
            char n[16];
            label(n, "", place_number(p), false);
            c.text(x + (place_number(p) < 10 ? 6 : 2), y + 2, n, 0);
            const int times = p.times;                 // how many times: a mark each up to 4, else the number
            if (times <= 4) for (int t = 0; t < times; t++) c.rect(x + 3 + t * 3, y + 11, 2, 3, 0);
            else c.pixel(x + 3, y + 11, 0), c.pixel(x + 5, y + 11, 0), c.pixel(x + 4, y + 12, 0), c.pixel(x + 3, y + 13, 0), c.pixel(x + 5, y + 13, 0), tiny_digits(c, x + 7, y + 10, times, 0);
            if (plays) {
                const chain::Playing &now = decks_.playing();
                const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
                c.rect(x + 2, y + 15, 12, 2, 4);
                if (now.ticks) c.rect(x + 2, y + 15, int(uint64_t(in > now.ticks ? now.ticks : in) * 12 / now.ticks), 2, 0);
            }
            pass_sign(c, x + 2, y + 18, p.pass, here ? 15 : 9);
            if (p.mutes || p.blocks) c.pixel(x + 13, y + 1, 0), c.pixel(x + 12, y + 1, 0), c.pixel(x + 13, y + 2, 0);   // (some of it is cut here: a corner off)
            if (chain_.any_auto(at)) c.rect(x + 2, y + 23, 12, 1, 6);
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
        if (chain_view_ == kChainAutos) { draw_song_autos(c, top); return; }
        if (chain_step_ >= 0 && place().slot && (chain_step_used_ || now_ - chain_step_since_ >= kLongMs)) { draw_place(c, top); return; }
        if (choosing_song()) { draw_song_choice(c, top); return; }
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
            int ms = 0;                                // how long it all is, once every morceau has been opened
            for (const chain::Place &p : chain_.places) {
                if (!p.slot) continue;
                const int which = slot_of(p);
                if (!rounds_[which] || tempos_[which] < kTempoMin) { ms = -1; break; }
                ms += int(rounds_[which]) * p.times * 240000 / tempos_[which];
            }
            if (ms > 0) {
                const int s = ms / 1000 % 60;
                label(text, "", ms / 60000, false);
                w = text_length(text);
                text[w++] = ':', text[w++] = char('0' + s / 10), text[w++] = char('0' + s % 10), text[w] = 0;
                say_right(c, 126, top + 1, text, 9);
            }
        }
        const chain::Place &p = place();
        const bool choosing = chain_knob_ == 0 && p.slot && chain_turned_ && now_ - chain_turned_ < 1800 && chain_step_ < 0;
        draw_places(c, 27, choosing);
        const bool told = now_ < show_until_;
        if (choosing) { draw_folder(c); draw_song_tabs(c); return; }
        if (chain_on_ && !(chain_turned_ && now_ - chain_turned_ < 3000) && chain_step_ < 0) {   // playing: where it is, what comes
            const chain::Playing &now = decks_.playing();
            const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
            const chain::Place &h = chain_.places[chain_place_ < 0 ? 0 : chain_place_];
            char text[24];
            say(c, 2, 80, "JOUE", 9);
            morceau_text(text, slot_of(h) < 0 ? 0 : slot_of(h));
            say(c, 50, 80, text, 15);
            const uint32_t round = h.times ? chain_ticks(groove_, chain_place_) / h.times : 1;
            c.rect(2, 90, 124, 3, 4);
            if (now.ticks) c.rect(2, 90, int(uint64_t(in > now.ticks ? now.ticks : in) * 124 / now.ticks), 3, 15);
            for (uint32_t t = round; round && t < now.ticks; t += round) c.rect(2 + int(uint64_t(t) * 124 / now.ticks), 89, 1, 5, 15);
            const int next = chain_jump_ >= 0 ? chain_jump_ : chain_.next(chain_place_, chain_.loop);
            say(c, 2, 98, "ENSUITE", 9);
            if (next >= 0 && chain_.places[next].slot) {
                morceau_text(text, slot_of(chain_.places[next]));
                say(c, 50, 98, text, 15);
            } else say(c, 50, 98, "FIN", 15);
            say(c, 2, 109, told ? shown_ : "STEP:SAUTE OK:ENTRE", told ? 15 : 9);
            draw_song_tabs(c);
            return;
        }
        if (p.slot) {
            char text[24];
            morceau_text(text, slot_of(p));
            knob_line(c, 80, 0, morceau_word(), text);
            label(text, "", p.times, false);
            knob_line(c, 90, 1, "FOIS", text);
            knob_line(c, 100, 2, "PASSAGE", kPassNames[p.pass]);
            if (told) c.rect(0, 108, 128, 11, 0), say(c, 2, 110, shown_, 15);
            else knob_line(c, 110, 3, "LONGUEUR", kLengthNames[p.length]);
        } else {
            knob_line(c, 80, 0, morceau_word(), "-");
            if (!chain_.empty()) knob_line(c, 90, 1, "FIN", chain_.loop ? "EN BOUCLE" : "STOP");
            say(c, 2, told ? 110 : 102, told ? shown_ : "A: QUEL MORCEAU", told ? 15 : 9);
            if (!told) say(c, 2, 111, clip_morceau_ && clip_song_ >= 0 ? "FUNC+BAS: LE COLLER" : "OK: EN FAIRE UN", 9);
        }
        draw_song_tabs(c);
    }
    // While MORCEAU turns: the folder it is taken from.
    void draw_folder(enaga::Canvas &c) {
        const int which = slot_of(place());
        char text[24];
        morceau_text(text, which);
        knob_line(c, 55, 0, morceau_word(), text, true);
        say(c, 2, 67, "SES 16 MORCEAUX", 9);
        for (int k = 0; k < kBankSlots; k++) {
            const int i = chain_first() + k, x = (k % 8) * 16, y = 78 + (k / 8) * 13;
            const bool there = has_song_[i] || i == slot(), here = i == which;
            c.rect(x + 1, y, 14, 11, here ? 15 : there ? 8 : 2);
            label(text, "", k + 1, false);
            c.text(x + (k < 9 ? 5 : 2), y + 2, text, there ? 0 : 6);
        }
        say_pressed(c, 2, 108, "A*OUVRE CETTE LISTE", 9, 9);
    }
    // VALUE turned: the 16 songs, as the list of morceaux; a STEP picks one.
    void draw_song_choice(enaga::Canvas &c, int top) {
        say(c, 2, top + 1, "QUELLE SONG ?", 15);
        for (int i = 0; i < kChains; i++) {
            const int x = i / 8 * 64, y = 31 + i % 8 * 10;
            const bool here = i == chain_song_, kept = chain_kept_[i] || (here && !chain_.empty());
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
        label(text, morceau_word(), place_number(place()), false);
        say_right(c, 126, top + 1, text, 9);
        say(c, 2, 30, "PISTES ICI", 11);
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
        say(c, 2, 73, "BLOCS ICI", 11);
        for (int b = 0; b < Groove::kBlocks; b++) {
            const bool on = !(place().blocks >> b & 1u);
            c.rect(2 + b * 31, 84, 29, 14, on ? 15 : 3);
            const char n[2] = {char('1' + b), 0};
            c.text(14 + b * 31, 87, n, on ? 0 : 7);
        }
        say(c, 2, 105, "TRK: COUPE UNE PISTE", 9), say(c, 2, 115, "PAD 1-4: LES BLOCS", 9);
    }
    Band chain_band() const {                          // the help on top (band())
        if (chain_clr_on()) return {chain_view_ == kChainAutos ? "BOUTON:OTE SON $" : "STEP:SES REGLAGES", chain_view_ == kChainAutos ? "TENU:LES 4 ICI" : chain_view_ == kChainPass ? "TENU:PASSAGE DEFAUT" : "TENU:VIDE LA SONG"};
        if (chain_view_ == kChainPass && chain_.places[chain_at_].slot) return {"PLAY:ECOUTE TRK:COUPE", "{}:FIN/DEBUT ^_:AUTRE"};
        if (chain_view_ == kChainAutos) return lane_track_ >= 0 ? Band{"REC PUIS A-D", "TRK:TOUTE LA SONG"} : Band{"REC PUIS A-D", "TRK:SA PISTE F7:SORT"};
        if (chain_step_ >= 0 && chain_.places[chain_at_].slot) return {"TRK:COUPE UNE PISTE", "PAD 1-4:LES BLOCS"};
        if (chain_on_) return {"STEP:SAUTE F7:AUTO", "TRK:JOUE SES REGLAGES"};
        if (choosing_song()) return {"STEP:OUVRE CETTE SONG", "VALUE*SON NOM"};
        return {"STEP:PLACE A:MORCEAU", "A*SES 16  C*PASSAGE"};
    }
    void show_place_name(char *out) const { label(out, "PLACE", chain_at_ + 1, false); }
    // The passage: the last bar of this one, the first of the next, side by side; what is cut of each; what it does under them.
    void draw_passage(enaga::Canvas &c, int top) {
        const int a = chain_heard_ && chain_first_ >= 0 ? chain_first_ : chain_at_, b = chain_.next(a, true);
        const chain::Place &p = chain_.places[a];
        char text[24];
        say(c, 2, top + 1, "PASSAGE", 15);
        if (b >= 0) {
            label(text, "", place_number(p), false);
            int n = text_length(text);
            const char *const to = tr("VERS");
            text[n++] = ' ';
            for (int i = 0; to[i] && n < 12; i++) text[n++] = to[i];
            text[n++] = ' ';
            label(text + n, "", place_number(chain_.places[b]), false);
            say_right(c, 126, top + 1, text, 9);
        }
        for (int side = 0; side < 2; side++) {
            const int x = side * 65, which = side ? (b < 0 ? -1 : slot_of(chain_.places[b])) : slot_of(p);
            const bool on = side == chain_side_;
            c.rect(x, 25, 63, 9, on ? 15 : 4);
            say(c, x + 2, 26, side ? "DEBUT" : "FIN", on ? 0 : 13);
            if (which >= 0 && tempos_[which] >= kTempoMin) label(text, "", tempos_[which], false), say_right(c, x + 61, 26, text, on ? 0 : 13);
            if (which < 0) continue;
            const Groove *const g = slot() == which ? &groove_ : other_has(which) ? &decks_.groove[other()] : nullptr;
            const uint8_t cut = side ? p.cut_in : p.cut_out, gone = chain_.places[side ? b : a].mutes;
            const int over = p.length == 0 ? 8 : 16, from = side ? 74 : 4;   // (how much of the bar the passage takes)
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
        label(text, "", p.vol_out, false), knob_line(c, 82, 0, kPassKnobs[0], text);
        label(text, "", p.vol_in, false), knob_line(c, 91, 1, kPassKnobs[1], text);
        knob_line(c, 100, 2, kPassKnobs[2], kPassNames[p.pass]);
        pass_sign(c, 62, 102, p.pass, 9);
        knob_line(c, 109, 3, kPassKnobs[3], kLengthNames[p.length]);
        if (now_ < show_until_) say(c, 2, 120, shown_, 15);
        else say(c, 2, 120, chain_heard_ ? "STOP" : "PLAY:ECOUTE", 15), say(c, 74, 120, "TRK:COUPE", 9);
    }
    // F7: the song's automations, from its first place to its last.
    void draw_song_autos(enaga::Canvas &c, int top) {
        const int shown_at = chain_on_ ? chain_place_ : chain_at_;
        if (lane_track_ >= 0) say(c, 2, top + 1, kTrackNames[lane_track_], 15); else say(c, 2, top + 1, "AUTO SONG", 15);
        say_right(c, 126, top + 1, recording_ ? "REC" : "REC + A-D", recording_ ? 15 : 9);
        int last = 0;
        for (int k = 0; k < chain::kPlaces; k++) if (chain_.places[k].slot) last = k;
        const int all = last + 1 < 4 ? 4 : last + 1, first = all <= 16 ? 0 : within(chain_at_ - 7, 0, all - 16), shown = all <= 16 ? all : 16;
        for (int l = 0; l < chain::kLanes; l++) {
            const int y = 25 + l * 23;
            const bool lit = l == chain_knob_;
            const char n[2] = {char('A' + l), 0};
            c.rect(0, y, 9, 9, 15), c.text(2, y + 1, n, 0);
            if (lane_track_ >= 0) { draw_track_lane(c, l, y, first, shown, shown_at, lit); continue; }
            say(c, 13, y + 1, kLaneNames[l], lit ? 15 : 9);
            if (chain_.places[chain_at_].slot) {
                char text[16];
                label(text, "", lane_now(l, chain_on_ ? chain_place_ : chain_at_), l == chain::kFilterLane || l == chain::kTempo);
                say_right(c, 126, y + 1, text, lit ? 15 : 9);
            }
            c.rect(0, y + 10, 128, 11, 2);
            const int low = chain::kLaneMin[l], wide = chain::kLaneMax[l] - low;
            for (int k = 0; k < shown; k++) {
                const int at = first + k, from = k * 128 / shown, to = (k + 1) * 128 / shown;
                if (!chain_.places[at].slot) continue;
                if (at == chain_at_ && !chain_on_) c.rect(from, y + 10, to - from - 1, 11, 4);
                const int held = l == chain::kVolume || l == chain::kTempo ? chain_.held(l, at) : chain::kLaneRest[l];
                for (int x = from; x < to - 1; x++) {
                    bool none;
                    const float v = chain::lane_at(chain_.autos[l][at], float(x - from) / float(to - from), held, l != chain::kDubLane, &none);
                    const int h = 1 + int((v - float(low)) * 9.0f / float(wide) + 0.5f);
                    c.rect(x, y + 21 - h, 1, h, none ? 5 : lit ? 13 : 9);
                }
                if (chain_on_ && at == chain_place_) {
                    const chain::Playing &now = decks_.playing();
                    const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
                    if (now.ticks && in < now.ticks) c.rect(from + int(uint64_t(in) * uint32_t(to - from - 1) / now.ticks), y + 10, 1, 11, 15);
                }
            }
        }
        const bool told = now_ < show_until_;
        say(c, 2, 119, told ? shown_ : "CLR: OTE LA COURBE", told ? 15 : 9);
    }
    // One of a track's four over the places drawn: what the knob moves where the song is, its value there; each place's own line, high to low
    // as the knob goes; nothing where the song leaves the morceau's setting as it is.
    void draw_track_lane(enaga::Canvas &c, int k, int y, int first, int shown, int at, bool lit) {
        const int l = lane_track_ * chain::kKnobs + k;
        const chain::Tracks &all = chain_.tracks;
        const bool line = all.used[at] >> l & 1u, open = open_at(at);
        const int t = line ? int(all.aim[l][at].target) : open ? knob_of(lane_track_, k) : -1;
        if (chain_.places[at].slot && t >= 0) {
            say(c, 13, y + 1, as_track(lane_track_, [&] { return target_name(t); }), lit ? 15 : 9);
            char text[16];
            if (open) {
                int v = as_track(lane_track_, [&] { return target_value(t); });
                bool none = true;                      // (stopped: what the song's line starts from there)
                const float from = line && !chain_on_ ? chain::lane_at(all.points[l][at], 0.0f, 0, false, &none) : 0.0f;
                if (!none) v = aim_turned(all.aim[l][at], int(from));
                label(text, "", v, as_track(lane_track_, [&] { return target_signed(t); }));
                say_right(c, 126, y + 1, text, lit ? 15 : 9);
            }
        } else say(c, 13, y + 1, "-", 5);
        c.rect(0, y + 10, 128, 11, 2);
        for (int i = 0; i < shown; i++) {
            const int p = first + i, from = i * 128 / shown, to = (i + 1) * 128 / shown;
            if (!chain_.places[p].slot) continue;
            if (p == chain_at_ && !chain_on_) c.rect(from, y + 10, to - from - 1, 11, 4);
            if (all.used[p] >> l & 1u) {
                const chain::Aim &a = all.aim[l][p];
                const int wide = a.high > a.low ? a.high - a.low : 1;
                for (int x = from; x < to - 1; x++) {
                    bool none;
                    const float v = chain::lane_at(all.points[l][p], float(x - from) / float(to - from), 0, !(a.how & chain::Aim::kStairs), &none);
                    if (none) continue;
                    const int h = 1 + within(int(float(aim_turned(a, int(v < 0.0f ? v - 0.5f : v + 0.5f)) - a.low) * 9.0f / float(wide) + 0.5f), 0, 9);
                    c.rect(x, y + 21 - h, 1, h, lit ? 13 : 9);
                }
            } else c.rect(from, y + 15, to - from - 1, 1, 5);
            if (chain_on_ && p == chain_place_) {
                const chain::Playing &now = decks_.playing();
                const uint32_t in = place_in(now, decks_.own(song_clock_.state().position));
                if (now.ticks && in < now.ticks) c.rect(from + int(uint64_t(in) * uint32_t(to - from - 1) / now.ticks), y + 10, 1, 11, 15);
            }
        }
    }
