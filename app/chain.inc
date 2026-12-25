    // ---- Mode song (chain.hpp, decks.hpp): F4's middle page. Its places on the STEPs, A-D what the one chosen does; the passage from it
    // to the next (C or D pushed), heard over and over (PLAY) while it is set; its automations (F7). OK goes down into the morceau, F4 back up.
    static constexpr uint32_t kBarTicks = uint32_t(enaga::clock::sixteenth_ticks) * kSteps;
    enum ChainView : int { kChainGrid, kChainPass, kChainAutos, kChainFolder };   // (the last: its 16 morceaux, F4's list)
    int chain_song_ = -1;                              // 0 to 15; its 16 morceaux: slots chain_first() on (simon: apart from the 64)
    int chain_view_ = kChainGrid, chain_at_ = 0;       // the place chosen
    int chain_side_ = 0;                               // the passage: 0 the end of this one, 1 the start of the next
    int chain_knob_ = 0;                               // turned last (CLR)
    uint32_t chain_turned_ = 0, chain_changed_ = 0;    // when (the folder shown while MORCEAU turns); when it last changed (its file)
    bool chain_tracks_kept_ = false;                   // (its AUTOS.BIN is on the card)
    bool chain_unsaved_ = false, chain_can_undo_ = false, chain_can_redo_ = false;
    bool chain_on_ = false, chain_heard_ = false;      // it plays; only a passage, over and over
    int chain_place_ = -1, chain_next_ = -1, chain_jump_ = -1, chain_first_ = -1;   // on air; ready in the other groove; asked by its STEP; the passage's first
    bool chain_held_ = false, chain_enter_ = false;    // it goes round, being edited; to go down into the one asked, once it plays
    uint32_t chain_armed_ = 0;
    int in_place_ = -1;                                // the place whose morceau is open (OK), or -1
    bool deck_ok_[2] = {};                             // the groove not open holds desk_[..]->slot as it is now
    int chain_step_ = -1;                              // a STEP held: its place; -1 none
    bool chain_step_used_ = false;
    uint32_t chain_step_since_ = 0, chain_rest_at_ = 0;
    uint32_t songs_until_ = 0;                         // VALUE turned: the 16 songs shown until then, a STEP picks one
    uint8_t tempos_[kAllSlots] = {};       // each morceau's tempo, once seen (0 not yet; 1: none to read)
    uint8_t rounds_[kAllSlots] = {};       // and the bars its blocks make, once opened
    int8_t rec_point_[chain::kLanes] = {-1, -1, -1, -1};   // REC: the point each lane wrote last

    bool on_chain() const { return mode_ == kSongs && songs_page_ == 2 && chain_view_ != kChainFolder; }
    bool in_folder() const { return mode_ == kSongs && songs_page_ == 2 && chain_view_ == kChainFolder; }
    bool on_list() const { return mode_ == kSongs && (songs_page_ == 0 || in_folder()); }   // F4's 64, or a song's 16: the same list, the same gestures
    bool choosing_song() const { return songs_until_ && int32_t(songs_until_ - now_) > 0; }
    int chain_first() const { return kChainFirst + (chain_song_ < 0 || chain_song_ >= kChains ? 0 : chain_song_) * kBankSlots; }
    bool in_chain() const { return in_place_ >= 0; }
    chain::Place &place() { return chain_.places[chain_at_]; }
    int slot_of(const chain::Place &p) const { return p.slot > chain::kOwn ? chain_first() + p.slot - chain::kOwn - 1 : int(p.slot) - 1; }
    static int place_number(const chain::Place &p) { return p.slot > chain::kOwn ? p.slot - chain::kOwn : p.slot; }
    uint8_t own_place(int which) const { return uint8_t(chain::kOwn + 1 + which - chain_first()); }   // one of its 16, as a place says it
    bool own(int which) const { return which >= chain_first() && which < chain_first() + kBankSlots; }
    int own_free() const {                             // the first of its 16 with nothing; -1: full
        for (int i = chain_first(); i < chain_first() + kBankSlots; i++) if (!has_song_[i] && i != slot() && i != bring_to_ && !(copy_state_ != kNoCopy && i == copy_to_)) return i;
        return -1;
    }
    void look_folder() {                               // which of its 16 are on the card
        if (chain_song_ < 0 || chain_song_ >= kChains) return;
        for (int i = chain_first(); i < chain_first() + kBankSlots; i++) has_song_[i] = slot_has_song(i, kSongFile), render_pending();
        read_chain_names();
        for (int i = chain_first(); i < chain_first() + kBankSlots; i++) if (!song_here(i)) title_[i][0] = 0;   // (gone from the card: no name to the next one there)
    }

    void chain_open(int which) {                       // song 1 to 16, from the card
        chain_store();
        chain_song_ = which;
        bool old = false;
        if (!load_chain(which, &chain_, chain::Chain::bytes())) {
            chain_.clear();
            // The first version's four (A to D): taken over once, its file left as it is; its morceaux are copied in (bring_old).
            old = which < 4 && load_old_chain(which, &chain_, chain::Chain::bytes());
        }
        if (chain_.magic != chain::Chain::kMagic) chain_.clear();
        chain_tracks_kept_ = load_chain_tracks(which, &chain_.tracks, sizeof chain_.tracks) && (chain_.tracks.magic == chain::Tracks::kMagic || chain_.tracks.magic == chain::Tracks::kBefore);
        if (!chain_tracks_kept_) chain_.clear_tracks();
        else if (chain_.tracks.magic == chain::Tracks::kBefore) {
            chain_.tracks.magic = chain::Tracks::kMagic;
            for (int l = 0; l < chain::kTrackLanes; l++)
                for (int p = 0; p < chain::kPlaces; p++)
                    if (chain_.tracks.aim[l][p].kind == Groove::kKnobStrip)
                        for (int8_t &v : chain_.tracks.points[l][p]) v = int8_t(Groove::new_strip(l / chain::kKnobs, chain_.tracks.aim[l][p].what, v));
        }
        lane_track_ = -1, dropped_lane_ = -1;
        chain_.mend();
        if (old && !chain_.empty()) chain_edited();
        look_folder();
        bring_no_ = false;
        chain_can_undo_ = chain_can_redo_ = false, chain_view_ = kChainGrid;
        chain_at_ = 0, chain_next_ = chain_jump_ = -1;
    }
    void chain_page() {                                // the page shown
        read_chain_names();
        const int its = slot() >= kChainFirst ? (slot() - kChainFirst) / kBankSlots : -1;   // (the song whose morceau is open)
        if (!chain_on_ && its >= 0 && its != chain_song_) chain_open(its);
        else if (chain_song_ < 0) chain_open(chain_last_);
        else look_folder();
        songs_until_ = 0;
        if (in_place_ >= 0) chain_at_ = in_place_;
        chain_step_ = -1;
        chain_view_ = kChainGrid;
    }
    void folder_open() {                               // A pushed: its 16 morceaux, in the list
        chain_stop_hearing();
        chain_view_ = kChainFolder, chain_turned_ = 0, chain_step_ = -1;
        if (song_cursor_ < kSlots) list_was_ = song_cursor_;
        const int which = slot_of(place());
        song_cursor_ = own(which) ? which : own(slot()) ? slot() : chain_first();
        paste_ask_ = false;
    }
    int list_was_ = 0;                                 // the arrows' place among the 64
    void folder_close() {
        chain_view_ = kChainGrid;
        paste_ask_ = false, write_to_ = kWriteNone;
    }
    void song_pick(int which) {                        // another song: nothing of this one stays
        if (chain_on_ || ready_on_) { show_text("STOP D'ABORD"); return; }
        if (which != chain_song_) {
            if (bring_to_ >= 0 && copy_busy()) return;
            const bool open = in_place_ >= 0;
            chain_leave();
            if (open) chain_rest();
            chain_open(which);
            chain_last_ = which;
            keep_small(kSmallSongs);
        }
        songs_until_ = now_ + 3000;
        if (songs_until_ == 0) songs_until_ = 1;
    }

    // ---- a morceau brought into the song from elsewhere: copied into the first free one of its 16 (the one it comes from is not
    // touched), and put at a place once it is there ----
    int bring_from_ = -1, bring_to_ = -1, bring_at_ = -1;
    bool bring_no_ = false;                            // (it could not be: not tried again until the song is opened again)
    bool bring(int from, int at) {                     // at -1: at every place that plays it
        const int to = own_free();
        if (to < 0) { show_text("SONG PLEINE: 16"); return false; }
        if (!ask_copy(from, to, kPasteAll)) return false;
        bring_from_ = from, bring_to_ = to, bring_at_ = at;
        return true;
    }
    void watch_bring() {
        if (bring_to_ < 0 || copy_state_ != kNoCopy) return;
        const int from = bring_from_, to = bring_to_, at = bring_at_;
        bring_to_ = -1;
        if (!has_song_[to] || !own(to)) { bring_no_ = true; return; }
        if (at >= 0) chain_edit(); else chain_edited();
        if (at >= 0) chain_.places[at].slot = own_place(to), chain_.places[at].times = chain_.places[at].times ? chain_.places[at].times : 1;
        else for (chain::Place &p : chain_.places) if (p.slot && slot_of(p) == from) p.slot = own_place(to);
        chain_next_ = -1;
    }
    void bring_old() {                                 // a song of the first version, on the screen, stopped: its morceaux one after the other
        if (bring_no_ || bring_to_ >= 0 || copy_state_ != kNoCopy || ready_on_ || go_slot_ >= 0 || in_place_ >= 0 || !on_chain() || simple()) return;
        for (const chain::Place &p : chain_.places) {
            if (!p.slot || p.slot > kSlots || !(has_song_[p.slot - 1] || p.slot - 1 == slot())) continue;
            if (!bring(p.slot - 1, -1)) bring_no_ = true;
            return;
        }
    }
    void chain_edit() { chain_was_ = chain_, chain_can_undo_ = true, chain_can_redo_ = false; chain_edited(); }   // (before a change that FUNC + CLR takes back)
    void chain_edited() { chain_unsaved_ = true, chain_changed_ = now_; }
    void chain_there_now() { if (chain_song_ >= 0 && chain_song_ < kChains) chain_kept_[chain_song_] = true; }
    void chain_store() {                               // onto the card (the music stopped)
        if (!chain_unsaved_ || chain_song_ < 0) return;
        if ((chain_tracks_kept_ || chain_.tracks.any()) && !simple()) {   // (its tracks' automations: 64 KB, only once there are any)
            if (!kept(save_chain_tracks(chain_song_, &chain_.tracks, sizeof chain_.tracks))) { chain_changed_ = now_; return; }
            chain_tracks_kept_ = true;
        }
        if (kept(save_chain(chain_song_, &chain_, chain::Chain::bytes()))) chain_unsaved_ = false, chain_there_now();
        else chain_changed_ = now_;
    }

    // ---- what is in the two grooves and on the shelf ----
    int other() const { return 1 - deck_at(); }
    bool other_has(int which) const { return desk_[other()] && deck_ok_[other()] && desk_[other()]->slot == which; }
    // The open morceau as it is now onto the shelf (its files on the card at STOP): before its groove takes another, or on the way back up.
    void stow() {
        if (!shelved(slot())) return;
        shelf_holds(true);
        wrote_ = false;
        keep_song();
        for (int i = 0; i < keeper_.waiting(); i++) {
            const SoundKeeper::Entry &e = keeper_.waiting(i);
            wrote_ = true;
            if (e.count == 0) forget_wav(e.name);
            else save_wav(e.name, e.frames, e.count, file_);
            render_pending();
        }
        keeper_.forget();
        shelf_holds(false);
        if (wrote_ && other_has(slot())) deck_ok_[other()] = false, chain_next_ = -1;
    }
    void morceau_seen() {                              // (the open one's)
        tempos_[slot()] = uint8_t(tempo_);
        rounds_[slot()] = uint8_t(groove_.round_bars());
    }
    uint32_t chain_ticks(const Groove &g, int at) const { return uint32_t(g.round_bars()) * kBarTicks * chain_.places[at].times; }
    chain::Playing playing_of(const Groove &g, int at, int prev) const {
        chain::Playing p;
        p.chain = &chain_, p.place = at, p.prev = prev, p.bar = kBarTicks;
        p.ticks = chain_ticks(g, at);
        p.volume = chain_.held(chain::kVolume, at), p.tempo = chain_.held(chain::kTempo, at);
        return p;
    }
    void place_layers() {                              // stopped in a place: what it cuts
        chain::Over o;
        if (in_place_ >= 0) o.mutes = chain_.places[in_place_].mutes;
        groove_.set_over(o);
        groove_.set_place_blocks(in_place_ >= 0 ? chain_.places[in_place_].blocks : 0);
    }

    // ---- making ready: the songs it needs in RAM, the first one open, the next in the other groove; a little a pass ----
    enum ChainThen : int { kThenNothing, kThenSong, kThenPassage };
    bool ready_on_ = false;
    int ready_then_ = kThenNothing, ready_a_ = -1, ready_b_ = -1, ready_part_ = 0, ready_file_ = 0, ready_place_ = 0;
    void make_ready(int a, int b, int then) { ready_on_ = true, ready_a_ = a, ready_b_ = b, ready_then_ = then, ready_part_ = 0, ready_file_ = ready_place_ = 0; }
    void ready_no(const char *why) { ready_on_ = false; show_text(why); }
    bool shelve_some(int which) {                      // one more file of it; true: all there
        if (shelved(which)) return true;
        constexpr int files = int(sizeof kSongFiles / sizeof kSongFiles[0]), all = files + Shapes::kSounds;
        if (ready_file_ == 0) unshelve(which);
        const char *const name = ready_file_ < files ? kSongFiles[ready_file_] : Shapes::file(ready_file_ - files);
        if (!shelve_file(which, name)) { unshelve(which); ready_file_ = 0; ready_no("MEMOIRE PLEINE"); return false; }
        if (++ready_file_ < all) return false;
        ready_file_ = 0;
        shelve_done(which);
        return true;
    }
    void ready_step() {
        if (song_clock_.running()) { ready_on_ = false; return; }
        switch (ready_part_) {
        case 0:                                        // what is open goes to the card first
            save_failed_ = false;
            keep_song();
            keeper_.retry();
            ready_part_ = 1;
            break;
        case 1:
            if (keeper_.failed() || save_failed_) { ready_no("PAS SAUVE: ENCORE"); break; }
            if (keeper_.pending() || shelf_waits() || stems_.loading() || copy_state_ != kNoCopy) break;
            ready_part_ = 2;
            break;
        case 2:
            if (!two_decks()) { ready_no("MEMOIRE PLEINE"); break; }
            ready_part_ = 3;
            break;
        case 3: {                                      // a file a pass
            const int all = ready_then_ == kThenSong ? chain::kPlaces : 2;
            while (ready_place_ < all) {
                const int at = ready_then_ == kThenSong ? ready_place_ : ready_place_ == 0 ? ready_a_ : ready_b_;
                const int which = at < 0 ? -1 : slot_of(chain_.places[at]);
                if (which < 0 || shelved(which)) { ready_place_++; continue; }
                shelve_some(which);
                if (ready_then_ != kThenNothing) show_value("CHARGE %", 100 * ready_place_ / (chain_.count() > ready_place_ ? chain_.count() + 1 : ready_place_ + 1), false);
                return;
            }
            uint8_t *volatile spare = new (std::nothrow) uint8_t[2u << 20];   // (some memory left for the rest; volatile: clang leaves the try out, and says there is none)
            if (!spare) { clear_shelf(); ready_no("MEMOIRE PLEINE"); break; }
            delete[] spare;
            ready_part_ = 4;
            break;
        }
        case 4: {                                      // the first one open
            const int which = slot_of(chain_.places[ready_a_]);
            if (slot() != which) {
                // (always in the other groove, never over the one that may still ring: a quick STOP, PLAY on another place)
                if (decks_.leaving()) return;          // (its tail first)
                if (!other_has(which) && !fill_next(which)) { ready_no("MEMOIRE PLEINE"); break; }
                chain::Playing none;
                decks_.begin_with(none, 0);
                turn_to_other();
                groove_.reset_playhead();
            }
            morceau_seen();
            ready_part_ = 5;
            break;
        }
        case 5: {                                      // the next one in the other
            const int which = ready_b_ < 0 ? -1 : slot_of(chain_.places[ready_b_]);
            if (which >= 0 && !other_has(which) && !fill_next(which)) { if (!decks_.leaving()) ready_no("MEMOIRE PLEINE"); break; }
            ready_on_ = false;
            if (ready_then_ == kThenSong) chain_go(ready_a_, false);
            else if (ready_then_ == kThenPassage) chain_go(ready_a_, true);
            break;
        }
        default: ready_on_ = false; break;
        }
    }
    void turn_to_other() {                             // stopped: the other groove is the open one (nothing sounds)
        const int to = other();
        set_down(*desk_[deck_at()]);
        deck_ok_[deck_at()] = true;
        decks_.put_on_air(to);
#ifdef __EMSCRIPTEN__
        // In a web page audio() has no interrupt of its own, and ms() stands still here: its blocks are run by hand (silent).
        for (int k = 0; k < 256 && decks_.on_air() != to; k++) {
            const float in[2 * kHalfFrames] = {};
            float out[2 * kHalfFrames];
            audio(in, out, kHalfFrames);
            render_pending(), decks_.rinse_some();
        }
#else
        for (const uint32_t from = enaga::ms(); decks_.on_air() != to && enaga::ms() - from < 200;) render_pending(), decks_.rinse_some();
#endif
        take_up(to);
        enaga::clock::set_tempo(clock_tempo());
        forget_history();
    }

    // ---- playing ----
    uint32_t over_ticks(const chain::Place &p) const { return chain::half_bars(p.length) * kBarTicks / 2; }
    uint32_t passage_from(int at) const {              // the passage heard: a bar, then what of it changes, to the end
        const uint32_t all = chain_ticks(at == chain_place_ || slot_of(chain_.places[at]) == slot() ? groove_ : decks_.groove[other()], at);
        const uint32_t heard = (over_ticks(chain_.places[at]) + 2 * kBarTicks - 1) / kBarTicks * kBarTicks;
        return heard < all ? all - heard : 0;
    }
    void chain_play() {                                // PLAY on that page
        if (ready_on_) return;
        if (export_state_ != 0) { show_text("EXPORT EN COURS"); return; }
        const bool passage = chain_view_ == kChainPass;
        if (song_clock_.running()) {
            if (chain_on_ && !passage && !chain_heard_) return;
            song_clock_.stop();
            chain_ended();
        }
        int a = place().slot ? chain_at_ : chain_.next(chain_at_, false);
        if (a < 0) a = chain_.next(-1, false);
        if (a < 0) { show_text("RIEN DANS LA SONG"); return; }
        chain_at_ = a;
        const int b = passage ? chain_.next(a, true) : chain_.next(a, chain_.loop);
        if (passage && b == a) { show_text("PAS DE SUIVANT"); return; }
        make_ready(a, b, passage ? kThenPassage : kThenSong);
    }
    void chain_go(int a, bool heard) {                 // all is there: the music starts
        chain_heard_ = heard, chain_first_ = a;
        chain_on_ = true, chain_held_ = false, chain_enter_ = false;
        chain_place_ = a, chain_next_ = ready_b_, chain_jump_ = -1, chain_armed_ = 0;
        in_place_ = -1, chain_rest_at_ = 0;
        groove_.set_place_blocks(chain_.places[a].blocks);
        groove_.reset_playhead();
        chain::Playing p = playing_of(groove_, a, -1);
        const uint32_t from = heard ? passage_from(a) : 0;
        decks_.begin_with(p, from);
        groove_.start_at(int(from / kBarTicks));
        chain_offset_ = chain::tempo_at(p, from);
        enaga::clock::set_tempo(clock_tempo());
        song_clock_.start();
    }
    // STOP, or the song's end.
    void chain_ended() {
        if (!chain_on_) return;
        chain_on_ = chain_heard_ = chain_held_ = chain_enter_ = false;
        chain_jump_ = chain_place_ = -1;
        chain_offset_ = 0.0f;
        decks_.cancel();
        enaga::clock::set_tempo(clock_tempo());
        chain_rest_at_ = now_ + 1500;                  // (its volume stays where it is while its last notes end)
    }
    void chain_rest() {                                // stopped: the morceau open sounds as itself again
        if (chain_rest_at_ == 0) return;
        chain_rest_at_ = 0;
        chain_live_ = false;
        if (song_clock_.running()) return;
        decks_.begin_with(chain::Playing(), 0);
        for (Groove &g : decks_.groove) g.set_place_blocks(0);
        place_layers();
    }
    // Another morceau opened from F4, a mode left: nothing of the song's stays on it. The shelf is given back once it is on the card.
    bool chain_free_ = false;
    void chain_leave() {
        chain_ended();
        in_place_ = -1, ready_on_ = false;
        chain_rest_at_ = 1, chain_free_ = true;
    }
    bool chain_hold() const { return mode_ != kSongs && !(mode_ == kHelp && help_back_ == kSongs) && !chain_live_; }   // gone down into the morceau: it goes round
    // TRK while it plays (simon: A-D played over the song, live): that track's screen, the song goes on. What is turned is the morceau's, kept as
    // everywhere (simon: a morceau of a song is one thing, wherever it is changed).
    bool chain_live_ = false, from_order_ = false;   // (from_order_: F4 goes back to the order, not to its 16)
    void chain_play_track(int t) {
        chain_live_ = from_order_ = true;
        recording_ = false;
        track_ = t, mode_ = kPlaying, bank_ = -1, clr_bank_ = -1;
        came_until_ = now_ + 4000;                         // (A-D by name, once "LA SONG CONTINUE" is gone)
        show_text("LA SONG CONTINUE");
    }
    void watch_chain() {
        if (mode_ == kSongs) chain_live_ = false;
        if (!song_clock_.running()) {
            if (chain_on_) chain_ended();              // (STOP)
            if (chain_rest_at_ && int32_t(now_ - chain_rest_at_) >= 0) chain_rest();
            takes_.follow(&groove_);
            if (keeper_.pending() && shelved(slot()) && copy_state_ == kNoCopy) stow();
            if (shelf_waits() && !shelf_failed_) { if (!shelf_write()) shelf_failed_ = true, kept(false); return; }
            if (chain_unsaved_ && now_ - chain_changed_ > 1000) chain_store();
            if (chain_free_ && !shelf_waits() && !ready_on_ && go_slot_ < 0) {
                chain_free_ = false;
                clear_shelf();
                deck_ok_[0] = deck_ok_[1] = false;
            }
            watch_bring(), bring_old();
            if (on_chain()) look_tempos(), look_passage(), look_lanes(); else look_list_tempos();
        } else {
            shelf_failed_ = false;
        }
        if (ready_on_) { ready_step(); return; }
        if (chain_on_) chain_follow();
    }
    bool shelf_failed_ = false;
    float chain_offset_ = 0.0f;                        // TEMPO, over the morceau's own
    void chain_follow() {
        const uint32_t at = decks_.own(song_clock_.state().position);
        chain::Playing p = decks_.playing();
        if (!p.chain || chain_place_ < 0) return;
        const float offset = chain::tempo_at(p, at);
        if (offset - chain_offset_ > 0.05f || chain_offset_ - offset > 0.05f) chain_offset_ = offset, enaga::clock::set_tempo(clock_tempo());
        const uint32_t all = chain_ticks(groove_, chain_place_), round = all / chain_.places[chain_place_].times;
        p.place = chain_place_;
        p.volume = chain_.held(chain::kVolume, chain_place_), p.tempo = chain_.held(chain::kTempo, chain_place_);
        if (chain_hold()) {
            decks_.cancel();
            chain_armed_ = 0, chain_held_ = true;
            p.hold = true, p.last = false, p.ticks = all;
            decks_.set_playing(p);
            return;
        }
        if (chain_held_) {                             // back up: what was changed kept, then to the end of the round it is in
            chain_held_ = false;
            stow();
            morceau_seen();
            const uint32_t bar = at / kBarTicks;
            uint32_t end = (bar + uint32_t(groove_.bars_left(int(bar)))) * kBarTicks;
            if (end < at + kBarTicks) end += round;
            p.from = int32_t(end) - int32_t(all);
            p.hold = false;
        }
        int next = chain_heard_ ? (chain_place_ == chain_first_ ? chain_.next(chain_first_, true) : chain_first_) : chain_jump_ >= 0 ? chain_jump_ : chain_.next(chain_place_, chain_.loop);
        if (next >= 0 && !chain_.places[next].slot) next = -1;
        uint32_t end = uint32_t(p.from + int32_t(all));
        if (chain_heard_ && chain_place_ != chain_first_) {   // (the start of the next one: as long as the passage, a bar more)
            const uint32_t heard = (over_ticks(chain_.places[chain_first_]) + 2 * kBarTicks - 1) / kBarTicks * kBarTicks;
            if (heard < all) end = uint32_t(p.from) + heard;
        } else if (!chain_heard_ && chain_jump_ >= 0) {     // asked by its STEP: at the end of this round
            const int32_t in = int32_t(at) + 96 - p.from;
            const uint32_t soon = uint32_t(p.from + (in < 0 ? 0 : in / int32_t(round)) * int32_t(round) + int32_t(round));
            if (int32_t(soon - end) < 0) end = soon;
        }
        if (next < 0 && chain_view_ != kChainAutos && chain_heard_) return;
        // Armed: its last beat is left alone. (A jump would be put off to the round after; and the clock comes to its tick before the sound's
        // job that passes is computed: called off just then, the song stayed on its place.)
        if (next >= 0 && decks_.armed() && chain_next_ == next && int32_t(at + 96 - chain_armed_) >= 0 && int32_t(at - chain_armed_) < 24) return;
        while (next >= 0 && int32_t(end - at) <= 0) p.from += int32_t(round), end += round;   // (it wasn't ready: once more)
        p.last = next < 0, p.ticks = end - uint32_t(p.from), p.hold = false;
        const bool there = next < 0 || (chain_next_ == next && other_has(slot_of(chain_.places[next])));
        if (decks_.armed() && (!there || chain_armed_ != end)) decks_.cancel();
        if (decks_.changes() != chain_changes_) return;    // (it has just passed: watch_decks)
        decks_.set_playing(p);
        if (next < 0) {
            if (int32_t(at - end) >= 0) {              // the end
                song_clock_.stop();
                groove_.reset_playhead();
                recording_ = false;
                keep_stopped(true);
                chain_ended();
                chain_at_ = chain_.next(-1, false);
            }
            return;
        }
        if (decks_.leaving()) {                        // (its tail as long as there is time for it: 1.2 s to fill, 0.4 s to pass)
            const float need = (other_has(slot_of(chain_.places[next])) ? 0.4f : 1.2f) * clock_tempo() * float(kBarTicks) / 240.0f;
            if (float(end - at) < need) decks_.let_go();
            return;
        }
        if (!there) {
            const int which = slot_of(chain_.places[next]);
            chain_next_ = next;
            if (!other_has(which)) {
                if (which != slot() && !shelved(which)) { ready_missing(which); return; }
                if (which == slot()) stow();
                if (!fill_next(which)) return;
            }
            return;
        }
        if (decks_.armed() || end - at < 10) return;
        Groove &g = decks_.groove[other()];
        g.set_place_blocks(chain_.places[next].blocks);
        const bool again = chain_heard_ && next == chain_first_;
        chain::Playing n = playing_of(g, next, again ? -1 : chain_place_);
        const uint32_t from = again ? passage_from(next) : 0;
        g.start_at(int(from / kBarTicks));
        const float mine = clock_tempo(), its = (simple() ? 0.5f : 1.0f) * (float(desk_[other()]->tempo) + chain::tempo_at(n, from));
        decks_.arm(end, again || (!chain_heard_ || chain_place_ == chain_first_ ? chain_.places[chain_place_].pass == chain::kNet : false), mine, its, n, from);
        chain_armed_ = end;
    }
    // A morceau put in the song while it plays: read from the card now, a file a pass.
    void ready_missing(int which) {
        shelve_some(which);
        chain_next_ = -1;
    }
    uint32_t chain_changes_ = 0;
    void chain_passed() {                              // the next one has taken over (watch_decks)
        chain_changes_ = decks_.changes();
        if (!chain_on_) return;
        const int was = chain_place_;
        chain_place_ = chain_next_, chain_next_ = -1, chain_armed_ = 0;
        if (chain_jump_ == chain_place_) chain_jump_ = -1;
        if (!chain_heard_ && chain_at_ == was && chain_step_ < 0) chain_at_ = chain_place_;   // (the screen follows, unless the hand is elsewhere)
        lanes_go_on();
        chain_offset_ = chain::tempo_at(decks_.playing(), decks_.own(song_clock_.state().position));
        morceau_seen();
        if (chain_enter_) chain_enter_ = false, chain_down();
    }
    // The passage window, stopped: its two morceaux made ready a moment after it is chosen, for their notes.
    int passage_seen_ = -1;
    uint32_t passage_at_ = 0;
    void look_passage() {
        if (chain_view_ != kChainPass || ready_on_ || !place().slot) return;
        if (passage_seen_ != chain_at_) { passage_seen_ = chain_at_, passage_at_ = now_; return; }
        if (passage_at_ == 0 || now_ - passage_at_ < 400) return;
        passage_at_ = 0;
        const int b = chain_.next(chain_at_, true);
        if (b < 0 || b == chain_at_) return;
        make_ready(chain_at_, b, kThenNothing);
    }
    // A morceau's tempo, read off its file, one every now and then.
    uint32_t tempo_look_ = 0;
    void look_tempos() {
        morceau_seen();
        if (ready_on_ || copy_state_ != kNoCopy || chain_step_ >= 0 || now_ - tempo_look_ < 60) return;
        tempo_look_ = now_;
        for (int k = 0; k < chain::kPlaces + kBankSlots; k++) {
            const int which = k < chain::kPlaces ? slot_of(chain_.places[k]) : chain_first() + k - chain::kPlaces;
            if (which < 0 || which >= kAllSlots || tempos_[which] || !has_song_[which]) continue;
            look_tempo(which);
            return;
        }
    }
    void look_tempo(int which) {
        Song *const song = reinterpret_cast<Song *>(file_);
        static_assert(offsetof(Song, tempo) == offsetof(SongV23, tempo));   // (kept there since version 22: no need to bring it up to date)
        const uint32_t got = read_slot_file(which, kSongFile, song, sizeof(Song));
        tempos_[which] = got > offsetof(Song, tempo) && song->version >= 22 && song->tempo >= kTempoMin ? song->tempo : uint8_t(1);
    }

    // ---- the keys ----
    void chain_down() {                                // OK: into the morceau
        const int which = slot_of(chain_.places[chain_at_]);
        if (which < 0) return;
        chain_step_ = -1;
        if (chain_on_) {
            if (chain_heard_ || chain_at_ != chain_place_) {
                if (chain_heard_) { show_text("STOP D'ABORD"); return; }
                chain_jump_ = chain_at_, chain_enter_ = true;
                show_text("ENTRE AU TOUR SUIVANT");
                return;
            }
            in_place_ = chain_at_;
        } else {
            if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
            if (which != slot()) {
                if (ready_on_) return;
                go_enter_ = true;
                in_place_ = chain_at_;
                choose_slot(which);                    // (go_to_slot: then its screen)
                recording_ = false;
                return;
            }
            in_place_ = chain_at_;
            place_layers();
        }
        recording_ = false;
        mode_ = simple() ? kPlaying : kOverview, bank_ = -1, clr_bank_ = -1;
        track_ = kDrums;
    }
    bool go_enter_ = false;
    // OK on a place with nothing: a new morceau, the first free one of its 16, at the tempo of the one before.
    void chain_new() {
        if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
        const int free = own_free();
        if (free < 0) { show_text("SONG PLEINE: 16"); return; }
        int before = chain_.before(chain_at_, false);
        const int tempo = before >= 0 && tempos_[slot_of(chain_.places[before])] >= kTempoMin ? tempos_[slot_of(chain_.places[before])] : tempo_;
        chain_edit();
        place() = chain::Place();
        place().slot = own_place(free);
        has_song_[free] = true;
        keep_song();
        new_tempo_ = tempo;
        chain_down();
        show_value("NOUVEAU MORCEAU", slot_number(free), false);
    }
    int new_tempo_ = 0;                                // (given to it once open: go_to_slot)
    void chain_place_key(int step, bool down) {        // a STEP: the place; held, what it cuts; playing, let go: it comes next
        const int at = chain_at_ / chain::kPage * chain::kPage + step;
        if (down) {
            chain_step_ = at, chain_step_since_ = now_, chain_step_used_ = false;
            chain_at_ = at;
            if (chain_clr_with()) chain_clr_step();
            return;
        }
        if (chain_step_ != at) return;
        chain_step_ = -1;
        if (chain_step_used_ || now_ - chain_step_since_ >= kLongMs || !chain_on_ || chain_heard_ || !chain_.places[at].slot || at == chain_place_) {
            if (chain_on_ && at == chain_place_) chain_jump_ = -1;
            return;
        }
        chain_jump_ = at;
        show_text("AU TOUR SUIVANT");
    }
    void chain_moved(int by) {
        chain_at_ = (chain_at_ + by + chain::kPlaces) % chain::kPlaces;
    }
    // What STEP, passage and grid do not decide alone: true if the key was the song's.
    bool chain_key(int key, bool down) {
        if (choosing_song() && key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { if (down) song_pick(key - ENAGA_KEY_STEP1), songs_until_ = 0; return true; }
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { chain_place_key(key - ENAGA_KEY_STEP1, down); return true; }
        if (key == ENAGA_KEY_PUSH_VALUE && !func_) { if (down) songs_until_ = 0, write_chain(); return true; }
        if (down && choosing_song()) songs_until_ = 0;
        if (key == ENAGA_KEY_PUSH_A && chain_view_ == kChainGrid) {   // its 16 morceaux (again: back)
            if (!down && !key_long_[key] && !key_turned_[0]) folder_open();
            return true;
        }
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) {
            if (down || key_long_[key] || key_turned_[key - ENAGA_KEY_PUSH_A]) return true;
            if (chain_view_ == kChainAutos) return true;
            chain_view_ = chain_view_ == kChainPass ? kChainGrid : place().slot ? kChainPass : kChainGrid;   // its passage (again: the places)
            passage_seen_ = -1, chain_turned_ = 0;
            if (chain_view_ != kChainPass) chain_stop_hearing();
            return true;
        }
        if (key == ENAGA_KEY_CLR && !func_) { chain_clr(down); return true; }
        if (!down) return false;
        if (key == ENAGA_KEY_F5 && !func_) { chain_play(); return true; }
        if (key == ENAGA_KEY_F6 && !song_clock_.running()) {
            if (ready_on_) { ready_on_ = false; show_text("PLAY ANNULE"); return true; }
            chain_at_ = chain_.next(-1, false) < 0 ? 0 : chain_.next(-1, false);   // (STOP again: back to the first)
            return false;
        }
        if (key == ENAGA_KEY_F7) {
            chain_stop_hearing();
            chain_view_ = chain_view_ == kChainAutos ? kChainGrid : kChainAutos;
            lane_track_ = -1;
            return true;
        }
        if (func_) {
            const int at = chain_at_;
            switch (key) {
            case ENAGA_KEY_UP: clip_morceau_ = false, chain_clip_ = at, chain_clip_song_ = chain_song_, show_value("PLACE COPIEE", at + 1, false); return true;
            case ENAGA_KEY_DOWN:
                if (clip_morceau_ && clip_song_ >= 0) { chain_bring_clip(); return true; }
                if (chain_clip_ < 0 || chain_clip_song_ != chain_song_ || !chain_.places[chain_clip_].slot) { show_text("RIEN A COLLER"); return true; }
                if (chain_on_ && at == chain_place_ && chain_.places[at].slot != chain_.places[chain_clip_].slot) { show_text("ELLE JOUE"); return true; }
                chain_edit();
                chain_.copy(chain_clip_, at);
                show_value("PLACE COLLEE", at + 1, false);
                return true;
            case ENAGA_KEY_LEFT: case ENAGA_KEY_SELECT_LEFT:
            case ENAGA_KEY_RIGHT: case ENAGA_KEY_SELECT_RIGHT: {   // doubled beside it: the others make room
                if (!place().slot) { show_text("RIEN A COLLER"); return true; }
                const bool after = key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_SELECT_RIGHT;
                const int to = after ? at + 1 : at, from = after ? at : at + 1;
                if (to >= chain::kPlaces || chain_.places[chain::kPlaces - 1].slot) { show_text("SONG PLEINE"); return true; }
                chain_edit();
                chain_.put_in(to);
                chain_.copy(from, to);
                places_moved(to, 1);
                chain_at_ = to;
                show_value("PLACE DOUBLEE", to + 1, false);
                return true;
            }
            case ENAGA_KEY_CLR: chain_undo(-1); return true;
            case ENAGA_KEY_OK: chain_undo(1); return true;
            default: return false;
            }
        }
        switch (key) {
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT:
            if (chain_view_ == kChainPass) chain_side_ = key == ENAGA_KEY_RIGHT ? 1 : 0;
            else chain_moved(key == ENAGA_KEY_RIGHT ? 1 : -1);
            return true;
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN:
            if (chain_view_ == kChainGrid) chain_moved(key == ENAGA_KEY_UP ? -8 : 8);
            else {                                     // the passage before, the next one
                const int to = key == ENAGA_KEY_UP ? chain_.before(chain_at_, true) : chain_.next(chain_at_, true);
                if (to >= 0 && !(chain_on_ && chain_heard_)) chain_at_ = to;
            }
            return true;
        case ENAGA_KEY_OK:
            if (chain_view_ == kChainPass) { chain_stop_hearing(); chain_view_ = kChainGrid; return true; }
            if (place().slot) chain_down(); else chain_new();
            return true;
        default: return false;
        }
    }
    int chain_clip_ = -1, chain_clip_song_ = -1;
    bool clip_morceau_ = false;                        // FUNC + UP was last on a morceau (the lists), not on a place
    void chain_bring_clip() {                          // FUNC + DOWN with a morceau copied from a list: into the song, at this place
        if (!(has_song_[clip_song_] || clip_song_ == slot())) { show_text("RIEN A COLLER"); return; }
        if (chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        if (!own(clip_song_)) { bring(clip_song_, chain_at_); return; }
        chain_edit();
        place().slot = own_place(clip_song_);
        chain_next_ = -1;
        show_value(morceau_word(), slot_number(clip_song_), false);
    }
    void chain_stop_hearing() {                        // the passage window left: the song goes on from there
        if (!chain_heard_) return;
        chain_heard_ = false;
        chain_at_ = chain_place_;
    }
    void places_moved(int from, int by) {              // the numbers kept follow their places
        for (int *k : {&chain_place_, &chain_jump_, &in_place_, &chain_clip_, &chain_first_}) if (*k >= from) *k += by;
        chain_next_ = -1;
    }
    void chain_undo(int by) {                          // FUNC + CLR, FUNC + OK: one change back, or that one again
        const auto same_playing = [&] { return !chain_on_ || (chain_was_.places[chain_place_].slot == chain_.places[chain_place_].slot); };
        if (by < 0 ? !chain_can_undo_ : !chain_can_redo_) { show_text(by < 0 ? "RIEN A ANNULER" : "RIEN A REFAIRE"); return; }
        if (!same_playing()) { show_text("STOP D'ABORD"); return; }
        chain_undone_ = chain_, chain_ = chain_was_, chain_was_ = chain_undone_;
        for (int8_t *&row : rec_row_) row = nullptr;
        chain_can_undo_ = by > 0, chain_can_redo_ = by < 0;
        dropped_lane_ = -1;
        chain_edited();
        chain_next_ = -1;
        show_text(by < 0 ? "ANNULE" : "REFAIT");
    }
    // CLR, as everywhere: once the chosen place (the passage's knob, the automation turned last), held all the screen (the song, the passage,
    // the four automations shown here), asked; with a STEP, what is shown of that place; with a knob, its automation here (chain_turn).
    uint32_t chain_clr_since_ = 0;
    bool chain_clr_down_ = false, chain_clr_used_ = false;
    bool chain_clr_on() const { return chain_clr_down_ && key_held_[ENAGA_KEY_CLR] && !func_; }
    bool chain_clr_with() {
        if (!on_chain() || !chain_clr_on()) return false;
        asking_ = kAskNone, chain_clr_used_ = true;
        return true;
    }
    void chain_clr(bool down) {
        if (down) {
            if (chain_step_ >= 0) { chain_clr_step(); return; }
            chain_clr_down_ = true, chain_clr_used_ = false, chain_clr_since_ = now_, clr_turned_ = -1;
            return;
        }
        if (!chain_clr_down_) return;
        chain_clr_down_ = false;
        if (!chain_clr_used_) chain_clr_once();
    }
    void watch_chain_clr() {
        if (!on_chain() || !key_held_[ENAGA_KEY_CLR]) { chain_clr_down_ = false; return; }
        if (!chain_clr_down_ || chain_clr_used_ || now_ - chain_clr_since_ < kClrLongMs) return;
        chain_clr_used_ = true, ask_bank_ = -1;
        if (chain_view_ == kChainAutos) { if (chain_lanes_any()) ask(kAskPlaceAutos); else show_text("PAS D'AUTOMATION ICI"); }
        else if (chain_view_ == kChainPass) ask(kAskPassage);
        else if (!chain_.empty()) ask(kAskChain);
        else show_text("RIEN A EFFACER");
    }
    // A STEP and CLR: that place as made, its morceau stays: what this view shows of it.
    void chain_clr_step() {
        chain_step_used_ = true;
        if (!place().slot) { show_text("PLACE VIDE"); return; }
        if (chain_view_ == kChainAutos && !chain_lanes_any()) { show_text("PAS D'AUTOMATION ICI"); return; }
        if (chain_view_ == kChainPass) { chain_answer(kAskPassage); return; }
        chain_edit();
        if (chain_view_ == kChainAutos) { chain_lanes_off(); said("$  OTEES", "LES 4 MONTREES", true); return; }
        const chain::Place made;
        chain::Place &p = place();
        set_pass(p, made.pass);
        p.times = made.times, p.length = made.length, p.mutes = made.mutes, p.blocks = made.blocks;
        if (chain_on_ && chain_at_ == chain_place_) groove_.set_place_blocks(p.blocks);
        chain_next_ = -1;
        said("PLACE", "REGLAGES EFFACES", true);
    }
    // The automations this place has on the four shown (the song's, or the track's chosen).
    bool chain_lane_any(int k) const { return lane_track_ >= 0 ? chain_.tracks.used[chain_at_] >> (lane_track_ * chain::kKnobs + k) & 1u : chain_.has_auto(k, chain_at_); }
    bool chain_lanes_any() const { for (int k = 0; k < 4; k++) if (chain_lane_any(k)) return true; return false; }
    void chain_lane_clear(int k) {
        rec_until_[k] = 0, rec_row_[k] = nullptr;      // (REC on: the hand no longer writes it)
        if (lane_track_ >= 0) chain_.tracks.clear(lane_track_ * chain::kKnobs + k, chain_at_);
        else for (int8_t &v : chain_.autos[k][chain_at_]) v = chain::kNone;
    }
    void chain_lanes_off() { for (int k = 0; k < 4; k++) if (chain_lane_any(k)) chain_lane_clear(k); }
    void chain_lane_off(int k) {
        if (!chain_lane_any(k)) { show_text("PAS D'AUTOMATION ICI"); return; }
        const char *const name = lane_track_ < 0 ? kLaneNames[k] : as_track(lane_track_, [&] { return target_name(chain_.tracks.aim[lane_track_ * chain::kKnobs + k][chain_at_].target); });
        chain_edit();
        chain_lane_clear(k);
        said(name, "$  OTEE ICI", true);
    }
    void chain_clr_once() {
        if (!place().slot) { show_text("PLACE VIDE"); return; }
        if (chain_view_ == kChainPass) {
            const chain::Place made;
            chain_edit();
            uint8_t *const now[4] = {&place().vol_out, &place().vol_in, &place().pass, &place().length};
            const uint8_t was[4] = {made.vol_out, made.vol_in, made.pass, made.length};
            *now[chain_knob_] = was[chain_knob_];
            said(kPassKnobs[chain_knob_], "PAR DEFAUT", true);
            return;
        }
        if (chain_view_ == kChainAutos) { chain_lane_off(chain_knob_); return; }
        if (chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        chain_edit();
        chain_.take_out(chain_at_);
        places_moved(chain_at_ + 1, -1);
        if (in_place_ == chain_at_) in_place_ = -1;
        said("PLACE OTEE", "LE MORCEAU RESTE", true);
    }
    void chain_answer(int what) {                      // OK to what CLR asked
        if (what == kAskPassage) {
            chain_edit();
            const chain::Place made;
            chain::Place &p = place();
            p.pass = made.pass, p.length = made.length, p.vol_out = made.vol_out, p.vol_in = made.vol_in, p.cut_out = p.cut_in = 0;
            said("PASSAGE", "PAR DEFAUT", true);
        } else if (what == kAskPlaceAutos) {
            chain_edit();
            chain_lanes_off();
            said("$  OTEES", "LES 4 MONTREES", true);
        } else if (what == kAskChain) {
            if (chain_on_) { show_text("STOP D'ABORD"); return; }
            chain_edit();
            chain_.clear();
            chain_at_ = 0, in_place_ = -1;
            said("SONG VIDEE", "LES MORCEAUX RESTENT", true);
        }
    }
    // A TRK pad, a note pad on that page. true: the song's.
    bool chain_trk(int i) {
        const int t = kTrackOrder[i];
        const uint8_t bit = uint8_t(1u << t);
        if (chain_view_ == kChainPass && chain_step_ < 0) {
            uint8_t &cut = chain_side_ ? place().cut_in : place().cut_out;
            chain_edit();
            cut ^= bit;
            show_text(cut & bit ? "COUPEE" : "ON ENTEND");
            return true;
        }
        if (chain_step_ >= 0 && place().slot) {
            if (!chain_step_used_) chain_edit(); else chain_edited();
            chain_step_used_ = true;
            place().mutes ^= bit;
            return true;
        }
        if (chain_view_ == kChainAutos) {              // whose lines: its A-D (again: the song's own)
            lanes_end();
            lane_track_ = lane_track_ == t ? -1 : t, chain_turned_ = 0;
            return true;
        }
        if (chain_on_ && !chain_heard_) chain_play_track(t); else show_text("STEP TENU+TRK: COUPE");
        return true;
    }
    bool chain_pad(int row) {                          // a STEP held: pads 1 to 4, its blocks
        if (chain_step_ < 0 || !place().slot) return false;
        if (row >= Groove::kBlocks) return true;
        if (!chain_step_used_) chain_edit(); else chain_edited();
        chain_step_used_ = true;
        place().blocks ^= uint8_t(1u << row);
        if (place().blocks == 15) place().blocks = 0;  // (one at least)
        if (chain_on_ && chain_at_ == chain_place_) groove_.set_place_blocks(place().blocks);
        chain_next_ = -1;
        return true;
    }
    // GLOBAL, gone down into a place: TRK on a track the place cuts gives it back there; the morceau's own mute is left alone.
    bool place_unmute(int t) {
        if (in_place_ < 0 || !(chain_.places[in_place_].mutes >> t & 1u)) return false;
        chain_edit();
        chain_.places[in_place_].mutes &= uint8_t(~(1u << t));
        if (!song_clock_.running() || !chain_on_) place_layers();
        show_text("ON ENTEND");
        return true;
    }

    // ---- the knobs ----
    static constexpr const char *kPassNames[chain::kPasses] = {"NET", "QUEUE", "FILTRE", "DUB", "FONDU"};
    static constexpr const char *kPassKnobs[4] = {"VOLUME FIN", "VOLUME DEBUT", "PASSAGE", "LONGUEUR"};
    static constexpr const char *kLaneNames[chain::kLanes] = {"VOLUME", "FILTRE", "DUB", "TEMPO"};
    static constexpr const char *kLengthNames[chain::kLengths] = {"1/2 MESURE", "1 MESURE", "2 MESURES", "4 MESURES"};
    static int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
    void chain_choose(int delta) {                     // MORCEAU: those there are among its 16
        const int first = chain_first(), now = slot_of(place());
        int k = !own(now) ? (delta > 0 ? -1 : kBankSlots) : now - first;
        for (int left = delta > 0 ? delta : -delta; left > 0; left--) {
            int to = k;
            do to += delta > 0 ? 1 : -1; while (to >= 0 && to < kBankSlots && !has_song_[first + to] && first + to != slot());
            if (to < 0 || to >= kBankSlots) break;
            k = to;
        }
        if (k < 0 || k >= kBankSlots) { show_text("AUCUN: OK EN FAIT UN"); return; }
        const int which = first + k;
        if (which == now) return;
        if (now < 0) place() = chain::Place();
        place().slot = own_place(which);
        chain_next_ = -1;
    }
    void chain_turn(int encoder, int delta) {
        if (chain_clr_with()) {                        // CLR held + a knob: its automation here
            chain_step_used_ = true;
            if (encoder < 4 && clr_turned_ != encoder) {
                clr_turned_ = encoder;
                if (chain_view_ == kChainAutos && place().slot) chain_knob_ = encoder, chain_lane_off(encoder);
                else show_text("PAS D'AUTOMATION ICI");
            }
            clr_turned_at_ = now_;
            return;
        }
        if (clr_turned_ == encoder && now_ - clr_turned_at_ < kClrAfterMs) return;   // (the hand still going, CLR just let go)
        clr_turned_ = -1;
        const int by = delta * fast_;
        chain_step_used_ = chain_step_used_ || chain_step_ >= 0;
        if (encoder == 4) {                            // VALUE: which song
            if (chain_view_ != kChainGrid) return;
            song_pick(choosing_song() ? (chain_song_ + kChains + (delta > 0 ? 1 : -1)) % kChains : chain_song_);   // (the first notch shows them)
            return;
        }
        const bool new_go = encoder != chain_knob_ || now_ - chain_turned_ > 1500;
        chain_knob_ = encoder;
        const uint32_t was = chain_turned_;
        chain_turned_ = now_ ? now_ : 1;
        (void)was;
        if (chain_view_ == kChainAutos) { lane_turn(encoder, delta, new_go); return; }
        if (!place().slot && !(encoder == 0 && chain_view_ == kChainGrid)) {
            if (encoder == 1 && chain_view_ == kChainGrid && !chain_.empty()) {      // past the last one: what the song does there
                if (new_go) chain_edit(); else chain_edited();
                chain_.loop = delta > 0;
                show_text(chain_.loop ? "FIN: EN BOUCLE" : "FIN: STOP");
            } else show_text("PLACE VIDE: A");
            return;
        }
        if (encoder == 0 && chain_view_ == kChainGrid && chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        if (new_go) chain_edit(); else chain_edited();
        chain::Place &p = place();
        const int one = delta > 0 ? 1 : -1;
        if (chain_view_ == kChainGrid) {
            if (encoder == 0) chain_choose(delta);
            else if (encoder == 1) p.times = uint8_t(within(p.times + one, 1, chain::kTimesMost));
            else if (encoder == 2) set_pass(p, p.pass + one);
            else p.length = uint8_t(within(p.length + one, 0, chain::kLengths - 1));
            return;
        }
        // (PASSAGE and LONGUEUR on C and D, as on the places: simon, 25 Dec)
        if (encoder == 2) set_pass(p, p.pass + one);
        else if (encoder == 3) p.length = uint8_t(within(p.length + one, 0, chain::kLengths - 1));
        else (encoder == 0 ? p.vol_out : p.vol_in) = uint8_t(within((encoder == 0 ? p.vol_out : p.vol_in) + by, 0, 100));
        chain_side_ = encoder == 0 ? 0 : encoder == 1 ? 1 : chain_side_;
    }
    static void set_pass(chain::Place &p, int to) {    // FONDU: the volume down to nothing, where VOLUME FIN shows it
        to = within(to, 0, chain::kPasses - 1);
        if (to == p.pass) return;
        if (to == chain::kFade) p.vol_out = 0;
        else if (p.pass == chain::kFade && p.vol_out == 0) p.vol_out = 100;
        p.pass = uint8_t(to);
    }
    // AUTO SONG: with REC and the music playing, where it is; else one value for the whole place chosen.
    int lane_now(int lane, int at) const {
        const bool here = chain_on_ && at == chain_place_;
        const chain::Playing &p = decks_.playing();
        const float x = here && p.ticks ? float(place_in(p, decks_.own(song_clock_.state().position))) / float(p.ticks) : 0.0f;
        bool none;
        const float v = chain::lane_at(chain_.autos[lane][at], x, lane == chain::kVolume || lane == chain::kTempo ? chain_.held(lane, at) : 0, lane != chain::kDubLane, &none);
        return int(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
    int lane_hand_[chain::kLanes] = {};
    void lane_turn(int lane, int delta, bool new_go) {
        if (lane_track_ >= 0) { track_lane_turn(lane, delta, new_go); return; }
        const bool rec = recording_ && chain_on_ && song_clock_.running();
        const int at = rec ? chain_place_ : chain_at_;
        if (!chain_.places[at].slot) { show_text("PLACE VIDE"); return; }
        int8_t *const points = chain_.autos[lane][at];
        if (!rec) {
            int n = 0;
            for (int k = 1; k < chain::kPoints; k++) n += points[k] != chain::kNone;
            if (n) { show_text("REC POUR LA REFAIRE"); return; }
        }
        if (new_go) chain_edit(), lane_end(lane), lane_hand_[lane] = lane_now(lane, at); else chain_edited();
        lane_hand_[lane] = within(lane_hand_[lane] + delta * (lane == chain::kTempo ? tempo_fast() : fast_), chain::kLaneMin[lane], chain::kLaneMax[lane]);
        if (rec) lane_notch(lane);
        else points[0] = int8_t(lane_hand_[lane]);
        char text[22];
        label(text, tr(kLaneNames[lane]), lane_hand_[lane], lane == chain::kFilterLane || lane == chain::kTempo);
        show_text(text);
    }
    uint32_t rec_until_[chain::kLanes] = {};
    void lane_write(int lane) {                        // the hand's value on the points passed since the last one
        const chain::Playing &p = decks_.playing();
        if (!p.chain || !p.ticks) return;
        int k = int(uint64_t(place_in(p, decks_.own(song_clock_.state().position))) * chain::kPoints / p.ticks);
        k = within(k, 0, chain::kPoints - 1);
        const int8_t v = int8_t(lane_track_ >= 0 ? rec_value_[lane] : lane_hand_[lane]);
        int8_t *const points = lane_track_ >= 0 ? chain_.tracks.points[lane_track_ * chain::kKnobs + lane][chain_place_] : chain_.autos[lane][chain_place_];
        if (rec_row_[lane] != points || rec_point_[lane] > k) {   // begun, or round again: what the line has, before it is written over
            lane_back(lane);
            rec_row_[lane] = points, rec_place_[lane] = int8_t(chain_place_), rec_notch_[lane] = -1;
            for (int i = 0; i < chain::kPoints; i++) rec_was_[lane][i] = points[i];
        }
        for (int i = rec_point_[lane] < 0 || rec_point_[lane] > k ? k : rec_point_[lane] + 1; i < k; i++) points[i] = v;
        points[k] = v;
        // The line goes straight from a point to the next one: that one too, or the hand is drawn back to the old line between
        // two points. Given back what it had if the hand is off before it is reached (lane_back).
        if (k + 1 < chain::kPoints) points[k + 1] = v;
        rec_point_[lane] = int8_t(k);
        if (lane_track_ >= 0) chain_.tracks.used[chain_place_] |= 1u << (lane_track_ * chain::kKnobs + lane);
        chain_edited();
    }
    int8_t *rec_row_[chain::kLanes] = {};              // the points being written, their place, what they had, the one of the last notch
    int8_t rec_place_[chain::kLanes] = {}, rec_notch_[chain::kLanes] = {}, rec_was_[chain::kLanes][chain::kPoints] = {};
    void lane_notch(int l) {
        rec_until_[l] = now_ + kHandMs;
        lane_write(l);
        rec_notch_[l] = rec_point_[l];
    }
    // The hand off (kHandMs after a notch): the line goes on from there as it was; nothing on it, the value stays (simon, 25 Dec).
    void lane_back(int l) {
        if (rec_row_[l]) {
            for (int i = rec_notch_[l] + 1; i < chain::kPoints; i++) rec_row_[l][i] = rec_was_[l][i];
            chain_.tracks.look(rec_place_[l]);
            chain_edited();
        }
        rec_row_[l] = nullptr, rec_point_[l] = -1;
    }
    void lane_end(int l) { lane_back(l), rec_until_[l] = 0; }
    void lanes_end() { for (int l = 0; l < chain::kLanes; l++) lane_end(l); }
    void watch_lanes() {
        for (int l = 0; l < chain::kLanes; l++) {
            if (rec_until_[l] == 0) continue;
            if (!recording_ || !chain_on_ || int32_t(now_ - rec_until_[l]) >= 0) { lane_end(l); continue; }
            lane_write(l);
        }
    }

    // ---- F7, a TRK: that track's A-D over the whole song (simon: two levels). The song's line moves the setting in the morceau's place, which
    // keeps its own under it; what a knob is assigned to stays the morceau's. The last one touched wins: a setting turned in the morceau
    // takes the song's line for it away, at that place only (hand_over_line).
    int lane_track_ = -1;                              // whose lines F7 shows; -1: the song's own four
    template <class F> auto as_track(int t, F f) -> decltype(f()) {
        const int was = track_;
        track_ = t;
        const auto got = f();
        track_ = was;
        return got;
    }
    // A setting of track_, as the engine and the song's lines name it. false: not one the song can move (a note's, a pad's, the MIDI's).
    bool aim_of(int t, chain::Aim &a) const {
        if (t < 0 || song_owner() || step_held_ >= 0 || one_drum() || pad_strip(t) >= 0 || t == kEchoTime || t == kMidiOutT || t == kMidiInT || clock_target(t)) return false;
        a = chain::Aim();
        int kind = Groove::kKnobNone, what = 0;
        bool over = false, folded = false;
        const auto synth = [&](int k) { kind = Groove::kKnobSynth, what = k, folded = turned_over(track_, k); };
        if (const int p = kit_target(t); p >= 0) {
            if (roll_param(p)) return false;
            if (const int k = Groove::kit_move(p); k >= 0) kind = Groove::kKnobStrip, what = k; else kind = Groove::kKnobParam, what = p;
        } else if (kit_k(t) >= 0) kind = Groove::kKnobStrip, what = kit_k(t);
        else if (t < 8) kind = Groove::kKnobParam, what = effect_param(t % 4, t >= 4);
        else if (t < 12) { if (is_voice(track_)) kind = Groove::kKnobVoice, what = t - 8, over = rush_target(t); else if (track_ != kDrums) synth(t - 8); }
        else if (t < 16) kind = Groove::kKnobTone, what = t - 12;
        else if (t < 20) kind = Groove::kKnobMix, what = t - 16;
        else if (drum_k(t) >= 0 || t < kModT) return false;
        else if (mod2_target(t)) synth(t - kModT2 + 12);
        else if (t >= kStripT) kind = Groove::kKnobStrip, what = strip_own(t), over = strip_over(what);
        else synth(t - kModT);
        if (kind == Groove::kKnobNone || !groove_.line_moves(track_, kind, what)) return false;
        int lo, hi;
        target_range(t, &lo, &hi);
        a.kind = uint8_t(kind), a.what = uint8_t(what), a.target = int8_t(t);
        a.low = int8_t(lo < -127 ? -127 : lo), a.high = int8_t(hi > 127 ? 127 : hi);
        a.how = uint8_t((over ? chain::Aim::kNegated : 0) | (folded ? chain::Aim::kFolded : 0) | (is_arp(t) || named_of(t) || (t == 11 && arp_track()) || (folded && lo < 0) ? chain::Aim::kStairs : 0));
        return true;
    }
    static int aim_turned(const chain::Aim &a, int v) { return a.how & chain::Aim::kFolded ? Groove::unfold(v) : a.how & chain::Aim::kNegated ? -v : v; }   // as shown, or back
    bool open_at(int at) const { return at >= 0 && slot_of(chain_.places[at]) == slot() && !ready_on_; }   // that place's morceau is the open one: its knobs are known
    void track_lane_turn(int k, int delta, bool new_go) {
        const bool rec = recording_ && chain_on_ && song_clock_.running();
        const int at = rec ? chain_place_ : chain_at_, l = lane_track_ * chain::kKnobs + k;
        if (!chain_.places[at].slot) { show_text("PLACE VIDE"); return; }
        if (!open_at(at)) { show_text(song_clock_.running() ? "REC POUR LA FAIRE" : "ELLE S'OUVRE..."); return; }
        chain::Aim a;
        const int t = knob_of(lane_track_, k);
        if (!as_track(lane_track_, [&] { return aim_of(t, a); })) { show_text("PAS DANS UNE SONG"); return; }
        chain::Tracks &all = chain_.tracks;
        int8_t *const points = all.points[l][at];
        if (!rec && all.aim[l][at].same(a)) {
            int n = 0;
            for (int i = 1; i < chain::kPoints; i++) n += points[i] != chain::kNone;
            if (n) { show_text("REC POUR LA REFAIRE"); return; }
        }
        if (new_go || rec_aim_[k].target != a.target) {
            chain_edit(), lane_end(k);
            lane_hand_[k] = rec || !(all.used[at] >> l & 1u) || !all.aim[l][at].same(a) ? as_track(lane_track_, [&] { return target_value(t); }) : aim_turned(a, points[0]);
        } else chain_edited();
        all.take(l, at, a);
        rec_aim_[k] = a;
        const int choices = as_track(lane_track_, [&] { return is_arp(t) ? int(Groove::kArpModes) + 1 : named_of(t); });
        int v = lane_hand_[k];
        if (choices && is_arp_of(lane_track_, t)) {    // (named ones: a notch each, as on the knob)
            const int m = within(Groove::arp_mode(v) + (delta > 0 ? 1 : -1), 0, Groove::kArpModes);
            v = m == 0 ? 0 : 1 + ((2 * (m - 1) + 1) * kAmountMax) / (2 * Groove::kArpModes);
        } else if (choices) v = Groove::choice_middle(within(Groove::choice_of(v, choices) + (delta > 0 ? 1 : -1), 0, choices - 1), choices);
        else v = within(v + delta * accel(a.high - a.low), a.low, a.high);
        lane_hand_[k] = v;
        rec_value_[k] = aim_turned(a, v);
        if (rec) lane_notch(k);
        else points[0] = int8_t(rec_value_[k]), all.look(at);
        const char *const name = as_track(lane_track_, [&] { return target_name(t); });
        show_value(name, v, as_track(lane_track_, [&] { return target_signed(t); }));
    }
    bool is_arp_of(int track, int t) { return as_track(track, [&] { return is_arp(t); }); }
    chain::Aim rec_aim_[chain::kKnobs];
    int rec_value_[chain::kLanes] = {};                // (the hand's, as the engine has it)
    void lanes_go_on() {                               // the next place, a knob being turned: it goes on there if it moves the same setting
        for (int l = 0; l < chain::kLanes; l++) lane_back(l);
        if (lane_track_ < 0) return;
        for (int k = 0; k < chain::kKnobs; k++) {
            if (rec_until_[k] == 0) continue;
            chain::Aim a;
            const int t = knob_of(lane_track_, k);
            if (!as_track(lane_track_, [&] { return aim_of(t, a); }) || !a.same(rec_aim_[k])) { rec_until_[k] = 0; continue; }
            const chain::Tracks &all = chain_.tracks;  // (another line there: not the hand's to take, unless it turns)
            const int l = lane_track_ * chain::kKnobs + k, has = all.line_of(lane_track_, chain_place_, a);
            if (has >= 0 ? has != l : (all.used[chain_place_] >> l & 1u) != 0) { rec_until_[k] = 0; continue; }
            chain_.tracks.take(lane_track_ * chain::kKnobs + k, chain_place_, a);
        }
    }
    // Stopped, a track's lines on the screen: the place's morceau opened a moment after it is chosen, for what its knobs move.
    int lanes_seen_ = -1;
    uint32_t lanes_at_ = 0;
    void look_lanes() {
        if (chain_view_ != kChainAutos || lane_track_ < 0) { lanes_seen_ = -1; return; }
        if (lanes_seen_ != chain_at_) { lanes_seen_ = chain_at_, lanes_at_ = now_ ? now_ : 1; return; }
        if (lanes_at_ == 0 || now_ - lanes_at_ < 400 || ready_on_ || !place().slot) return;
        lanes_at_ = 0;
        if (!open_at(chain_at_)) make_ready(chain_at_, -1, kThenNothing);
    }
    // In the morceau, a setting turned: the song's line on it, at this place, goes; the setting starts from what was heard. FUNC + CLR brings it back.
    int dropped_lane_ = -1, dropped_place_ = 0, dropped_history_ = 0;
    chain::Aim dropped_aim_;
    int8_t dropped_points_[chain::kPoints] = {};
    int song_place() const { return chain_on_ ? chain_place_ : in_place_; }
    int song_line_of(int t) const {                    // the song's line on that setting of track_, here; -1: none
        const int at = song_place();
        chain::Aim a;
        return at < 0 || simple() || !chain_.tracks.used[at] || !aim_of(t, a) ? -1 : chain_.tracks.line_of(track_, at, a);
    }
    bool song_line_on(int t) const { return song_line_of(t) >= 0; }
    void drop_song_line(int t) {                       // CLR + its knob: the line goes, the setting stays as it is
        const int l = song_line_of(t), at = song_place();
        if (l < 0) return;
        take_line_off(l, at);
    }
    void take_line_off(int l, int at) {                // (kept aside: FUNC + CLR)
        dropped_history_ = history_at_;
        dropped_lane_ = l, dropped_place_ = at, dropped_aim_ = chain_.tracks.aim[l][at];
        copy_bytes(dropped_points_, chain_.tracks.points[l][at], sizeof dropped_points_);
        chain_.tracks.clear(l, at);
        chain_edited();
        groove_.drop_line(l);
    }
    void hand_over_line(int t) {
        const int at = song_place(), l = song_line_of(t);
        if (l < 0) return;
        const chain::Aim a = chain_.tracks.aim[l][at];
        const bool heard = groove_.song_line(l);
        const int v = target_value(t);
        take_line_off(l, at);
        if (heard && !(a.how & chain::Aim::kStairs) && !(recording_ && song_clock_.running())) {
            exact_turn_ = true;
            for (int k = 0; k < 2; k++) if (const int by = v - target_value(t); by != 0) turn_target(t, by);
            exact_turn_ = false;
        }
        song_line_gone_ = now_ + 1000;
    }
    uint32_t song_line_gone_ = 0;                      // (said until then over the setting's value: target_turn)
    void bring_line_back() {                           // FUNC + CLR in the morceau
        if (dropped_lane_ < 0) return;
        chain_.tracks.take(dropped_lane_, dropped_place_, dropped_aim_);
        copy_bytes(chain_.tracks.points[dropped_lane_][dropped_place_], dropped_points_, sizeof dropped_points_);
        chain_.tracks.look(dropped_place_);
        chain_edited();
        dropped_lane_ = -1;
    }
#include "chain_screen.inc"
