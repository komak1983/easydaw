    // ---- Mode song (chain.hpp, decks.hpp): F4's middle page. Its places on the STEPs, A-D what the one chosen does; the passage from it
    // to the next (C or D pushed), heard over and over (PLAY) while it is set; its automations (F7). OK goes down into the morceau, F4 back up.
    static constexpr uint32_t kBarTicks = uint32_t(enaga::clock::sixteenth_ticks) * kSteps;
    enum ChainView : int { kChainGrid, kChainPass, kChainAutos };
    int autos_back_ = kChainGrid;                      // where F7 goes back to
    int chain_song_ = -1;                              // 0 to 15, then MODE SIMPLE's 4; its copies: slots chain_first() on
    int chain_view_ = kChainGrid, chain_at_ = 0;       // the place chosen
    int chain_side_ = 0;                               // the passage: 0 the end of this one, 1 the start of the next
    int chain_knob_ = 0;                               // turned last (CLR)
    uint32_t chain_turned_ = 0, chain_changed_ = 0;    // when; when it last changed (its file)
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
    uint16_t shapes_known_[kAllSlots] = {};   // each of its blocks' bars, 4 bits a block, 0 one that is off (look_bars; 0: not read yet, kNoShape: can't be)
    static constexpr uint16_t kNoShape = 0xffff;

    bool on_chain() const { return mode_ == kSongs && songs_page_ == 2; }
    bool on_list() const { return mode_ == kSongs && songs_page_ == 0; }   // F4's 64
    bool choosing_song() const { return songs_until_ && int32_t(songs_until_ - now_) > 0; }
    static constexpr int copies_of(int song) { return kChainFirst + (song < 0 || song >= kAllChains ? 0 : song) * kChainSlots; }   // (a song's first slot)
    int chain_first() const { return copies_of(chain_song_); }
    bool in_chain() const { return in_place_ >= 0; }
    chain::Place &place() { return chain_.places[chain_at_]; }
    int slot_of(const chain::Place &p) const { return p.slot ? chain_first() + p.slot - 1 : -1; }
    uint8_t own_number(int which) const { return uint8_t(which - chain_first() + 1); }   // one of its copies, as a place says it
    bool own(int which) const { return chain_song_ >= 0 && which >= chain_first() && which < chain_first() + kChainSlots; }
    // ---- its copies (simon, 25 Dec: a place never plays one of the 64 itself, and the same one at four places is four copies to vary).
    // Until one of them is changed, places doubled or pasted share one: nothing to load twice, and no seam between them. The first change made at one
    // of them gives it its own (split_open, before anything of it is written). ----
    bool copy_used(int which) const {
        const uint8_t n = own_number(which);
        return chain_.plays(n) || ((chain_can_undo_ || chain_can_redo_) && chain_was_.plays(n)) || which == slot() || which == bring_to_ || which == clip_song_ ||
               (desk_[other()] && desk_[other()]->slot == which);
    }
    int own_free() {                                   // a number no place has; one with nothing on the card first
        for (int left = 0; left < 2; left++) {
            int got = -1;
            for (int i = chain_first() + kChainSlots - 1; i >= chain_first(); i--) if (!copy_used(i) && (got < 0 || !has_song_[i] || has_song_[got])) got = i;
            if (got >= 0) return got;
            chain_can_undo_ = chain_can_redo_ = false; // (what FUNC + CLR would bring back holds the last ones)
        }
        return -1;
    }
    void copies_in() {                                 // chain_ just opened: what is known of its copies
        for (int i = 0; i < chain::kCopies; i++) {
            const chain::Copy &c = chain_.copies[i];
            const int which = chain_first() + i;
            has_song_[which] = c.there || chain_.plays(i + 1);
            copy_bytes(title_[which], c.title, kTitle + 1), mend_title(title_[which]);
            favourite_[which] = c.icon < kFavourites ? c.icon : uint8_t(0), tempos_[which] = c.tempo, rounds_[which] = c.rounds;
        }
    }
    void copies_out() {
        for (int i = 0; i < chain::kCopies; i++) {
            chain::Copy &c = chain_.copies[i];
            const int which = chain_first() + i;
            c.there = has_song_[which];
            copy_bytes(c.title, title_[which], kTitle + 1);
            c.icon = favourite_[which], c.tempo = tempos_[which], c.rounds = rounds_[which];
        }
    }
    void copy_known(int from, int to) {                // `to` is now that one, copied
        has_song_[to] = true;
        copy_bytes(title_[to], title_[from], kTitle + 1);
        favourite_[to] = from >= kSlots && from < kChainFirst ? uint8_t(0) : favourite_[from], tempos_[to] = from == slot() ? uint8_t(tempo_) : tempos_[from], rounds_[to] = rounds_[from], shapes_known_[to] = 0;
        chain_.copies[to - chain_first()].from = own(from) ? chain_.copies[from - chain_first()].from : from < kSlots ? uint8_t(from + 1) : from < kChainFirst ? uint8_t(from - kSlots + 1) : uint8_t(0);
    }
    // What a place plays, to read: the number in F4 of what it was copied from, a letter after it when the song has several copies of it that differ;
    // N1, N2: made here.
    void place_text(char *out, const chain::Place &p) const {
        if (!p.slot) { out[0] = '-', out[1] = 0; return; }
        const uint8_t from = chain_.copies[p.slot - 1].from;
        int rank = 0, all = 0;
        uint64_t seen = 0;
        for (const chain::Place &q : chain_.places) {
            if (!q.slot || chain_.copies[q.slot - 1].from != from || (seen >> (q.slot - 1) & 1u)) continue;
            seen |= uint64_t(1) << (q.slot - 1);
            if (q.slot == p.slot) rank = all;
            all++;
        }
        if (!from) { out[0] = 'N', label(out + 1, "", rank + 1, false); return; }
        label(out, "", from, false);
        if (all < 2) return;
        const int n = text_length(out);
        out[n] = char('A' + (rank < 26 ? rank : 25)), out[n + 1] = 0;
    }
    void chain_open(int which) {                       // a song, as last kept
        chain_store();
        chain_.notes = &song_notes_;
        chain_song_ = which;
        if (!order_give(which)) chain_.clear();
        chain_.mend();
        copies_in();
        lane_track_ = -1, pick_from_ = -1;
        chain_can_undo_ = chain_can_redo_ = false, chain_view_ = kChainGrid;
        chain_at_ = 0, chain_next_ = chain_jump_ = -1, chain_clip_ = -1;
        clean_at_ = 0, tidy_due_ = true;
    }
    // The open morceau is about to be written: played at other places too, it becomes this place's own first.
    bool splitting_ = false;
    void split_open() {
        if (splitting_ || filling_ || !own(slot())) return;
        const uint8_t n = own_number(slot());
        if (chain_.plays(n) < 2) return;
        int at = in_place_ >= 0 ? in_place_ : chain_on_ ? chain_place_ : left_place_ >= 0 ? left_place_ : chain_at_;
        for (int k = 0; k < chain::kPlaces && chain_.places[at].slot != n; k++) at = k;
        const int from = slot(), to = own_free();
        if (to < 0) return;
        splitting_ = true;
        const bool done = copy_slot(from, to, kSongFiles, int(sizeof kSongFiles / sizeof kSongFiles[0]), file_, sound_file_bytes());
        splitting_ = false;
        if (!done) { kept(false); return; }
        copy_known(from, to);
        const uint8_t own = own_number(to);
        chain_.places[at].slot = own;
        if (chain_was_.places[at].slot == n) chain_was_.places[at].slot = own, chain_was_.copies[own - 1] = chain_.copies[own - 1];
        else chain_can_undo_ = chain_can_redo_ = false;
        set_slot(to);
        deck_slot_[deck_at()] = to;
        if (chanson_slot_ == from) chanson_slot_ = to;
        chain_next_ = -1;
        chain_edited();
    }
    // The copies no place plays any more, off the card: stopped, everything written, a little a pass; then the sounds nothing plays (tidy_sons).
    int clean_at_ = 0;
    bool tidy_due_ = false, tidying_ = false;
    void clean_copies() {
        if (chain_song_ < 0 || bring_from_ >= 0 || copy_state_ != kNoCopy || quiet_from_ != 0) return;
        if (tidying_) { tidying_ = !tidy_some(); return; }
        for (; clean_at_ < kChainSlots; clean_at_++) {
            const int which = chain_first() + clean_at_;
            if (!has_song_[which] || copy_used(which)) continue;
            constexpr int files = int(sizeof kSongFiles / sizeof kSongFiles[0]);
            forget_slot(which, kSongFiles, files);
            const char *shapes[Shapes::kSounds];
            for (int i = 0; i < Shapes::kSounds; i++) shapes[i] = Shapes::file(i);
            forget_slot(which, shapes, Shapes::kSounds);
            has_song_[which] = false, title_[which][0] = 0, favourite_[which] = tempos_[which] = rounds_[which] = 0, shapes_known_[which] = 0;
            chain_unsaved_ = tidy_due_ = true;
            return;
        }
        if (tidy_due_) tidy_due_ = false, tidying_ = true, tidy_sons(chain_song_);
    }
    void chain_page() {                                // the page shown
        read_chain_names();
        const int its = slot() >= kChainFirst && !simple() ? (slot() - kChainFirst) / kChainSlots : -1;   // (the song whose copy is open)
        if (!chain_on_ && its >= 0 && its < kChains && its != chain_song_) chain_open(its);
        else if (chain_song_ < 0) chain_open(chain_last_);
        songs_until_ = 0;
        if (in_place_ >= 0) chain_at_ = in_place_;
        chain_step_ = song_held_ = -1;
        chain_view_ = kChainGrid;
        // (gone down from the passage's window: back to it, heard again if it was)
        if (const int a = pass_back_; a >= 0 && chain_.places[a].slot) {
            const int b = chain_.next(a, true);
            chain_at_ = a, chain_view_ = kChainPass, passage_seen_ = -1;
            if (chain_on_ && pass_heard_ && (chain_place_ == a || chain_place_ == b)) chain_heard_ = true, chain_first_ = a, chain_jump_ = -1;
        }
        pass_back_ = -1;
    }
    int song_place() const { return chain_on_ ? chain_place_ : in_place_; }   // (the S3 of the top: draw_place)
    // F4 again: out of the song's page. Playing, down into the morceau heard (as OK); stopped, the open one, at the place that has it.
    void chain_out() {
        pick_settle();
        if (chain_on_ && chain_place_ >= 0) { chain_heard_ = false, chain_view_ = kChainGrid, chain_at_ = chain_place_; chain_down(); return; }
        mode_ = kPlaying;
        if (!own(slot())) return;
        const uint8_t n = own_number(slot());
        int at = chain_at_;
        for (int k = 0; k < chain::kPlaces && chain_.places[at].slot != n; k++) at = k;
        if (chain_.places[at].slot == n) in_place_ = at, place_layers();
    }
    // Back up from a place: what was changed there is written while it is known which one it was (split_open).
    // (Music on and not in RAM yet: at STOP, so the place is kept, wherever the cursor goes.)
    int left_place_ = -1;
    void settle_place() {
        left_place_ = -1;
        if (!own(slot()) || (in_place_ < 0 && !chain_on_)) return;
        left_place_ = in_place_;
        settle_open(own_number(slot()));
    }
    int pass_back_ = -1;
    bool pass_heard_ = false;
    // VALUE turned there: only shown (simon, 26 Dec: nothing chosen while it turns; each notch wrote NOMS.BIN and opened a song). Opened once
    // the knob rests, or at once by a key or a pad, which then acts on the song shown.
    static constexpr uint32_t kSongRestMs = 500;
    int song_look_ = -1;
    uint32_t song_look_at_ = 0;
    int song_shown() const { return song_look_ >= 0 ? song_look_ : chain_song_; }
    void song_turned(int delta, int first, int count) {
        if (chain_on_ || ready_on_) { song_look_ = -1, show_text("STOP D'ABORD"); return; }
        if (choosing_song()) {
            pick_settle();
            if (bring_from_ >= 0) { show_text("COPIE..."); return; }
            song_look_ = first + (song_shown() - first + count + (delta > 0 ? 1 : -1)) % count, song_look_at_ = now_;
        }
        songs_until_ = now_ + 3000;                    // (the first notch shows them)
        if (songs_until_ == 0) songs_until_ = 1;
    }
    void song_settle() {
        const int to = song_look_;
        song_look_ = -1;
        if (to >= 0 && to != chain_song_) song_pick(to);
    }
    void song_pick(int which) {                        // another song: nothing of this one stays
        if (chain_on_ || ready_on_) { show_text("STOP D'ABORD"); return; }
        if (which != chain_song_) {
            pick_settle();
            if (bring_from_ >= 0) { show_text("COPIE..."); return; }
            const bool open = in_place_ >= 0;
            chain_leave();
            if (open) chain_rest();
            chain_open(which);
            if (which < kChains) chain_last_ = which; else kid_last_ = which - kChains;
            keep_small(kSmallSongs);
        }
        songs_until_ = now_ + 3000;
        if (songs_until_ == 0) songs_until_ = 1;
    }

    // ---- a morceau brought into the song: copied into a free number of it (the one it comes from is not touched), a file a pass, from the
    // card or as it is open; the place has it at once, what plays or opens it waits for the end. ----
    int bring_from_ = -1, bring_to_ = -1, bring_file_ = 0, bring_drop_ = -1;
    bool bring(int from, int at) {
        if (bring_from_ >= 0) { show_text("COPIE..."); return false; }
        if (!song_here(from)) { show_text("RIEN A COLLER"); return false; }
        const int to = own_free();
        if (to < 0) { show_text("SONG PLEINE"); return false; }
        chain_edit();
        copy_known(from, to);
        chain::Place &p = chain_.places[at];
        if (!p.slot) p = chain::Place();
        p.slot = own_number(to);
        chain_next_ = -1;
        bring_from_ = from, bring_to_ = to, bring_file_ = 0;
        unshelve(to);
        return true;
    }
    void watch_bring() {
        if (bring_drop_ >= 0 && !shelf_waits() && !chain_on_ && !ready_on_) { if (bring_drop_ != slot()) unshelve(bring_drop_); bring_drop_ = -1; }
        if (bring_from_ < 0 || copy_state_ != kNoCopy) return;
        const int from = bring_from_, to = bring_to_;
        const int got = shelve_step(from, bring_file_);
        if (got == 0) return;
        bool done = got > 0;
        if (done && from == slot()) stow();            // (what is not on the card yet)
        done = done && copy_slot(from, to, kSongFiles, int(sizeof kSongFiles / sizeof kSongFiles[0]), file_, sound_file_bytes());
        bring_from_ = bring_to_ = -1;
        if (from < kChainFirst) bring_drop_ = from;
        if (done) return;
        has_song_[to] = false;
        for (chain::Place &p : chain_.places) if (p.slot == own_number(to)) p.slot = 0;
        chain_edited();
        ready_on_ = false;
        show_text("MEMOIRE PLEINE");
    }
    // MORCEAU (A): one of the 64, or of the child's 32; copied once the hand is off the knob, or as another key is pushed.
    static constexpr uint32_t kPickMs = 600;
    int pick_from_ = -1, pick_at_ = 0;                 // chosen, not copied yet
    uint32_t pick_when_ = 0;
    int pick_first() const { return simple() ? kSlots : 0; }
    int origin(int at) const {                         // the one of F4 that place was copied from; -1: none
        const chain::Place &p = chain_.places[at];
        const int from = p.slot ? int(chain_.copies[p.slot - 1].from) : 0;
        return from ? pick_first() + from - 1 : -1;
    }
    bool picking() const { return pick_from_ >= 0 && pick_at_ == chain_at_; }
    void chain_choose(int delta) {
        if (bring_from_ >= 0) { show_text("COPIE..."); return; }
        const bool end = chain_.is_end(chain_at_);     // (there, left of the first morceau: the LOOP card)
        if (end && !picking() && (delta < 0 || chain_.loop)) { chain_round(delta < 0); return; }
        const int first = pick_first(), all = simple() ? kSimpleSlots : kSlots, now = picking() ? pick_from_ : origin(chain_at_);
        int k = now < 0 ? (delta > 0 ? -1 : all) : now - first;
        for (int left = delta > 0 ? delta : -delta; left > 0; left--) {
            int to = k;
            do to += delta > 0 ? 1 : -1; while (to >= 0 && to < all && !song_here(first + to));
            if (to < 0 && end) { pick_from_ = -1, chain_round(true); return; }
            if (to < 0 || to >= all) break;
            k = to;
        }
        if (k < 0 || k >= all) { show_text("AUCUN MORCEAU"); return; }
        pick_from_ = first + k, pick_at_ = chain_at_, pick_when_ = now_;
    }
    // The LOOP card, after the last place (simon, 26 Dec): from there the song goes on with the first one. Without it, it stops.
    void chain_round(bool on) {
        if (chain_.loop == (on ? 1 : 0)) return;
        chain_edit();
        chain_.loop = on;
    }
    void pick_settle() {
        const int from = pick_from_;
        pick_from_ = -1;
        if (from < 0) return;
        if (from != origin(pick_at_)) bring(from, pick_at_);
        else show_text("COPIE GARDEE");                // (gone and come back: what was changed in that copy stays)
    }
    void watch_pick() { if (pick_from_ >= 0 && (now_ - pick_when_ >= kPickMs || !on_chain() || pick_at_ != chain_at_)) pick_settle(); }
    void chain_edit() { chain_was_ = chain_, notes_was_.copy(song_notes_), chain_can_undo_ = true, chain_can_redo_ = false, cuts_undo_ = kCutsNone; chain_edited(); }   // (before a change that FUNC + CLR takes back)
    void chain_edited() { chain_unsaved_ = true, chain_changed_ = now_; }
    void chain_store() {                               // onto the card (stopped; else at STOP), and what F4 gives back from RAM
        if (!chain_unsaved_ || chain_song_ < 0) return;
        order_take(chain_song_);
        if (!orders_[chain_song_].head) { chain_changed_ = now_; return; }
        chain_unsaved_ = false, chain_kept_[chain_song_] = true;
        orders_due_ |= 1u << chain_song_;
        if (!song_clock_.running() && quiet_from_ == 0 && !shelf_waits()) orders_write();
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
        shapes_known_[slot()] = groove_.blocks_shape();
    }
    // How long the song is: the bars of the morceaux not opened yet, off their files (the lengths alone, read behind); stopped, a read a pass.
    enum LookBars : int { kBarsNone, kBarsSong, kBarsOwn, kBarsBlocks, kBarsBlock };
    int bars_ = kBarsNone, bars_which_ = -1, bars_block_ = 0;
    bool bars_waits_ = false;
    int32_t bars_got_ = 0;
    enaga::files::File bars_file_;
    alignas(4) uint8_t bars_head_[16];
    Groove::Bars bars_own_, bars_its_;
    void bars_done(int32_t r) { bars_got_ = r, bars_waits_ = false; }
    void bars_read(int then, uint32_t at, void *to, uint32_t bytes) {
        bars_ = then, bars_waits_ = true;
        if (bars_file_.size() < int32_t(at + bytes) || bars_file_.seek(at) < 0 || bars_file_.read<&EasyDaw::bars_done>(to, bytes, this) < 0) bars_done(-1);
    }
    void bars_are(uint16_t shape) {
        bars_file_.close();
        bars_ = kBarsNone;
        if (shapes_known_[bars_which_] == 0) shapes_known_[bars_which_] = shape;   // (else opened meanwhile)
    }
    void look_bars() {
        if (bars_waits_) return;
        const int32_t got = bars_got_;
        switch (bars_) {
        case kBarsNone:
            if (bring_from_ >= 0 || shelf_waits() || copy_state_ != kNoCopy || quiet_from_ != 0) return;
            for (const chain::Place &p : chain_.places) {
                bars_which_ = p.slot ? slot_of(p) : -1;
                if (bars_which_ < 0 || shapes_known_[bars_which_]) continue;
                if (open_slot_file(bars_which_, kSongFile, bars_file_) < 0) bars_are(kNoShape); else bars_read(kBarsSong, 0, bars_head_, 8);
                return;
            }
            return;
        case kBarsSong: {
            static_assert(offsetof(Song, version) == 4 && offsetof(Song, lengths) == offsetof(SongV23, lengths) && offsetof(Song, steps_per_bar) == offsetof(Song, lengths) + sizeof bars_own_.length);
            uint32_t version;
            __builtin_memcpy(&version, bars_head_ + 4, 4);
            if (got != 8 || version < 23 || version > kSongVersion) bars_are(kNoShape); else bars_read(kBarsOwn, offsetof(Song, lengths), &bars_own_, sizeof bars_own_);
            return;
        }
        case kBarsOwn:
            if (got != int32_t(sizeof bars_own_)) { bars_are(kNoShape); return; }
            if (open_slot_file(bars_which_, kBlocksFile, bars_file_) < 0) bars_are(uint16_t(bars_own_.bars())); else bars_read(kBarsBlocks, 0, bars_head_, sizeof bars_head_);   // (no blocks: that one alone)
            return;
        case kBarsBlocks:
            if (got != int32_t(sizeof bars_head_) || bars_head_[0] != 'B' || bars_head_[1] != 'L' || bars_head_[2] != 'O' || bars_head_[3] != 'C' || bars_head_[4] >= Groove::kBlocks) { bars_are(uint16_t(bars_own_.bars())); return; }
            bars_block_ = 0;
            bars_next(0);
            return;
        case kBarsBlock:
            if (got != int32_t(sizeof bars_its_)) { bars_are(kNoShape); return; }
            bars_next(bars_shape_ | uint32_t(bars_its_.bars()) << 4 * bars_block_++);
            return;
        }
    }
    uint32_t bars_shape_ = 0;
    void bars_next(uint32_t shape) {                   // the next block that is on (the one it was left on is the song file's)
        for (; bars_block_ < Groove::kBlocks; bars_block_++) {
            if (!(bars_head_[5] >> bars_block_ & 1)) continue;
            if (bars_block_ == bars_head_[4]) { shape |= uint32_t(bars_own_.bars()) << 4 * bars_block_; continue; }
            bars_shape_ = shape;
            bars_read(kBarsBlock, 16 + uint32_t(bars_block_) * ((uint32_t(bars_file_.size()) - 16) / Groove::kBlocks) + Groove::Bars::kAt, &bars_its_, sizeof bars_its_);
            return;
        }
        bars_are(shape ? uint16_t(shape) : uint16_t(bars_own_.bars()));
    }
    int place_bars(int at) const {                     // once through, less the blocks cut there; 0: not known
        const uint16_t shape = shapes_known_[slot_of(chain_.places[at])];
        if (shape == 0 || shape == kNoShape) return 0;
        int all = 0, heard = 0;
        for (int b = 0; b < Groove::kBlocks; b++) { const int bars = shape >> 4 * b & 15; all += bars, heard += chain_.places[at].blocks >> b & 1 ? 0 : bars; }
        return heard ? heard : all;
    }
    // The whole song (LOOP: one round), FOIS and the TEMPO lines counted, in ms; -1: something in it not known. Its last tail comes over.
    int song_ms() const {
        float all = 0.0f;
        for (int at = 0; at < chain::kPlaces; at++) {
            const chain::Place &p = chain_.places[at];
            if (!p.slot) continue;
            const int bars = place_bars(at) * p.times, own = tempos_[slot_of(p)];
            if (bars == 0 || own < kTempoMin) return -1;
            const int held = chain_.held(chain::kTempo, at), parts = chain_.has_auto(chain::kTempo, at) ? 4 * chain::kPoints : 1;
            for (int k = 0; k < parts; k++) {
                bool none;
                const float t = float(own) + chain::lane_at(chain_.autos[chain::kTempo][at], (float(k) + 0.5f) / float(parts), held, true, &none);
                all += float(bars) / float(parts) * 240000.0f / (t < float(kTempoMin) ? float(kTempoMin) : t > float(kTempoMax) ? float(kTempoMax) : t);
            }
        }
        return int(all * (simple() ? 2.0f : 1.0f));    // (MODE SIMPLE: the clock at half the tempo said)
    }
    bool song_time(char *text) const {                 // "3:05"; false: not known (or nothing in it)
        const int ms = song_ms(), s = (ms + 500) / 1000;
        if (ms <= 0) return false;
        label(text, "", s / 60, false);
        int n = text_length(text);
        text[n++] = ':', text[n++] = char('0' + s % 60 / 10), text[n++] = char('0' + s % 10), text[n] = 0;
        return true;
    }
    uint32_t chain_ticks(const Groove &g, int at) const { return uint32_t(g.round_bars()) * kBarTicks * chain_.places[at].times; }
    chain::Playing playing_of(const Groove &g, int at, int prev) const {
        chain::Playing p;
        p.chain = &chain_, p.place = at, p.prev = prev, p.bar = kBarTicks;
        p.ticks = chain_ticks(g, at);
        p.tempo = chain_.held(chain::kTempo, at);
        return p;
    }
    void place_layers() {                              // stopped in a place: its blocks; the rest is the morceau's own (simon)
        groove_.set_over(chain::Over());
        groove_.set_place_blocks(in_place_ >= 0 ? chain_.places[in_place_].blocks : 0);
    }

    // ---- making ready: the songs it needs in RAM, the first one open, the next in the other groove; a little a pass ----
    enum ChainThen : int { kThenNothing, kThenSong, kThenPassage, kThenExport };
    bool ready_on_ = false;
    int ready_then_ = kThenNothing, ready_a_ = -1, ready_b_ = -1, ready_part_ = 0, ready_file_ = 0, ready_place_ = 0;
    void make_ready(int a, int b, int then) { ready_on_ = true, ready_a_ = a, ready_b_ = b, ready_then_ = then, ready_part_ = 0, ready_file_ = ready_place_ = 0; }
    void ready_no(const char *why) { ready_on_ = false; show_text(why); }
    // One more file of it onto the shelf (`file`: the next one). 1: all there; -1: no memory.
    int shelve_step(int which, int &file) {
        if (shelved(which)) { file = 0; return 1; }
        constexpr int files = int(sizeof kSongFiles / sizeof kSongFiles[0]), all = files + Shapes::kSounds;
        if (file == 0) { unshelve(which); if (which >= kChainFirst && !shelve_file(which, "SONS.TXT")) return -1; }
        const char *const name = file < files ? kSongFiles[file] : Shapes::file(file - files);
        if (!shelve_file(which, name)) { unshelve(which); file = 0; return -1; }
        if (++file < all) return 0;
        file = 0;
        shelve_done(which);
        return 1;
    }
    void shelve_some(int which) { if (shelve_step(which, ready_file_) < 0) ready_no("MEMOIRE PLEINE"); }
    void ready_step() {
        if (song_clock_.running()) { ready_on_ = false; return; }
        if (bring_from_ >= 0) return;                  // (a copy under way first)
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
            const bool song = ready_then_ == kThenSong || ready_then_ == kThenExport;
            const int all = song ? chain::kPlaces : 2;
            while (ready_place_ < all) {
                const int at = song ? ready_place_ : ready_place_ == 0 ? ready_a_ : ready_b_;
                const int which = at < 0 ? -1 : slot_of(chain_.places[at]);
                if (which < 0 || (shelved(which) && pitch_some(which, 0))) { ready_place_++; continue; }
                if (shelved(which)) pitch_some(which, 250); else shelve_some(which);   // (40 ms of it a pass)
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
            // (their sounds from the card, CHANSON: there before the first step)
            if (stems_.loading() || stems_of_[other()].loading()) {
                if (ready_then_ != kThenNothing) show_value("CHARGE %", stems_.loading() ? stems_.percent() : stems_of_[other()].percent(), false);
                break;
            }
            if (chanson_ready_ && !chanson_player_.ready()) break;
            if (ready_then_ == kThenExport && song_export_waits()) break;
            ready_on_ = false;
            if (ready_then_ == kThenSong) chain_go(ready_a_, false);
            else if (ready_then_ == kThenPassage) chain_go(ready_a_, true);
            else if (ready_then_ == kThenExport) song_export_go(ready_a_);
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
    // What is heard of one side in the passage's window: how it ends or begins (its last 4 bars, its first 4, when it is longer), and a bar more.
    static uint32_t heard_ticks(int length, uint32_t all) {
        const uint32_t over = chain::over_of(length, all, kBarTicks);
        return ((over < 4 * kBarTicks ? over : 4 * kBarTicks) + 2 * kBarTicks - 1) / kBarTicks * kBarTicks;
    }
    uint32_t passage_from(int at) const {              // the passage heard: a bar, then what of it changes, to the end
        const uint32_t all = chain_ticks(at == chain_place_ || slot_of(chain_.places[at]) == slot() ? groove_ : decks_.groove[other()], at);
        const uint32_t heard = heard_ticks(chain_.places[at].length, all);
        return heard < all ? all - heard : 0;
    }
    void chain_play() {                                // PLAY on that page
        pick_settle();
        if (ready_on_) return;
        const bool passage = chain_view_ == kChainPass;
        if (song_clock_.running() && chain_on_ && !passage && !chain_heard_) {
            if (live_armed_ && export_state_ == 0) begin_live(true);
            song_all_heard();
            return;
        }
        if (export_state_ != 0) { show_text("EXPORT EN COURS"); return; }
        if (song_clock_.running()) {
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
        chain_on_ = true, chain_held_ = false, chain_enter_ = false, notes_taken_ = false, note_seen_ = 0;
        chain_place_ = a, chain_next_ = ready_b_, chain_jump_ = -1, chain_armed_ = 0;
        in_place_ = -1, chain_rest_at_ = 0;
        chain_changes_ = decks_.changes();
        rec_lanes_ = 0, rec_cuts_ = 0, cuts_undo_ = kCutsNone;
        for (SongHand &h : song_hand_) h = SongHand();
        tempo_go_ = SongHand();
        song_last_ = -1;                               // (nothing turned yet: nothing to say)
        groove_.set_place_blocks(chain_.places[a].blocks);
        for (song_dose(); groove_.dose_waits();) groove_.settle_some();   // (as this place has them, from its first note)
        groove_.dose_now();
        groove_.reset_playhead();
        chain::Playing p = playing_of(groove_, a, -1);
        const uint32_t from = heard ? passage_from(a) : 0;
        decks_.begin_with(p, from);
        groove_.start_at(int(from / kBarTicks));
        chain_offset_ = chain::tempo_at(p, from);
        enaga::clock::set_tempo(clock_tempo());
        if (live_armed_ && !heard && export_state_ == 0) begin_live(true);
        if (export_song_) song_clock_.drive(true); else song_clock_.start();
    }
    // STOP, or the song's end.
    void chain_ended() {
        notes_up_all(), notes_taken_ = false;
        if (!chain_on_) return;
        chain_on_ = chain_heard_ = chain_held_ = chain_enter_ = false;
        chain_jump_ = chain_place_ = song_track_ = solo_ = -1;
        amp_hand_ = -1, amp_rec_ = false;
        if (!notes_here()) for (uint8_t &o : song_octave_) o = 0;   // (the notes' page: what it shows stays)
        groove_.set_dose(amplitude_);                  // (the morceau's own again)
        chain_offset_ = 0.0f;
        decks_.cancel();
        enaga::clock::set_tempo(clock_tempo());
        chain_rest_at_ = now_ + 1500;                  // (its volume stays where it is while its last notes end)
    }
    void chain_rest() {                                // stopped: the morceau open sounds as itself again
        if (chain_rest_at_ == 0 || live_tail_) return;   // (recorded: once its tails are over)
        chain_rest_at_ = 0;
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
    // Gone down into the morceau: it goes round, and until a take begun there is over and in place (the takes know one groove).
    bool chain_hold() const { return (mode_ != kSongs && !(mode_ == kHelp && help_back_ == kSongs)) || (chain_held_ && (takes_.working() || keeping_)); }
    // The song plays and goes on to the next one: nothing is recorded into a morceau that may leave. false: it goes round, held there.
    bool song_moves() const { return chain_on_ && !(chain_held_ && chain_hold() && decks_.changes() == chain_changes_); }
    void watch_chain() {
        if (song_look_ >= 0 && now_ - song_look_at_ >= kSongRestMs) song_settle();
        if (!song_clock_.running()) {
            if (chain_on_) chain_ended();              // (STOP)
            if (chain_rest_at_ && int32_t(now_ - chain_rest_at_) >= 0) chain_rest();
            takes_.follow(&groove_);
            if (keeper_.pending() && own(slot())) tidy_due_ = true;   // (the sound it had may be nobody's now)
            if (keeper_.pending() && shelved(slot()) && copy_state_ == kNoCopy) stow();
            if (shelf_waits() && !shelf_failed_ && quiet_from_ == 0) { if (!shelf_write()) shelf_failed_ = true, kept(false); return; }
            if (chain_unsaved_ && now_ - chain_changed_ > 1000 && quiet_from_ == 0) chain_store();
            if (orders_due_ && quiet_from_ == 0) orders_write();
            if (chain_free_ && !shelf_waits() && !ready_on_ && go_slot_ < 0) {
                chain_free_ = false;
                clear_shelf();
                deck_ok_[0] = deck_ok_[1] = false;
            }
            if (!chain_unsaved_ && !orders_due_ && !ready_on_ && !shelf_waits() && !keeper_.pending() && go_slot_ < 0 && quiet_from_ == 0) clean_copies();
            if (on_chain()) morceau_seen(), look_passage(), look_lanes(), look_bars();
        } else {
            shelf_failed_ = false;
            if (tidying_) tidy_stop(), tidying_ = false, tidy_due_ = true;
        }
        watch_pick(), watch_bring(), watch_share(), watch_solo(), song_octaves();
        if (ready_on_) { ready_step(); return; }
        if (chain_on_) chain_follow();
    }
    bool shelf_failed_ = false;
    float chain_offset_ = 0.0f;                        // TEMPO, over the morceau's own
    void chain_follow() {
        const uint32_t at = decks_.own(song_clock_.state().position);
        if (decks_.changes() != chain_changes_) return;    // (it has just passed: watch_decks)
        chain::Playing p = decks_.playing();
        if (!p.chain || chain_place_ < 0) return;
        song_dose();
        const float offset = chain::tempo_at(p, at);
        if (offset - chain_offset_ > 0.05f || chain_offset_ - offset > 0.05f) chain_offset_ = offset, enaga::clock::set_tempo(clock_tempo());
        const uint32_t all = chain_ticks(groove_, chain_place_), round = all / chain_.places[chain_place_].times;
        p.place = chain_place_;
        p.tempo = chain_.held(chain::kTempo, chain_place_);
        if (chain_hold()) {
            decks_.cancel();
            chain_armed_ = 0, chain_held_ = true;
            takes_.follow(&groove_);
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
        int next = chain_heard_ ? (chain_place_ == chain_first_ ? chain_.next(chain_first_, true) : chain_first_) : chain_jump_ >= 0 ? chain_jump_ : chain_.next(chain_place_, goes_round());
        if (next >= 0 && !chain_.places[next].slot) next = -1;
        uint32_t end = uint32_t(p.from + int32_t(all));
        if (chain_heard_ && chain_place_ != chain_first_) {   // (the start of the next one: as long as the passage, a bar more)
            const uint32_t heard = heard_ticks(chain_.places[chain_place_].enter_over, all);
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
        const bool same = next >= 0 && slot_of(chain_.places[next]) == slot();
        const bool here = same && !(chain_heard_ && next == chain_first_) && chain_.places[next].blocks == chain_.places[chain_place_].blocks;   // (the same morceau again: it goes on, no seam)
        const bool there = next < 0 || here || (chain_next_ == next && other_has(slot_of(chain_.places[next])) && !stems_of_[other()].loading());   // (its sounds still on their way from the card: this one goes round once more)
        if (decks_.armed() && (!there || chain_armed_ != end)) decks_.cancel();
        if (decks_.changes() != chain_changes_) return;    // (it has just passed: watch_decks)
        decks_.set_playing(p);
        if (next < 0) {
            if (int32_t(at - end) >= 0) {              // the end
                end_live();
                song_clock_.stop();
                groove_.reset_playhead();
                recording_ = false;
                keep_later(true);
                chain_ended();
                chain_at_ = chain_.next(-1, false) < 0 ? 0 : chain_.next(-1, false);
            }
            return;
        }
        if (here) {
            if (!decks_.armed() && end - at >= 10) {
                chain::Playing n = playing_of(groove_, next, chain_place_);
                n.from = int32_t(end);
                chain_next_ = next;
                decks_.arm_here(end, n);
                chain_armed_ = end;
            }
            fill_after(next);
            return;
        }
        // (the pitches of its sounds, if one changed since they were worked out: while the tail rings)
        const bool heard = other_has(slot_of(chain_.places[next])) || pitch_some(slot_of(chain_.places[next]), 4);
        if (decks_.leaving()) {                        // (its tail as long as there is time for it: 1.2 s to fill, 0.4 s to pass)
            const float need = (other_has(slot_of(chain_.places[next])) ? 0.4f : 1.2f) * clock_tempo() * float(kBarTicks) / 240.0f;
            if (float(end - at) < need) decks_.let_go();
            return;
        }
        if (!heard) return;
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
        decks_.arm(end, again || (!chain_heard_ || chain_place_ == chain_first_ ? chain_.places[chain_place_].pass == chain::kNet : false), mine, its, n, from, same);
        chain_armed_ = end;
    }
    // The same morceau comes next: the one after it is made ready meanwhile (that place may be short).
    void fill_after(int next) {
        if (decks_.leaving() || chain_heard_) return;
        for (int k = 0, q = next; k < chain::kPlaces; k++) {
            q = chain_.next(q, goes_round());
            if (q < 0) return;
            const int which = slot_of(chain_.places[q]);
            if (which == slot()) continue;
            if (!other_has(which) && shelved(which)) fill_next(which);
            return;
        }
    }
    // A morceau put in the song while it plays: read from the card now, a file a pass.
    void ready_missing(int which) {
        if (which == bring_to_) return;                // (its copy is not done)
        shelve_some(which);
        chain_next_ = -1;
    }
    uint32_t chain_changes_ = 0;
    // Passed just as the song was being changed (chain_next_ forgotten then): the place of what is on air.
    int place_on_air() const {
        const int p = decks_.playing().place;
        if (p >= 0 && p < chain::kPlaces && slot_of(chain_.places[p]) == slot()) return p;
        for (int k = 0; k < chain::kPlaces; k++) if (chain_.places[k].slot && slot_of(chain_.places[k]) == slot()) return k;
        return p >= 0 && p < chain::kPlaces ? p : 0;
    }
    void chain_passed(bool same = false) {                              // the next one has taken over (watch_decks)
        chain_changes_ = decks_.changes();
        if (!chain_on_) return;
        const int was = chain_place_;
        chain_place_ = chain_next_ >= 0 ? chain_next_ : place_on_air(), chain_next_ = -1, chain_armed_ = 0;
        if (chain_jump_ == chain_place_) chain_jump_ = -1;
        if (!chain_heard_ && chain_at_ == was && chain_step_ < 0) chain_at_ = chain_place_;   // (the screen follows, unless the hand is elsewhere)
        lanes_go_on(chain_place_ > was);
        if (amp_rec_ && recording_ && chain_place_ > was) chain_.places[chain_place_].set_amplitude(amp_hand_), chain_edited();
        notes_passed(same);
        chain_offset_ = chain::tempo_at(decks_.playing(), decks_.own(song_clock_.state().position));
        song_octaves();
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
    // ---- the keys ----
    void chain_down() {                                // OK: into the morceau
        pick_settle();
        const int which = slot_of(chain_.places[chain_at_]);
        if (which < 0) return;
        chain_step_ = -1;
        if (chain_on_) {
            if (chain_heard_ || chain_at_ != chain_place_) {   // (the passage's window: pass_down)
                if (chain_heard_) return;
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
        song_rec(false);
        song_held_ = -1;
        mode_ = simple() ? kPlaying : kOverview, bank_ = -1, clr_bank_ = -1;
        track_ = kDrums;
    }
    // OK in the passage's window: down into the side chosen; F4 comes back to the window.
    void pass_down() {
        const int a = chain_heard_ && chain_first_ >= 0 ? chain_first_ : chain_at_, b = chain_.next(a, true);
        pass_back_ = a, pass_heard_ = chain_heard_;
        chain_heard_ = false;
        chain_view_ = kChainGrid;
        chain_at_ = chain_side_ && b >= 0 ? b : a;
        chain_down();
        if (chain_on_ && chain_enter_) chain_view_ = kChainPass;   // (there once it plays)
    }
    bool go_enter_ = false;
    // OK on a place with nothing: a new morceau, the song's own, at the tempo of the one before.
    void chain_new() {
        if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
        const int free = own_free();
        if (free < 0) { show_text("SONG PLEINE"); return; }
        int before = chain_.before(chain_at_, false);
        const int tempo = before >= 0 && tempos_[slot_of(chain_.places[before])] >= kTempoMin ? tempos_[slot_of(chain_.places[before])] : tempo_;
        chain_edit();
        place() = chain::Place();
        place().slot = own_number(free);
        delete_files(free);                            // (whatever was left of an older copy)
        chain_.copies[free - chain_first()] = chain::Copy();
        title_[free][0] = 0, favourite_[free] = 0, tempos_[free] = uint8_t(tempo);
        has_song_[free] = true;
        keep_song();
        new_tempo_ = tempo;
        chain_down();
        show_text("NOUVEAU MORCEAU");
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
    // F7: what the song does all along (again: back); held, one place's own, as the AUTOMATIONS of a morceau: 8 lines, OK opens one, VALUE draws it again.
    int song_lines_ = 0;                               // 0 all along, 1 the place's 8 lines, 2 the line chosen (lane_track_), one by one (chain_knob_)
    static constexpr int kSongRows = chain::kKnobs + 1, kSongExtra = chain::kKnobs;   // (the last: the track's cuts, or the song's TEMPO)
    void chain_autos_key(bool held) {
        pick_settle();
        if (chain_knob_ == kSongExtra) chain_knob_ = 0;
        if (chain_view_ == kChainAutos && (!held || song_lines_)) { chain_view_ = autos_back_, song_lines_ = 0, lane_track_ = -1; return; }
        if (chain_view_ != kChainAutos) autos_back_ = chain_view_, chain_view_ = kChainAutos, lane_track_ = song_plays() ? song_track_ : -1;   // (the lines of what the knobs set; from the passage's window: it goes on, F7 again comes back to it)
        song_lines_ = held;
        if (!held) return;
        show_until_ = 0;
        if (song_plays()) chain_at_ = chain_place_;
        else if (!place().slot && !chain_.empty()) chain_at_ = chain_.next(chain_at_, true);
    }
    int song_line() const { for (int i = 0; i < kTrackCount; i++) if (kTrackOrder[i] == lane_track_) return i; return kSongLine; }
    bool song_lines_key(int key) {                     // the arrows and OK there
        amp_last_ = false;
        switch (key) {
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN: {
            const int by = key == ENAGA_KEY_UP ? -1 : 1;
            if (song_lines_ == 2) { chain_knob_ = (chain_knob_ + by + kSongRows) % kSongRows; return true; }
            const int i = (song_line() + by + kSongLine + 1) % (kSongLine + 1);
            lane_track_ = i == kSongLine ? -1 : int(kTrackOrder[i]);
            return true;
        }
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT: {   // the place before, the next one
            const int to = key == ENAGA_KEY_LEFT ? chain_.before(chain_at_, true) : chain_.next(chain_at_, true);
            if (to >= 0) chain_at_ = to;
            return true;
        }
        case ENAGA_KEY_OK:
            if (!place().slot) { show_text("PLACE VIDE"); return true; }
            song_lines_ = 3 - song_lines_, chain_knob_ = 0;
            for (int r = kSongRows - 1; r >= 0 && song_lines_ == 2; r--) if (song_row_any(lane_owner(), r, chain_at_)) chain_knob_ = r;   // (the first that moves)
            return true;
        default: return false;
        }
    }
    bool song_row_any(int owner, int row, int at) const {
        if (row < kSongExtra) return chain_.tracks.used[at] >> (owner * chain::kKnobs + row) & 1u;
        return owner < kTrackCount ? chain_.tracks.has_cuts(at, uint8_t(1u << owner)) : chain_.has_auto(chain::kTempo, at);
    }
    // VALUE on a line opened: the curve chosen drawn again where the song is, REC on. Let go, what it had goes on (hand_back).
    void song_draw_turn(int delta) {
        if (!recording_ || !song_plays()) { show_text("REC+PLAY, PUIS VALUE"); return; }
        if (chain_at_ != chain_place_) { show_text("UNE AUTRE PLACE JOUE"); return; }
        if (chain_knob_ < kSongExtra) song_turn(lane_owner(), chain_knob_, delta);
        else if (lane_track_ < 0) chain_tempo_turn(delta);
        else if (groove_.silent(lane_track_) != (delta < 0)) song_cut_here(lane_track_, delta < 0);   // (left cut, right heard)
    }
    // What STEP, passage and grid do not decide alone: true if the key was the song's.
    bool chain_key(int key, bool down) {
        if (down) pick_settle();
        if (chain_view_ == kChainAutos && !song_lines_ && !func_ && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)) {   // F7's two tabs
            if (down) notes_tab_ = !notes_tab_, note_key_ = kNoNote, note_bar_ = 0, note_seen_ = 0, note_step_ = -1;
            return true;
        }
        if (notes_here() && notes_key(key, down)) return true;
        if (choosing_song() && key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { if (down) song_pick(key - ENAGA_KEY_STEP1), songs_until_ = 0; return true; }
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { chain_place_key(key - ENAGA_KEY_STEP1, down); return true; }
        if (key == ENAGA_KEY_PUSH_VALUE && !func_) { if (down) { songs_until_ = 0; if (amp_here()) amp_push(); else write_chain(); } return true; }
        if (down && choosing_song()) songs_until_ = 0;
        if (key == ENAGA_KEY_PUSH_A && chain_view_ == kChainGrid && !song_plays()) return true;   // (A turned chooses, OK opens)
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) {
            if (down || key_long_[key] || key_turned_[key - ENAGA_KEY_PUSH_A]) return true;
            if (chain_view_ == kChainAutos) return true;
            pass_back_ = -1;
            chain_view_ = chain_view_ == kChainPass ? kChainGrid : place().slot ? kChainPass : kChainGrid;   // its passage (again: the places)
            passage_seen_ = -1, chain_turned_ = 0;
            if (chain_view_ != kChainPass) chain_stop_hearing();
            return true;
        }
        if (key == ENAGA_KEY_CLR && !func_) { chain_clr(down); return true; }
        if (!down) return false;
        if ((key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT) && song_plays()) { if (!func_) song_octave_key(key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1); return true; }
        if (key == ENAGA_KEY_F5 && !func_) { chain_play(); return true; }
        if (key == ENAGA_KEY_F6 && !song_clock_.running()) {
            if (ready_on_) { ready_on_ = false; show_text(ready_then_ == kThenExport ? "PAS EXPORTE" : "PLAY ANNULE"); return true; }
            chain_at_ = chain_.next(-1, false) < 0 ? 0 : chain_.next(-1, false);   // (STOP again: back to the first)
            return false;
        }
        if (func_) {
            const int at = chain_at_;
            switch (key) {
            case ENAGA_KEY_UP:
                if (!place().slot) { show_text("RIEN A COPIER"); return true; }
                clip_morceau_ = false, chain_clip_ = at, chain_clip_song_ = chain_song_, clip_song_ = slot_of(place());   // (pasted in F4's list: that copy, back among the 64)
                show_value("PLACE COPIEE", at + 1, false); return true;
            case ENAGA_KEY_DOWN:
                if (clip_morceau_ && clip_song_ >= 0) { chain_bring_clip(); return true; }
                place_paste(at);
                return true;
            case ENAGA_KEY_LEFT: case ENAGA_KEY_SELECT_LEFT:
            case ENAGA_KEY_RIGHT: case ENAGA_KEY_SELECT_RIGHT:
                place_double(at, key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_SELECT_RIGHT);
                return true;
            case ENAGA_KEY_CLR: chain_undo(-1); return true;
            case ENAGA_KEY_OK: chain_undo(1); return true;
            default: return false;
            }
        }
        if (song_lines_ && chain_view_ == kChainAutos && song_lines_key(key)) return true;
        switch (key) {
        case ENAGA_KEY_LEFT: case ENAGA_KEY_RIGHT:
            if (chain_view_ == kChainPass) chain_side_ = key == ENAGA_KEY_RIGHT ? 1 : 0;
            else chain_moved(key == ENAGA_KEY_RIGHT ? 1 : -1);
            return true;
        case ENAGA_KEY_UP: case ENAGA_KEY_DOWN:
            if (chain_view_ == kChainGrid && song_plays()) song_line_move(key == ENAGA_KEY_UP ? -1 : 1);   // (as GLOBAL's lines)
            else if (chain_view_ == kChainGrid) chain_moved(key == ENAGA_KEY_UP ? -8 : 8);
            else {                                     // the passage before, the next one
                const int to = key == ENAGA_KEY_UP ? chain_.before(chain_at_, true) : chain_.next(chain_at_, true);
                if (to >= 0 && !(chain_on_ && chain_heard_)) chain_at_ = to;
            }
            return true;
        case ENAGA_KEY_OK:
            if (chain_view_ == kChainPass && place().slot) { pass_down(); return true; }
            pass_back_ = -1;
            if (place().slot) chain_down(); else chain_new();
            return true;
        default: return false;
        }
    }
    int chain_clip_ = -1, chain_clip_song_ = -1;
    bool clip_morceau_ = false;                        // FUNC + UP was last on a morceau (the lists), not on a place
    void chain_bring_clip() {                          // FUNC + DOWN with a morceau copied from a list: into the song, at this place
        if (chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        if (bring(clip_song_, chain_at_)) show_value(morceau_word(), slot_number(bring_from_), false);
    }
    void place_paste(int at) {
        if (chain_clip_ < 0 || chain_clip_song_ != chain_song_ || !chain_.places[chain_clip_].slot) { show_text("RIEN A COLLER"); return; }
        if (chain_on_ && at == chain_place_ && chain_.places[at].slot != chain_.places[chain_clip_].slot) { show_text("ELLE JOUE"); return; }
        if (!settle_open(chain_.places[chain_clip_].slot)) { share_later(kSharePaste, at); return; }
        chain_edit();
        chain_.copy(chain_clip_, at);
        chain_next_ = -1;
        show_value("PLACE COLLEE", at + 1, false);
    }
    void place_double(int at, bool after) {            // beside it: the others make room
        if (!chain_.places[at].slot) { show_text("RIEN A COLLER"); return; }
        const int to = after ? at + 1 : at, from = after ? at : at + 1;
        if (to >= chain::kPlaces || chain_.places[chain::kPlaces - 1].slot) { show_text("SONG PLEINE"); return; }
        if (!settle_open(chain_.places[at].slot)) { share_later(after ? kShareAfter : kShareBefore, at); return; }
        chain_edit();
        chain_.put_in(to);
        chain_.copy(from, to);
        places_moved(to, 1);
        chain_at_ = to;
        show_value("PLACE DOUBLEE", to + 1, false);
    }
    // That copy is about to be shared: what was changed in it, open, is in it first. false: not yet, the music plays and it is not in RAM.
    bool settle_open(uint8_t copy) {
        if (slot() != chain_first() + copy - 1) return true;
        if (shelved(slot())) stow();
        else if (song_clock_.running()) return false;
        else keep_song();
        return true;
    }
    // Pasted or doubled while it plays (simon, 26 Dec: a new morceau lost its notes to its copy): its files into RAM first, one a pass, then the
    // copy; the card has it all at STOP. No room for it: no copy, and it is said.
    enum Share : int { kShareNone, kSharePaste, kShareBefore, kShareAfter };
    int share_ = kShareNone, share_at_ = 0, share_slot_ = -1, share_song_ = -1, share_file_ = 0;
    void share_later(int what, int at) {
        if (share_ != kShareNone) { show_text("COPIE..."); return; }
        share_ = what, share_at_ = at, share_slot_ = slot(), share_song_ = chain_song_, share_file_ = 0;
        show_text("COPIE...");
    }
    void watch_share() {
        if (share_ == kShareNone || bring_from_ >= 0 || copy_state_ != kNoCopy) return;
        const int what = share_;
        if (slot() != share_slot_ || chain_song_ != share_song_) { share_ = kShareNone; return; }   // (left meanwhile: nothing is copied)
        if (song_clock_.running()) {                   // (stopped meanwhile: straight to the card)
            const int got = shelve_step(share_slot_, share_file_);
            if (got == 0) return;
            if (got < 0) { share_ = kShareNone; show_text("STOP D'ABORD"); return; }
        } else if (share_file_ > 0 && !shelved(share_slot_)) unshelve(share_slot_);   // (half read)
        share_ = kShareNone;
        if (what == kSharePaste) place_paste(share_at_); else place_double(share_at_, what == kShareAfter);
    }
    void delete_files(int which) {
        forget_slot(which, kSongFiles, int(sizeof kSongFiles / sizeof kSongFiles[0]));
        for (int i = 0; i < Shapes::kSounds; i++) { const char *const name = Shapes::file(i); forget_slot(which, &name, 1); }
    }
    void chain_stop_hearing() {                        // the passage window left: the song goes on from there
        if (!chain_heard_) return;
        chain_heard_ = false;
        if (chain_place_ >= 0) chain_at_ = chain_place_;
    }
    void places_moved(int from, int by) {              // the numbers kept follow their places
        for (int *k : {&chain_place_, &chain_jump_, &in_place_, &left_place_, &share_at_, &chain_clip_, &chain_first_}) if (*k >= from) *k += by;
        chain_next_ = -1;
    }
    void chain_undo(int by) {                          // FUNC + CLR, FUNC + OK: one change back, or that one again
        if (cuts_undo_ == (by < 0 ? kCutsGone : kCutsBack) && cuts_swap(by)) return;
        const auto same_playing = [&] { return !chain_on_ || chain_place_ < 0 || (chain_was_.places[chain_place_].slot == chain_.places[chain_place_].slot); };
        if (by < 0 ? !chain_can_undo_ : !chain_can_redo_) { show_text(by < 0 ? "RIEN A ANNULER" : "RIEN A REFAIRE"); return; }
        if (!same_playing()) { show_text("STOP D'ABORD"); return; }
        chain_undone_ = chain_, chain_ = chain_was_, chain_was_ = chain_undone_;
        if (amp_rec_) amp_hand_ = -1, amp_rec_ = false;
        song_notes_.swap(notes_was_);
        note_key_ = kNoNote;
        for (auto &rows : note_hand_) for (NoteHand &h : rows) h.on = false;
        for (SongHand &h : song_hand_) h.point = -1, h.until = 0;
        tempo_go_.point = -1, tempo_go_.until = 0;
        chain_can_undo_ = by > 0, chain_can_redo_ = by < 0;
        chain_edited();
        chain_next_ = -1;
        if (rec_cuts_ && recording_ && song_plays()) hold_cuts();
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
        if (notes_here()) { if (song_notes_.any(chain_at_)) ask(kAskPlaceNotes); else show_text("PAS DE NOTE ICI"); return; }
        if (chain_view_ == kChainAutos) { if (song_lines_ == 1 ? chain_.any_auto(chain_at_) : chain_lanes_any()) ask(kAskPlaceAutos); else show_text("PAS D'AUTOMATION ICI"); }
        else if (chain_view_ == kChainPass) ask(kAskPassage);
        else if (!chain_.empty()) ask(kAskChain);
        else show_text("RIEN A EFFACER");
    }
    // A STEP and CLR: that place as made, its morceau stays: what this view shows of it.
    void chain_clr_step() {
        chain_step_used_ = true;
        if (!place().slot) { show_text("PLACE VIDE"); return; }
        if (chain_view_ == kChainAutos && !(song_lines_ == 1 ? chain_.any_auto(chain_at_) : chain_lanes_any())) { show_text("PAS D'AUTOMATION ICI"); return; }
        if (chain_view_ == kChainPass) { chain_answer(kAskPassage); return; }
        chain_edit();
        if (chain_view_ == kChainAutos) { if (song_lines_ == 1) song_all_off(); else chain_lanes_off(); said("$  OTEES", "TOUT CE QUI EST ICI", true); return; }
        const chain::Place made;
        chain::Place &p = place();
        const uint8_t slot = p.slot;
        p = made, p.slot = slot;
        p.mutes = made.mutes, p.blocks = made.blocks;
        if (chain_on_ && chain_at_ == chain_place_) groove_.set_place_blocks(p.blocks);
        chain_next_ = -1;
        said("PLACE", "REGLAGES EFFACES", true);
    }
    // The automations this place has on what F7 shows (GLOBAL's, or the track's chosen): A-D, the volume, the track's cuts, the song's TEMPO.
    int lane_owner() const { return lane_track_ >= 0 ? lane_track_ : int(chain::kGlobal); }
    bool chain_lane_any(int l) const { return chain_.tracks.used[chain_at_] >> l & 1u; }
    bool chain_lanes_any() const {
        for (int k = 0; k < chain::kKnobs; k++) if (chain_lane_any(lane_owner() * chain::kKnobs + k)) return true;
        return lane_track_ >= 0 ? chain_.tracks.has_cuts(chain_at_, uint8_t(1u << lane_track_)) : chain_.has_auto(chain::kTempo, chain_at_);
    }
    void chain_lane_clear(int l, int at) {
        song_hand_[l].until = 0, song_hand_[l].point = -1;   // (REC on: the hand no longer writes it)
        rec_lanes_ &= ~(uint64_t(1) << l);
        chain_.tracks.clear(l, at);
    }
    void chain_lanes_off() { for (int r = 0; r < kSongRows; r++) song_row_clear(lane_owner(), r, chain_at_); }
    void song_row_clear(int owner, int row, int at) {
        if (row < kSongExtra) { chain_lane_clear(owner * chain::kKnobs + row, at); return; }
        if (owner < kTrackCount) { chain_.tracks.clear_cuts(at, uint8_t(1u << owner)), rec_cuts_ &= uint8_t(~(1u << owner)); return; }
        tempo_go_.until = 0, tempo_go_.point = -1;
        for (int8_t &v : chain_.autos[chain::kTempo][at]) v = chain::kNone;
    }
    // AMPLITUDE AUTO in the song (simon, 26 Dec): how much the automations recorded in the morceaux move under it, so that the hand is not fought by them; the song's
    // own lines and the hand's keep all their way (a difference, added after). F7 held + VALUE, or VALUE on the 8 lines F7 held opens; pushed: none, again: back.
    // By hand while it plays, it stays over the next morceaux until STOP, as a track cut; with REC, or stopped, the place keeps it (Place::moves).
    int amp_hand_ = -1, amp_back_ = 100;               // the hand's, %; -1: each place's own
    bool amp_rec_ = false, amp_last_ = false, amp_held_ = false, amp_opened_ = false;   // written as it goes; turned last (CLR); F7 held for it; that hold opened the lines
    uint32_t amp_turned_ = 0;
    bool amp_here() const { return !simple() && !notes_here() && (key_held_[ENAGA_KEY_F7] || (chain_view_ == kChainAutos && song_lines_ == 1)); }
    int amp_place() const { return song_plays() ? chain_place_ : chain_at_; }
    int song_amplitude(int at) const { return amp_hand_ >= 0 && song_plays() ? amp_hand_ : chain_.places[at].amplitude(); }
    int amp_shown() const { return song_amplitude(chain_at_ == chain_place_ || chain_view_ != kChainAutos ? amp_place() : chain_at_); }
    void amp_set(int percent) {
        const int at = amp_place();
        if (key_held_[ENAGA_KEY_F7]) amp_held_ = key_long_[ENAGA_KEY_F7] = true;
        else if (song_plays() && chain_at_ != at) { show_text("UNE AUTRE PLACE JOUE"); return; }
        if (!chain_.places[at].slot) { show_text("PLACE VIDE"); return; }
        percent = within(percent, 0, Groove::kDoseMax);
        const int was = song_amplitude(at);
        if (percent == 0 && was > 0) amp_back_ = was;
        const bool rec = recording_ && song_plays();
        if (song_plays()) amp_hand_ = percent, amp_rec_ = rec;
        if (rec || !song_plays()) {
            if (amp_turned_ == 0 || now_ - amp_turned_ > 1500) chain_edit(); else chain_edited();
            chain_.places[at].set_amplitude(percent);
            amp_turned_ = now_ ? now_ : 1;
        }
        amp_last_ = true;
        char text[22] = "AMPLITUDE AUTO: ";
        percent_text(text + 16, percent);
        show_text(text);
    }
    void amp_turn(int delta) { amp_set(song_amplitude(amp_place()) + 10 * delta); }
    void amp_push() { amp_set(song_amplitude(amp_place()) ? 0 : amp_back_); }
    void amp_off() { chain_.places[chain_at_].moves = 0; if (!song_plays() || chain_at_ == chain_place_) amp_hand_ = -1, amp_rec_ = false; }
    void amp_clr() {                                   // CLR: as recorded, here
        if (key_held_[ENAGA_KEY_F7]) amp_held_ = key_long_[ENAGA_KEY_F7] = true;
        if (song_plays() ? chain_at_ != chain_place_ : !place().slot) { show_text(song_plays() ? "UNE AUTRE PLACE JOUE" : "PLACE VIDE"); return; }
        if (place().moves) chain_edit();
        amp_off();
        amp_last_ = false;
        show_text("AMPLITUDE AUTO: 100%");
    }
    // F7 let go after VALUE: back to the page it was held on.
    bool amp_let_go() {
        if (!amp_held_) return false;
        amp_held_ = false;
        if (amp_opened_ && chain_view_ == kChainAutos && song_lines_) chain_autos_key(false);
        return true;
    }
    // Each pass while it plays: the morceau heard and the one made ready move as their places say; gone down into, as the morceau's own GLOBAL says.
    void song_dose() {
        const bool down = chain_held_ || chain_hold();
        groove_.set_dose(down ? amplitude_ : song_amplitude(chain_place_));
        if (export_song_) groove_.settle_some();       // (else update() does)
        if (chain_next_ < 0 || decks_.leaving() || decks_.changes() != chain_changes_) return;
        const int which = slot_of(chain_.places[chain_next_]);
        if (!other_has(which)) return;
        Groove &g = decks_.groove[other()];
        g.set_dose(song_amplitude(chain_next_));
        if (g.dose() == Groove::kDoseAll) { g.dose_now(); return; }
        g.settle_some();
        g.dose_now();
    }
    void song_all_off() {                              // the place's 8 lines, and AMPLITUDE AUTO
        amp_off();
        for (int o = 0; o < chain::kOwners; o++) { for (int r = 0; r < kSongRows; r++) song_row_clear(o, r, chain_at_); render_pending(); }
    }
    void song_lines_clr() {                            // CLR once: the line, or the curve, chosen
        const int owner = lane_owner();
        if (song_lines_ == 1 && amp_last_) { amp_clr(); return; }
        if (song_lines_ == 1 ? !chain_lanes_any() : !song_row_any(owner, chain_knob_, chain_at_)) { show_text("PAS D'AUTOMATION ICI"); return; }
        chain_edit();
        if (song_lines_ == 1) { chain_lanes_off(); said(lane_track_ >= 0 ? kTrackNames[lane_track_] : "GLOBAL", "$  OTEES ICI", true); return; }
        const char *const name = song_row_name(owner, chain_knob_, chain_at_);
        song_row_clear(owner, chain_knob_, chain_at_);
        said(name, "$  OTEE ICI", true);
    }
    const char *song_row_name(int owner, int row, int at) { return row < kSongExtra ? lane_name(owner * chain::kKnobs + row, at) : owner < kTrackCount ? "MUET" : "TEMPO"; }
    void chain_lane_off(int l) {                       // that one, at the place shown or playing; what the hand holds over it too
        const bool plays = song_plays();
        const int at = plays ? chain_place_ : chain_at_;
        chain::Live &live = decks_.live();
        const uint64_t bit = uint64_t(1) << l;
        const bool held = plays && (live.on & bit), line = chain_.tracks.used[at] & bit;
        if (!held && !line) { show_text("PAS D'AUTOMATION ICI"); return; }
        const char *const name = lane_name(l, at);
        if (line) chain_edit();
        live.on &= ~bit;
        chain_lane_clear(l, at);
        if (line) said(name, "$  OTEE ICI", true); else said(name, "COMME LE MORCEAU", false);
    }
    void chain_clr_once() {
        if (notes_here()) { notes_clr(); return; }
        if (!place().slot && chain_view_ == kChainGrid && chain_.loop && chain_.is_end(chain_at_)) { chain_round(false); show_text("LOOP OTEE"); return; }
        if (!place().slot) { show_text("PLACE VIDE"); return; }
        if (chain_view_ == kChainPass) {
            const chain::Place made;
            chain_edit();
            chain::Place &in = chain_.places[within(chain_.next(chain_at_, true), 0, chain::kPlaces - 1)];
            if (chain_knob_ == 0) set_pass(place(), made.pass);
            else if (chain_knob_ == 1) place().length = made.length;
            else if (chain_knob_ == 2) set_enter(in, made.enter);
            else in.enter_over = made.enter_over;
            said(kPassKnobs[within(chain_knob_, 0, 3)], "PAR DEFAUT", true);
            return;
        }
        if (chain_view_ == kChainAutos && song_lines_) { song_lines_clr(); return; }
        if (chain_view_ == kChainAutos) { chain_lane_off(lane_owner() * chain::kKnobs + chain_knob_); return; }
        if (song_plays() && chain_step_ < 0 && song_last_ >= 0) { chain_lane_off(song_last_); return; }   // (playing: the knob turned last)
        if (chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        chain_edit();
        chain_.take_out(chain_at_);
        places_moved(chain_at_ + 1, -1);
        if (in_place_ == chain_at_) in_place_ = -1;
        said("PLACE OTEE", "LE MORCEAU RESTE", true);
    }
    void chain_answer(int what) {                      // OK to what CLR asked
        if (what == kAskNoteBar || what == kAskPlaceNotes) notes_answer(what);
        else if (what == kAskPassage) {
            chain_edit();
            const chain::Place made;
            chain::Place &p = place();
            p.pass = made.pass, p.length = made.length, p.vol_out = made.vol_out, p.cut_out = 0;
            if (const int b = chain_.next(chain_at_, true); b >= 0) chain_.places[b].enter = made.enter, chain_.places[b].enter_over = made.enter_over, chain_.places[b].vol_in = made.vol_in, chain_.places[b].cut_in = 0;
            said("PASSAGE", "PAR DEFAUT", true);
        } else if (what == kAskPlaceAutos) {
            chain_edit();
            if (song_lines_ == 1) song_all_off(); else chain_lanes_off();
            said("$  OTEES", "TOUT CE QUI EST ICI", true);
        } else if (what == kAskChain) {
            if (chain_on_) { show_text("STOP D'ABORD"); return; }
            chain_edit();
            chain_.clear();
            chain_at_ = 0, chain_clip_ = -1, in_place_ = -1;
            said("SONG VIDEE", "LES MORCEAUX RESTENT", true);
        }
    }
    // A TRK pad on that page, as in GLOBAL (simon, 26 Dec: going up a layer, the hands do the same): touched, that track cut or given back; held alone,
    // SOLO once let go; a knob or a lower pad with it: that track is the line, neither (trk_with, trk_choose). UP/DOWN choose it too. In the passage's window, touched: cut over the side chosen.
    int song_held_ = -1;                               // the TRK held (its pad), or -1
    bool song_held_used_ = false;
    uint32_t song_held_at_ = 0;
    int song_owner_held() const { return song_held_ >= 0 ? int(kTrackOrder[song_held_]) : -1; }
    // The lower pads play the line's track over the song, never kept (simon, 26 Dec). At the next morceau, that track of it. The notes' page has
    // no such line: there a TRK held + a pad says which.
    void song_pads() { track_ = song_track_ = song_owner_held(), song_held_used_ = true; }
    int song_track_ = -1;                              // the line: a track, or -1, GLOBAL
    void song_line(int t) {                            // (-1: GLOBAL)
        if (t == song_track_) return;
        song_track_ = t;
        if (t >= 0) track_ = t;
        song_last_ = -1, show_until_ = 0;
    }
    void song_line_move(int by) {
        int i = kTrackCount;
        for (int k = 0; k < kTrackCount; k++) if (kTrackOrder[k] == song_track_) i = k;
        i = (i + by + kTrackCount + 1) % (kTrackCount + 1);
        song_line(i == kTrackCount ? -1 : int(kTrackOrder[i]));
    }
    // OCTAVE - and + on the song's page: the octave the pads play in, as in a morceau (simon, 26 Dec), but the hand's: it goes on from place to place, until
    // STOP, and no morceau keeps it. (Inside a morceau: that one's own.)
    uint8_t song_octave_[kTrackCount] = {};            // (as Groove::hold_octave: 0, the morceau's own)
    void song_octaves() {
        const bool here = on_chain();
        if (!here && !chain_on_) for (uint8_t &o : song_octave_) o = 0;
        for (int t = 0; t < kTrackCount; t++) groove_.hold_octave(t, here ? song_octave_[t] : 0);
    }
    void song_octave_set(int t, int to) { song_octave_[t] = uint8_t(within(to, -kOctaveMax, kOctaveMax) + Groove::kOctaveHeld), song_octaves(); }
    // The line's track, or with GLOBAL the one the pads play; a TRK held with it: that one, which becomes the line.
    void song_octave_key(int by) {
        trk_with(), trk_choose();
        if (track_ == kDrums || (simple() && track_ == kVoice3)) { show_text("SANS OCTAVE"); return; }
        song_octave_set(track_, groove_.octave(track_) + by);
        say_octave();
    }
    // Whose settings A-D and VALUE are on that page while it plays: the line's.
    int song_owner_now() const { return song_track_ >= 0 && song_plays() ? song_track_ : int(chain::kGlobal); }
    bool song_plays() const { return chain_on_ && song_clock_.running() && chain_place_ >= 0; }
    void chain_trk(int i) {
        const int t = kTrackOrder[i];
        const uint8_t bit = uint8_t(1u << t);
        if (chain_clr_with()) {                        // CLR held: what the song does to that track, here
            chain_step_used_ = true;
            song_clr_track(t);
            return;
        }
        if (chain_step_ >= 0 && place().slot) {
            if (!chain_step_used_) chain_edit(); else chain_edited();
            chain_step_used_ = true;
            place().mutes ^= bit;
            return;
        }
        if (chain_view_ == kChainAutos && !notes_here()) {   // whose lines: its A-D (again: GLOBAL's)
            lane_track_ = lane_track_ == t && !song_lines_ ? -1 : t, chain_turned_ = 0;
            if (song_lines_) song_lines_ = 1;
            return;
        }
        song_held_ = i, song_held_used_ = false, song_held_at_ = now_;
    }
    void chain_trk_up(int i) {
        if (song_held_ != i) return;
        song_held_ = -1;
        if (song_held_used_ || !on_chain()) return;
        const int t = kTrackOrder[i];
        if (now_ - song_held_at_ >= kLongMs) { if (song_plays() && chain_view_ != kChainPass) song_solo(t); return; }
        if (chain_view_ == kChainPass) {
            const int a = chain_heard_ ? chain_first_ : chain_at_, b = chain_.next(a, true);
            if (chain_side_ && b < 0) return;
            chain_edit();
            uint8_t &cut = chain_side_ ? chain_.places[b].cut_in : chain_.places[a].cut_out;
            cut ^= uint8_t(1u << t);
            show_text(cut >> t & 1u ? "COUPEE" : "ON ENTEND");
            return;
        }
        if (notes_here() && !song_plays()) { track_ = t, note_key_ = kNoNote; return; }   // (whose notes the STEPs lay)
        if (!song_plays()) { show_text("STEP TENU+TRK: COUPE"); return; }
        song_cut(t, !groove_.silent(t));
    }
    uint32_t song_ticks() const { return place_in(decks_.playing(), decks_.own(song_clock_.state().position)); }
    // Silent there by itself: its morceau's mute, the place's, what REC kept.
    bool silent_alone(int t, uint32_t ticks) const {
        const chain::Playing &p = decks_.playing();
        const chain::Over o = chain::over_at(p, uint32_t(p.from + int32_t(ticks)));
        return (groove_.muted(t) && !(o.given >> t & 1u)) || (o.mutes >> t & 1u);
    }
    // Cut or given back while it plays, over the places that follow too, until the hand changes it or STOP (simon, 26 Dec: what is touched comes first).
    // Given back where it would be heard anyway: let go, the song goes on as it is. With REC, what is heard is written: here, as each place begins, and
    // what was written before goes as it passes, held (sweep_cuts), no further.
    void song_cut(int t, bool off) {
        cuts_before();
        song_cut_one(t, off);
        if (recording_) cuts_undo_ = kCutsGone;        // (with the song's change; without REC, the TRK again)
        show_text(off ? "COUPEE" : "ON ENTEND");
    }
    // SOLO: six cuts, nothing more, as by hand (kept with REC). The same again: what was cut before; another: that one alone.
    // What REC kept of the others' cuts gives none of them back meanwhile.
    int solo_ = -1;
    uint8_t solo_cut_ = 0, solo_given_ = 0;            // (the hand's cuts before it)
    bool song_alone(int t) const { return t >= 0 && solo_ == t && decks_.live().cut == uint8_t(Groove::kAllTracks & ~(1u << t)); }
    void song_solo(int t) {
        chain::Live &live = decks_.live();
        const bool over = song_alone(t);
        cuts_before();
        if (!over) {
            if (!song_alone(solo_)) solo_cut_ = live.cut, solo_given_ = live.given;
            for (int k = 0; k < kTrackCount; k++) if (k != t) song_cut_one(k, true);
            if (groove_.silent(t)) song_cut_one(t, false);
        } else if (recording_) for (int k = 0; k < kTrackCount; k++) {
            const uint8_t bit = uint8_t(1u << k);
            if (solo_cut_ & bit) { if (!(live.cut & bit)) song_cut_one(k, true); }
            else if ((solo_given_ & bit) || !silent_alone(k, song_ticks())) song_cut_one(k, false);
            else live.cut &= uint8_t(~bit), live.given &= uint8_t(~bit), rec_cuts_ &= uint8_t(~bit);   // (cut there by itself: it goes on as it is)
        } else live.cut = solo_cut_, live.given = solo_given_;
        if (recording_) cuts_undo_ = kCutsGone;
        solo_ = over ? -1 : t;
        show_text(over ? "FIN DU SOLO" : "SOLO");
    }
    void watch_solo() {                                // (held long enough: said before it is let go)
        if (song_held_ < 0 || song_held_used_ || solo_said_ == song_held_at_ || now_ - song_held_at_ < kLongMs || !on_chain() || !song_plays() || chain_view_ == kChainPass) return;
        solo_said_ = song_held_at_;
        show_text(song_alone(song_owner_held()) ? "LACHE: FIN DU SOLO" : "LACHE: SOLO");
    }
    uint32_t solo_said_ = 0;
    void song_cut_one(int t, bool off) {
        const uint8_t bit = uint8_t(1u << t);
        chain::Live &live = decks_.live();
        const uint32_t at = song_ticks();
        const bool alone = rec_cuts_ & bit ? rec_alone_ >> t & 1u : silent_alone(t, at);
        if (recording_) write_cut(t, off, at, alone);
        if (off) live.cut |= bit, live.given &= uint8_t(~bit);
        else {
            if (alone) live.given |= bit; else live.given &= uint8_t(~bit), rec_cuts_ &= uint8_t(~bit);
            live.cut &= uint8_t(~bit);
        }
    }
    void write_cut(int t, bool off, uint32_t ticks, bool alone) {
        const uint8_t bit = uint8_t(1u << t);
        const int at = int(ticks / chain::kCutTicks);
        chain_.tracks.take_cuts(chain_place_, t, at, at);
        if (!chain_.tracks.cut(t, off, chain_place_, ticks)) { show_text("SONG: PLUS DE PLACE"); return; }   // (heard all the same)
        rec_cuts_ |= bit, rec_at_[t] = uint16_t(at);
        rec_alone_ = uint8_t((rec_alone_ & ~bit) | (alone ? bit : 0));
    }
    // VALUE on MUTE's line: from here to what is written after, that place alone.
    void song_cut_here(int t, bool off) {
        const chain::Live &live = decks_.live();
        if ((live.cut | live.given) >> t & 1u) { song_cut(t, off); return; }
        chain_edit();
        write_cut(t, off, song_ticks(), false);
        rec_cuts_ &= uint8_t(~(1u << t));
        show_text(off ? "COUPEE" : "ON ENTEND");
    }
    void sweep_cuts() {                                // (each update)
        if (!rec_cuts_ || !recording_ || !song_plays() || decks_.changes() != chain_changes_) return;
        const int at = int(song_ticks() / chain::kCutTicks);
        for (int t = 0; t < kTrackCount; t++) {
            const uint8_t bit = uint8_t(1u << t);
            if (!(rec_cuts_ & bit) || at <= rec_at_[t]) continue;
            if (const int said = chain_.tracks.take_cuts(chain_place_, t, rec_at_[t] + 1, at); said >= 0) rec_alone_ = uint8_t((rec_alone_ & ~bit) | (said ? bit : 0)), chain_edited();
            rec_at_[t] = uint16_t(at);
        }
    }
    void hold_cuts() {                                 // (the song put back under the hand, that goes on: what it holds, from here)
        const uint32_t at = song_ticks();
        for (int t = 0; t < kTrackCount; t++) if (rec_cuts_ >> t & 1u) {
            const bool off = decks_.live().cut >> t & 1u, alone = silent_alone(t, at);
            rec_at_[t] = uint16_t(at / chain::kCutTicks);
            if (off != alone) write_cut(t, off, at, alone);
        }
    }
    // PLAY while it plays: every track heard again (as in a morceau: play_unmutes); FUNC + CLR gives the cuts back.
    void song_all_heard() {
        uint8_t off = 0;
        for (int t = 0; t < kTrackCount; t++) if (groove_.silent(t)) off |= uint8_t(1u << t);
        if (!off) return;
        cuts_before();
        for (int t = 0; t < kTrackCount; t++) if (off >> t & 1u) song_cut_one(t, false);
        cuts_undo_ = kCutsGone;
        show_text("TOUT SE JOUE");
    }
    void cuts_before() {
        if (recording_) chain_edit();
        cuts_were_ = {decks_.live().cut, decks_.live().given, rec_cuts_, rec_alone_, recording_}, cuts_undo_ = kCutsNone;
    }
    bool cuts_swap(int by) {                           // true: that was all (without REC the song itself had not changed)
        chain::Live &live = decks_.live();
        const CutsWere now = {live.cut, live.given, rec_cuts_, rec_alone_, cuts_were_.rec};
        cuts_undo_ = by < 0 ? kCutsBack : kCutsGone;
        if (!song_plays()) return !now.rec;
        live.cut = cuts_were_.cut, live.given = cuts_were_.given;
        if (recording_) rec_cuts_ = cuts_were_.held, rec_alone_ = cuts_were_.alone;
        cuts_were_ = now;
        if (!now.rec) show_text(by < 0 ? "MUTES REVENUS" : "TOUT SE JOUE");
        return !now.rec;
    }
    void song_clr_track(int t) {
        const int at = song_plays() ? chain_place_ : chain_at_;
        const uint8_t bit = uint8_t(1u << t);
        uint64_t lanes = 0;
        for (int k = 0; k < chain::kKnobs; k++) lanes |= uint64_t(1) << (t * chain::kKnobs + k);
        chain::Live &live = decks_.live();
        const bool kept = (chain_.tracks.used[at] & lanes) || chain_.tracks.has_cuts(at, bit), held = song_plays() && ((live.on & lanes) || ((live.cut | live.given) & bit));
        if (!kept && !held) { show_text("PAS D'AUTOMATION ICI"); return; }
        if (kept) chain_edit();
        live.on &= ~lanes, live.cut &= uint8_t(~bit), live.given &= uint8_t(~bit);
        for (int k = 0; k < chain::kKnobs; k++) chain_lane_clear(t * chain::kKnobs + k, at);
        chain_.tracks.clear_cuts(at, bit);
        rec_cuts_ &= uint8_t(~bit);
        said(kTrackNames[t], kept ? "$  OTEES ICI" : "COMME LE MORCEAU", kept);
    }
    // REC on that page: from now on the hand is kept with the song. What it held already, too.
    void song_rec(bool on) {
        recording_ = on;
        notes_up_all(), notes_taken_ = false;
        rec_lanes_ = 0, rec_cuts_ = 0;
        if (on && song_plays() && on_chain()) {
            chain::Live &live = decks_.live();
            const uint64_t lanes = live.on;
            const uint8_t cuts = live.cut, given = live.given;
            if (lanes || cuts || given) {
                chain_edit();
                write_live(lanes, cuts, given, place_in(decks_.playing(), decks_.own(song_clock_.state().position)));
            }
        }
        decks_.carry(rec_lanes_);
    }
    // What the hand holds (live), written into the song where it is, `ticks` into the place.
    void write_live(uint64_t lanes, uint8_t cuts, uint8_t given, uint32_t ticks) {
        chain::Live &live = decks_.live();
        const uint32_t all = decks_.playing().ticks;
        const int from = all ? within(int(uint64_t(ticks) * chain::kLinePoints / all), 0, chain::kLinePoints - 1) : 0;
        for (int l = 0; l < chain::kTrackLanes; l++) {
            const uint64_t bit = uint64_t(1) << l;
            if (!(lanes & live.on & bit)) continue;
            const bool there = chain_.tracks.line(l, chain_place_) != nullptr;
            if (!(there && ticks == 0)) {              // (a line of its own there already, as the place begins: that one)
                chain::Line *const n = chain_.tracks.take(l, chain_place_, live.aim[l]);
                if (!n) { show_text("SONG: PLUS DE PLACE"); break; }
                n->points[from] = live.value[l];
                rec_lanes_ |= bit;
            }
            live.on &= ~bit;
        }
        for (int t = 0; t < kTrackCount; t++) {
            const uint8_t bit = uint8_t(1u << t);
            if (!((cuts | given) & bit)) continue;
            write_cut(t, cuts & bit, ticks, silent_alone(t, ticks));
        }
        chain_edited();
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
    // ---- the knobs ----
    static constexpr const char *kPassNames[chain::kPasses] = {"NET", "QUEUE", "FILTRE", "DUB", "FONDU"};
    static constexpr const char *kEnterNames[chain::kEnters] = {"NET", "FILTRE", "FONDU"};
    static constexpr const char *kPassKnobs[4] = {"SORTIE", "LONGUEUR SORTIE", "ENTREE", "LONGUEUR ENTREE"};
    static constexpr const char *kLengthNames[chain::kLengths] = {"1/2 MES.", "1 MES.", "2 MES.", "4 MES.", "8 MES.", "TOUT"};
    static int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
    void chain_turn(int encoder, int delta) {
        if (chain_clr_with()) {                        // CLR held + a knob: its automation here
            chain_step_used_ = true;
            if (clr_turned_ != encoder) {
                clr_turned_ = encoder;
                if (notes_here()) { clr_turned_at_ = now_; return; }   // (nothing of the settings is seen there)
                if (encoder == 4 && amp_here()) { amp_clr(), clr_turned_at_ = now_; return; }
                if (chain_view_ == kChainAutos && song_lines_) { if (encoder < 4 || song_lines_ == 1) chain_knob_ = encoder; const int was = song_lines_; song_lines_ = 2, song_lines_clr(), song_lines_ = was, clr_turned_at_ = now_; return; }
                const int owner = song_owner_held() >= 0 && chain_view_ != kChainGrid ? song_owner_held() : chain_view_ == kChainAutos ? lane_owner() : song_plays() ? song_owner_now() : -1;
                if (owner >= 0 && place().slot) song_held_used_ = true, chain_knob_ = encoder, chain_lane_off(owner * chain::kKnobs + encoder);
                else show_text("PAS D'AUTOMATION ICI");
            }
            clr_turned_at_ = now_;
            return;
        }
        if (clr_turned_ == encoder && now_ - clr_turned_at_ < kClrAfterMs) return;   // (the hand still going, CLR just let go)
        clr_turned_ = -1;
        if (encoder == 4 && amp_here() && (song_held_ < 0 || key_held_[ENAGA_KEY_F7])) { amp_turn(delta); return; }
        amp_last_ = false;
        chain_step_used_ = chain_step_used_ || chain_step_ >= 0;
        // Playing, A-D and VALUE are the song's hand on what is heard: GLOBAL's, or the track's held (simon). A STEP held: that place's, as when stopped.
        // The passage's window keeps its own four, but with REC on.
        if (song_held_ >= 0 && song_held_used_ && (chain_view_ != kChainGrid || !song_plays())) {   // (the grid: it is the line, trk_choose)
            if (song_plays()) song_turn(song_owner_held(), encoder, delta); else show_text("PLAY D'ABORD");
            return;
        }
        if (notes_here() && encoder < 4) { note_turn(encoder, delta); return; }
        if (chain_view_ == kChainAutos && song_lines_) {
            if (song_plays() && chain_at_ != chain_place_) { show_text("UNE AUTRE PLACE JOUE"); return; }
            if (song_lines_ == 2 && encoder == 4) { song_draw_turn(delta); return; }
        }
        if (chain_view_ == kChainAutos) { chain_knob_ = encoder, chain_turned_ = now_ ? now_ : 1; song_turn(lane_owner(), encoder, delta); return; }
        if (song_plays() && chain_step_ < 0 && (chain_view_ == kChainGrid || recording_ || encoder == 4)) { song_turn(chain_view_ == kChainGrid ? song_owner_now() : int(chain::kGlobal), encoder, delta); return; }
        if (encoder == 4) {                            // VALUE: which song
            if (chain_view_ != kChainGrid) return;
            song_turned(delta, 0, kChains);
            return;
        }
        const bool new_go = encoder != chain_knob_ || now_ - chain_turned_ > 1500;
        chain_knob_ = encoder;
        chain_turned_ = now_ ? now_ : 1;
        if (!place().slot && !(encoder == 0 && chain_view_ == kChainGrid)) {
            show_text("PLACE VIDE: A");
            return;
        }
        if (encoder == 0 && chain_view_ == kChainGrid && chain_on_ && chain_at_ == chain_place_) { show_text("ELLE JOUE"); return; }
        if (encoder == 0 && chain_view_ == kChainGrid) { chain_choose(delta); return; }
        pick_settle();
        if (new_go) chain_edit(); else chain_edited();
        chain::Place &p = place();
        const int one = delta > 0 ? 1 : -1;
        if (chain_view_ == kChainGrid) {
            if (chain_step_ >= 0 && encoder >= 2) {    // a STEP held + C, D: over how long (the first place's entry, the last one's exit: no window shows them)
                if (encoder == 2) p.enter_over = uint8_t(within(p.enter_over + one, 0, chain::kLengths - 1));
                else p.length = uint8_t(within(p.length + one, 0, chain::kLengths - 1));
                return;
            }
            if (encoder == 1) p.times = uint8_t(within(p.times + one, 1, chain::kTimesMost));
            else if (encoder == 2) set_enter(p, p.enter + one);
            else set_pass(p, p.pass + one);
            if (chain_on_ && encoder == 1) show_value("FOIS", p.times, false);   // (a STEP held while it plays: said, the screen shows what it cuts)
            return;
        }
        // Side by side: A and B how this one ends and over how long, C and D how the next one begins.
        const int b = chain_.next(chain_at_, true);
        if (encoder >= 2 && b < 0) return;
        if (encoder == 0) set_pass(p, p.pass + one);
        else if (encoder == 1) p.length = uint8_t(within(p.length + one, 0, chain::kLengths - 1));
        else if (encoder == 2) set_enter(chain_.places[b], chain_.places[b].enter + one);
        else chain_.places[b].enter_over = uint8_t(within(chain_.places[b].enter_over + one, 0, chain::kLengths - 1));
        chain_side_ = encoder / 2;
    }
    static void set_enter(chain::Place &p, int to) {   // FONDU: from nothing (vol_in)
        to = within(to, 0, chain::kEnters - 1);
        if (to == p.enter) return;
        if (to == chain::kEnterFade) p.vol_in = 0; else p.vol_in = 100;
        p.enter = uint8_t(to);
    }
    static void set_pass(chain::Place &p, int to) {    // FONDU: the volume down to nothing (vol_out)
        to = within(to, 0, chain::kPasses - 1);
        if (to == p.pass) return;
        if (to == chain::kFade) p.vol_out = 0;
        else if (p.pass == chain::kFade && p.vol_out == 0) p.vol_out = 100;
        p.pass = uint8_t(to);
    }
    // TEMPO over the song (FUNC + VALUE there): what it adds. With REC and the music playing, where it is; else one value for the place.
    // A line written by the hand with REC. Off the knob (kHandMs after a notch), what was written since that last notch goes back to what the line had: it
    // goes on from there as it was; nothing on it, the value stays (simon, 25 Dec).
    struct SongHand {
        uint32_t until = 0, turned = 0;                // (until: still under the hand)
        int value = 0;                                 // as shown: the difference, or the choice
        int16_t point = -1, notch = -1, place = 0;     // the point written last, the one of the last notch
        chain::Aim aim;
        int8_t was[chain::kLinePoints];                // what the line had
    };
    SongHand tempo_go_;
    // The hand's value on the points passed since the last one, `k` the one under the playhead.
    void hand_write(SongHand &h, int8_t *points, int most, int k, int8_t v) {
        if (h.point < 0 || h.point > k) {
            for (int i = 0; i < most; i++) h.was[i] = points[i];
            h.point = int16_t(k), h.notch = -1, h.place = int16_t(chain_place_);
        }
        for (int i = h.point + 1; i < k; i++) points[i] = v;
        points[k] = v;
        if (k + 1 < most) points[k + 1] = v;           // (the line goes straight from a point to the next: that one too, or the hand is drawn back to the old line)
        h.point = int16_t(k);
        chain_edited();
    }
    void hand_back(SongHand &h, int8_t *points, int most) {
        if (points && h.point >= 0) { for (int i = h.notch + 1; i < most; i++) points[i] = h.was[i]; chain_edited(); }
        h.point = -1, h.until = 0;
    }
    void lanes_end() {                                 // the hand off every knob
        hand_back(tempo_go_, chain_.autos[chain::kTempo][tempo_go_.place], chain::kPoints);
        for (int l = 0; l < chain::kTrackLanes; l++) lane_end(l);
    }
    void lane_end(int l) {
        SongHand &h = song_hand_[l];
        chain::Line *const n = chain_.tracks.line(l, h.place);
        hand_back(h, n ? n->points : nullptr, chain::kLinePoints);
    }
    int tempo_now_at(int at) const {
        const chain::Playing &p = decks_.playing();
        const float x = chain_on_ && at == chain_place_ && p.ticks ? float(place_in(p, decks_.own(song_clock_.state().position))) / float(p.ticks) : 0.0f;
        bool none;
        const float v = chain::lane_at(chain_.autos[chain::kTempo][at], x, chain_.held(chain::kTempo, at), true, &none);
        return int(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
    void chain_tempo_turn(int delta) {
        const bool rec = recording_ && song_plays();
        const int at = song_plays() ? chain_place_ : chain_at_;
        if (!chain_.places[at].slot) { show_text("PLACE VIDE"); return; }
        int8_t *const points = chain_.autos[chain::kTempo][at];
        if (!rec) {
            int n = 0;
            for (int k = 1; k < chain::kPoints; k++) n += points[k] != chain::kNone;
            if (n) { show_text("REC POUR LA REFAIRE"); return; }
        }
        SongHand &h = tempo_go_;
        if (now_ - h.turned > 1500 || h.turned == 0) {
            chain_edit();
            hand_back(h, chain_.autos[chain::kTempo][h.place], chain::kPoints);
            h.value = tempo_now_at(at);
        } else chain_edited();
        h.turned = now_ ? now_ : 1;
        h.value = within(h.value + delta * tempo_fast(), chain::kLaneMin[chain::kTempo], chain::kLaneMax[chain::kTempo]);
        if (rec) h.until = now_ + kHandMs, tempo_write(), h.notch = h.point;
        else points[0] = int8_t(h.value);
        show_value("TEMPO", h.value, true);
    }
    void tempo_write() {
        const chain::Playing &p = decks_.playing();
        if (!p.chain || !p.ticks) return;
        hand_write(tempo_go_, chain_.autos[chain::kTempo][chain_place_], chain::kPoints, within(int(uint64_t(place_in(p, decks_.own(song_clock_.state().position))) * chain::kPoints / p.ticks), 0, chain::kPoints - 1), int8_t(tempo_go_.value));
    }

    // ---- The song's hand on the settings (simon, 25 Dec): a difference over the morceau's own, never written in it. Playing, REC on: written along
    // the place; off: heard until another morceau comes (Decks, chain::Live). Let go, a line that was there goes on.
    SongHand song_hand_[chain::kTrackLanes];
    uint64_t rec_lanes_ = 0;                           // written since REC, and still as the hand left them
    uint8_t rec_cuts_ = 0, rec_alone_ = 0;   // (the tracks cut or given back with REC, still held; those silent there without the hand)
    uint16_t rec_at_[kTrackCount] = {};                // (how far into the place, in kCutTicks)
    enum CutsUndo : uint8_t { kCutsNone, kCutsGone, kCutsBack } cuts_undo_ = kCutsNone;
    struct CutsWere { uint8_t cut = 0, given = 0, held = 0, alone = 0; bool rec = false; } cuts_were_;   // (before the last change of them)
    int song_last_ = -1;                               // the knob turned last, and when (its value drawn; CLR)
    uint32_t song_last_at_ = 0;
    float song_along() const { return chain::along(decks_.playing(), decks_.own(song_clock_.state().position)); }
    template <class F> auto as_global(F f) -> decltype(f()) {
        const auto was = mode_;
        const int line = line_;
        mode_ = kOverview, line_ = kSongLine;
        const auto got = f();
        mode_ = was, line_ = line;
        return got;
    }
    template <class F> auto as_owner(int owner, F f) -> decltype(f()) { return owner == chain::kGlobal ? as_global(f) : as_track(owner, f); }
    // What that knob (4: VALUE) of a track or of GLOBAL moves, in the morceau open. false: not one the song can move.
    bool song_aim(int owner, int k, chain::Aim &a) {
        a = chain::Aim();
        if (k == chain::kLoud) {
            a.kind = uint8_t(owner == chain::kGlobal ? Groove::kKnobGain : Groove::kKnobMix), a.what = uint8_t(kMixVolume);
            a.target = int8_t(16 + kMixVolume), a.how = chain::Aim::kPercent, a.low = -100, a.high = 100;
            return true;
        }
        const int t = as_owner(owner, [&] { return simple() ? simple_target(k) : macro_target(k); });
        if (owner != chain::kGlobal) return as_track(owner, [&] { return aim_of(t, a); });
        if (t < 0 || t >= kMasterAll || t == kMasterScale || t == kMasterKey || t == kMasterArp) return false;
        int lo, hi;
        as_global([&] { target_range(t, &lo, &hi); return 0; });
        a.kind = uint8_t(Groove::kKnobMaster), a.what = uint8_t(t), a.target = int8_t(t), a.low = int8_t(lo < -127 ? -127 : lo), a.high = int8_t(hi > 127 ? 127 : hi);
        if (t == kMasterDub) a.how = chain::Aim::kFar;
        return true;
    }
    const char *lane_name(int l, int at) {
        const int owner = l / chain::kKnobs, k = l % chain::kKnobs;
        if (k == chain::kLoud) return "VOLUME";
        chain::Aim a;
        if (!open_at(at) || !song_aim(owner, k, a)) {
            const chain::Line *const n = chain_.tracks.line(l, at);
            if (!n) return "-";
            a = n->aim;
        }
        return as_owner(owner, [&] { return target_name(a.target); });
    }
    // A setting as it is heard now, the song's part with it, as shown.
    int song_played(int owner, int t) { return owner == chain::kGlobal ? groove_.master_played(t) : as_track(owner, [&] { return track_value(t); }); }
    // What the song does to it now, as shown. false: nothing.
    bool song_moves_now(int l, int at, int *v) const {
        const chain::Live &live = decks_.live();
        const bool plays = song_plays() && at == chain_place_;
        if (plays && (live.on >> l & 1u)) { *v = live.value[l]; if (live.aim[l].fixed()) *v = aim_turned(live.aim[l], *v); return true; }
        const chain::Line *const n = chain_.tracks.line(l, at);
        if (!n) return false;
        bool none;
        const float x = chain::line_at(*n, plays ? song_along() : 0.0f, &none);
        *v = int(x < 0.0f ? x - 0.5f : x + 0.5f);
        if (n->aim.fixed()) *v = aim_turned(n->aim, *v);
        return !none;
    }
    void song_turn(int owner, int k, int delta) {
        const bool plays = song_plays(), rec = recording_ && plays;
        const int at = plays ? chain_place_ : chain_at_, l = owner * chain::kKnobs + k;
        const uint64_t bit = uint64_t(1) << l;
        if (!chain_.places[at].slot) { show_text("PLACE VIDE"); return; }
        if (!open_at(at)) { if (!plays) show_text("ELLE S'OUVRE..."); return; }
        chain::Aim a;
        if (!song_aim(owner, k, a)) { show_text("PAS DANS UNE SONG"); return; }
        const int choices = k == chain::kLoud || owner == chain::kGlobal ? 0 : as_track(owner, [&] { return is_arp(a.target) ? int(Groove::kArpModes) + 1 : named_of(a.target); });
        if (choices) a.how |= chain::Aim::kFixed;      // (a choice has no difference: the song's, or the morceau's)
        SongHand &h = song_hand_[l];
        chain::Live &live = decks_.live();
        const chain::Line *const was = chain_.tracks.line(l, at);
        if (!plays && was && was->aim.same(a)) {
            for (int i = 1; i < chain::kLinePoints; i++) if (was->points[i] != chain::kNone && was->points[i] != was->points[0]) { show_text("REC POUR LA REFAIRE"); return; }
        }
        if (was && was->aim.same(a) && !(was->aim.how & chain::Aim::kFar)) a.how &= uint8_t(~chain::Aim::kFar);   // (one kept from before DUB's bar: as it was)
        const bool new_go = h.turned == 0 || now_ - h.turned > 1500 || !h.aim.same(a);
        if (new_go) {
            int v = 0;
            const bool some = song_moves_now(l, at, &v) && (plays && (live.on & bit) ? live.aim[l].same(a) : was && was->aim.same(a) && was->aim.fixed() == a.fixed());
            h.value = some ? v : choices ? as_track(owner, [&] { return target_value(a.target); }) : 0;
            lane_end(l);
        }
        if (rec || !plays) { if (new_go) chain_edit(); else chain_edited(); }
        h.turned = now_ ? now_ : 1, h.aim = a;
        int v = h.value;
        if (choices && is_arp_of(owner, a.target)) {   // (named ones: a notch each, as on the knob)
            const int m = within(Groove::arp_mode(v) + (delta > 0 ? 1 : -1), 0, Groove::kArpModes);
            v = m == 0 ? 0 : 1 + ((2 * (m - 1) + 1) * kAmountMax) / (2 * Groove::kArpModes);
        } else if (choices) v = Groove::choice_middle(within(Groove::choice_of(v, choices) + (delta > 0 ? 1 : -1), 0, choices - 1), choices);
        else {
            const int far = within(int(a.high) - int(a.low), 1, 127), to = v + delta * accel(far);
            int least = -100, most = simple() ? 0 : 100;
            if (k != chain::kLoud) {                   // no further than it is heard: from the morceau's own, and from where its automation has it now
                const int own = as_owner(owner, [&] { return target_value(a.target); }), now = song_played(owner, a.target);
                const bool dub = a.how & chain::Aim::kFar;
                const int high = dub ? int(chain::Aim::kFarMost) : int(a.high);
                const int under = now > a.low && now < high ? now - a.by(v) : own;
                least = int(a.low) - (own > under ? own : under), most = high - (own < under ? own : under);
                if (dub) least = least * 127 / high - 1, most = most * 127 / high + 1;   // (in its points)
                least = within(least, -far, 0), most = within(most, 0, far);
                if (v < least) least = v;
                if (v > most) most = v;
            }
            v = (v < 0 && to > 0) || (v > 0 && to < 0) ? 0 : within(to, least, most);   // (never past the middle at one go: the morceau as it is)
        }
        h.value = v;
        song_last_ = l, song_last_at_ = now_;
        const int8_t kept = int8_t(a.fixed() ? aim_turned(a, v) : v);
        if (plays && !rec) {
            live.aim[l] = a, live.value[l] = kept, live.on |= bit;
            h.until = was ? now_ + kHandMs : 0;        // (a line there: it goes on once the hand is off)
            return;
        }
        chain::Line *const n = chain_.tracks.take(l, at, a);
        if (!n) { show_text("SONG: PLUS DE PLACE"); return; }
        if (!plays) { for (int8_t &p : n->points) p = chain::kNone; n->points[0] = kept; return; }
        live.on &= ~bit;
        h.until = now_ + kHandMs;
        rec_lanes_ |= bit;
        decks_.carry(rec_lanes_);
        song_write(l);
        h.notch = h.point;
    }
    void song_write(int l) {                           // the hand's value where the song is
        const chain::Playing &p = decks_.playing();
        chain::Line *const n = chain_.tracks.line(l, chain_place_);
        SongHand &h = song_hand_[l];
        if (!n || !p.chain || !p.ticks) return;
        const int k = within(int(uint64_t(place_in(p, decks_.own(song_clock_.state().position))) * chain::kLinePoints / p.ticks), 0, chain::kLinePoints - 1);
        hand_write(h, n->points, chain::kLinePoints, k, int8_t(h.aim.fixed() ? aim_turned(h.aim, h.value) : h.value));
    }
    void watch_lanes() {
        sweep_cuts();
        if (tempo_go_.until != 0) {
            if (recording_ && chain_on_ && int32_t(now_ - tempo_go_.until) < 0) tempo_write();
            else hand_back(tempo_go_, chain_.autos[chain::kTempo][tempo_go_.place], chain::kPoints);
        }
        for (int l = 0; l < chain::kTrackLanes; l++) {
            SongHand &h = song_hand_[l];
            if (h.until == 0) continue;
            const uint64_t bit = uint64_t(1) << l;
            const bool rec = recording_ && (rec_lanes_ & bit);
            if (song_plays() && int32_t(now_ - h.until) < 0) { if (rec) song_write(l); continue; }
            if (h.point < 0) { h.until = 0; if (song_plays() && chain_.tracks.line(l, chain_place_)) decks_.live().on &= ~bit; continue; }
            const int at = h.notch;
            lane_end(l);
            if (const chain::Line *const n = chain_.tracks.line(l, h.place)) for (int i = at + 1; i < chain::kLinePoints; i++) if (n->points[i] != chain::kNone) { rec_lanes_ &= ~bit; break; }   // (what was written before goes on)
            decks_.carry(rec_lanes_);
        }
    }
    int lane_track_ = -1;                              // whose lines F7 shows; -1: GLOBAL's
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
    bool open_at(int at) const { return at >= 0 && (!chain_on_ || (at == chain_place_ && decks_.changes() == chain_changes_)) && slot_of(chain_.places[at]) == slot() && !ready_on_; }   // that place's morceau is the open one: its knobs are known
    bool is_arp_of(int track, int t) { return as_track(track, [&] { return is_arp(t); }); }
    // The next place has begun: what the hand held with REC goes on there (the tracks cut; a knob's if it is the same morceau: Decks kept it live),
    // written; a knob being turned goes on if it moves the same setting. Back to a place before (LOOP): the tracks still held are heard, not written.
    void lanes_go_on(bool further) {
        { const uint32_t until = tempo_go_.until; hand_back(tempo_go_, chain_.autos[chain::kTempo][tempo_go_.place], chain::kPoints); tempo_go_.until = until; }
        chain::Live &live = decks_.live();
        const uint64_t lanes = rec_lanes_;
        const uint8_t tracks = further ? rec_cuts_ : 0;
        rec_lanes_ = 0, rec_cuts_ = 0;
        if (recording_ && ((live.on & lanes) || ((live.cut | live.given) & tracks))) write_live(lanes, live.cut & tracks, live.given & tracks, 0);
        for (int l = 0; l < chain::kTrackLanes; l++) {
            SongHand &h = song_hand_[l];
            const uint32_t until = h.until;
            lane_end(l);                               // (what the end of the last place had comes back)
            h.until = until;
            if (until == 0) continue;
            chain::Aim a;
            if (!recording_ || !song_aim(l / chain::kKnobs, l % chain::kKnobs, a) || !a.same(h.aim)) { h.until = 0, h.turned = 0; continue; }
            if (chain_.tracks.take(l, chain_place_, h.aim)) rec_lanes_ |= uint64_t(1) << l, live.on &= ~(uint64_t(1) << l);
        }
        decks_.carry(rec_lanes_);
    }
    // Stopped, a track's lines on the screen: the place's morceau opened a moment after it is chosen, for what its knobs move.
    int lanes_seen_ = -1;
    uint32_t lanes_at_ = 0;
    void look_lanes() {
        if (chain_view_ != kChainAutos) { lanes_seen_ = -1; return; }
        if (lanes_seen_ != chain_at_) { lanes_seen_ = chain_at_, lanes_at_ = now_ ? now_ : 1; return; }
        if (lanes_at_ == 0 || now_ - lanes_at_ < 400 || ready_on_ || !place().slot) return;
        lanes_at_ = 0;
        if (!open_at(chain_at_)) make_ready(chain_at_, -1, kThenNothing);
    }
#include "song_notes.inc"
#include "chain_screen.inc"
