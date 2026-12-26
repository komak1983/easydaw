// In EasyDaw (app.cpp): what the card holds, known in RAM (simon, 25 Dec: F4 opened while playing took ages, it looked at every place on the
// card each time). Looked at once as the app opens, a small piece a pass, read in the background: which songs are there and their tempos,
// the names, the drawings, the mode song's songs and their orders, the takes. From then on whatever saves, copies, names or deletes keeps it
// true (song_known, forget_title, chain_store, scan_lives), and F4 opens no file.
    enum Look : int { kLookSmall, kLookList, kLookListing, kLookSong, kLookHead, kLookTempo, kLookOrder, kLookOrdering, kLookTakes, kLookDone };
    int look_ = kLookSmall, look_at_ = 0;
    bool look_in_ = false;                                 // the folder being listed: SONGS (else the data folder)
    uint32_t look_next_ = 0;
    bool look_refused_ = false, songs_known_ = false, orders_known_ = false, lives_known_ = false, favourites_read_ = false;
    bool look_songs_[kChainFirst] = {};                    // a folder for it is there: its song to look at (the mode song's copies: its order says)
    bool look_waits_ = false;
    int32_t look_got_ = 0;
    uint32_t look_words_[2] = {};
    uint8_t look_byte_ = 0;
    enaga::files::File look_file_;
    // The mode song's songs, as their files are: the 16, and MODE SIMPLE's 4. lines: what it does to the settings (AUTOS.BIN; 0 bytes: nothing).
    // due: changed while the music played, for the card at STOP.
    struct Order { uint8_t *head = nullptr, *lines = nullptr; uint32_t lines_bytes = 0; bool there = false, lines_known = false; };
    Order orders_[kAllChains];
    static constexpr uint32_t kLinesMost = chain::Tracks::most_bytes() + chain::Notes::most_bytes();   // (then the notes played over it)
    uint32_t orders_due_ = 0;

    void song_known(int which) {
        if (which < 0 || which >= kAllSlots) return;
        has_song_[which] = true;
        if (which >= kSlots && which < kChainFirst) simple_song_[which - kSlots] = true;
    }
    // A place that must not be written over: until all is known, the card is asked.
    bool taken(int which) const { return has_song_[which] || which == slot() || (!songs_known_ && slot_has_song(which, kSongFile)); }

    void look_done(int32_t got) { look_got_ = got, look_waits_ = false; }
    void look_entry(const enaga::files::Info &e) {
        char n[10] = {};
        for (int i = 0; e.name[i]; i++) {
            if (i == 11) return;                           // (MUSIQUE.BIN is the longest)
            if (i < 9) n[i] = e.name[i] >= 'a' && e.name[i] <= 'z' ? char(e.name[i] - 32) : e.name[i];
        }
        if (!(e.flags & ENAGA_FILE_FOLDER)) return;
        const auto numbered = [&](const char *name) {      // "SONG03": 3; 0: not one
            int i = 0, v = 0;
            for (; name[i]; i++) if (n[i] != name[i]) return 0;
            const int from = i;
            for (; n[i] >= '0' && n[i] <= '9' && i < from + 2; i++) v = 10 * v + n[i] - '0';
            return n[i] ? 0 : v;
        };
        if (look_in_) {
            if (const int k = numbered("SONG"); k >= 1 && k <= kChains) orders_[k - 1].there = true;
            if (const int k = numbered("ENFANT"); k >= 1 && k <= kKidChains) orders_[kChains + k - 1].there = true;
        } else {
            if (const int k = numbered("M"); k >= 1 && k <= kSlots) look_songs_[k - 1] = true;
            if (const int k = numbered("J"); k >= 1 && k <= kSimpleSlots) look_songs_[kSlots + k - 1] = true;
        }
    }
    static bool look_refuses(int32_t r) { return r < 0 && r != ENAGA_FILE_NOT_FOUND && r != ENAGA_FILE_TOO_BIG; }
    // A pass's piece. While the music plays, small and far apart; nothing here waits for the card but a file's opening.
    void look_card() {
        if (look_ == kLookDone || look_waits_ || int32_t(now_ - look_next_) < 0) return;
        const bool playing = song_clock_.running();
        look_next_ = now_ + (playing ? 30 : 0);
        switch (look_) {
        case kLookSmall:
            look_refused_ = !read_small();
            look_songs_[0] = true;                         // (song 1: the data folder's own file)
            look_in_ = false, look_ = kLookList;
            break;
        case kLookList: {                                  // the folders there: the data folder's, then the songs'
            char path[ENAGA_FILE_PATH_MAX + 1];
            if (look_in_) songs_folder_path(path, sizeof path); else data_folder_path(path, sizeof path);
            look_waits_ = true;
            const int32_t r = enaga::files::list<&EasyDaw::look_entry, &EasyDaw::look_done>(path, this);
            if (r < 0) look_done(r);
            look_ = kLookListing;
            break;
        }
        case kLookListing:
            look_refused_ = look_refused_ || look_refuses(look_got_);
            look_ = look_in_ ? kLookSong : kLookList, look_in_ = !look_in_, look_at_ = 0;
            break;
        case kLookSong: {                                  // is its song there; its tempo, off its file
            while (look_at_ < kChainFirst && !look_songs_[look_at_]) look_at_++;
            if (look_at_ == kChainFirst) {
                look_at_ = 0, look_ = kLookOrder;
                if (!look_refused_) names_mend();
                songs_known_ = !look_refused_;
                break;
            }
            look_songs_[look_at_] = false;
            const int32_t r = open_slot_file(look_at_, kSongFile, look_file_);
            look_refused_ = look_refused_ || look_refuses(r);
            if (r < 0) break;
            if (look_file_.size() <= 0) { look_file_.close(); break; }   // (a paste cut short: no song)
            song_known(look_at_);
            if (tempos_[look_at_] || look_file_.size() <= int32_t(offsetof(Song, tempo))) { look_file_.close(); break; }
            look_read(look_words_, sizeof look_words_, kLookHead);
            break;
        }
        case kLookHead:
            static_assert(offsetof(Song, version) == 4 && offsetof(Song, tempo) == offsetof(SongV23, tempo));   // (there since version 22: no need to bring it up to date)
            if (look_got_ == int32_t(sizeof look_words_) && look_words_[1] >= 22 && look_file_.seek(offsetof(Song, tempo)) >= 0) { look_read(&look_byte_, 1, kLookTempo); break; }
            look_byte_ = 0, look_got_ = look_got_ < 0 ? look_got_ : 1;
            [[fallthrough]];
        case kLookTempo:
            look_file_.close();
            look_refused_ = look_refused_ || look_refuses(look_got_);
            if (!tempos_[look_at_]) tempos_[look_at_] = look_got_ == 1 && look_byte_ >= kTempoMin ? look_byte_ : uint8_t(1);
            look_ = kLookSong;
            break;
        case kLookOrder: {                                 // the orders, 9 KB each, and their automations when they have any (up to 73)
            while (look_at_ < kAllChains && (!orders_[look_at_].there || (orders_[look_at_].head && orders_[look_at_].lines_known))) look_at_++;
            if (look_at_ >= kAllChains) {
                orders_known_ = !look_refused_;
                look_ = kLookTakes;
                break;
            }
            Order &o = orders_[look_at_];
            look_head_ = !o.head;
            const uint32_t bytes = look_head_ ? chain::Chain::bytes() : kLinesMost;
            uint8_t *const to = new (std::nothrow) uint8_t[bytes];
            if (!to) { look_at_++; break; }                // (no room: read off the card when it is opened)
            look_to_ = to, look_waits_ = true;
            const int32_t r = load_chain_later(look_at_, look_head_ ? "SONG.BIN" : "AUTOS.BIN", to, bytes, &enaga::files::detail::done<EasyDaw, &EasyDaw::look_done>, this);
            if (r < 0) look_done(r);
            look_ = kLookOrdering;
            break;
        }
        case kLookOrdering: {
            Order &o = orders_[look_at_];
            look_refused_ = look_refused_ || look_refuses(look_got_);
            if (look_head_) {
                const bool whole = look_got_ == int32_t(chain::Chain::bytes());
                if (whole) chain_kept_[look_at_] = true;
                else if (!o.head) o.there = false;
                if (whole && !o.head) o.head = look_to_, look_to_ = nullptr;   // (else changed meanwhile: what is in RAM is the last)
            } else if (!o.lines_known) {
                o.lines_known = !look_refuses(look_got_);
                if (look_got_ > 0) o.lines = look_to_, o.lines_bytes = uint32_t(look_got_), look_to_ = nullptr;
                if (!o.lines_known) look_at_++;
            }
            delete[] look_to_;
            look_to_ = nullptr;
            look_ = kLookOrder;
            break;
        }
        case kLookTakes:
            if (!lives_known_ && mode_ != kSampling) scan_lives();
            if (look_refused_) look_ = kLookSmall, look_next_ = now_ + 3000;   // (the card refused something: all of it again)
            else look_ = kLookDone;
            break;
        default: break;
        }
    }
    bool look_head_ = false;
    uint8_t *look_to_ = nullptr;                              // (where an order is being read)
    void look_read(void *to, uint32_t bytes, int then) {
        look_waits_ = true, look_ = then;
        const int32_t r = look_file_.read<&EasyDaw::look_done>(to, bytes, this);
        if (r < 0) look_done(r);
    }
    // The names and drawings: three small files, once. false: the card refused one (what it holds is never written over by nothing).
    bool read_small() {
        if (!favourites_read_ && !(small_ & kSmallFavourites)) {
            favourites_read_ = load_favourites(favourite_);
            for (uint8_t &i : favourite_) i = i < kFavourites ? i : 0;
        }
        read_titles();
        read_chain_names();
        return favourites_read_ && titles_read_ && chain_names_read_;
    }
    void names_mend() {                                    // a song gone from the card leaves no name to the next one there
        for (int i = 0; i < kSlots; i++) if (!song_here(i)) title_[i][0] = 0;
    }

    // ---- an order in RAM ----
    void order_take(int which) {                           // chain_ as it is, into its place
        Order &o = orders_[which];
        copies_out();
        if (!o.head) o.head = new (std::nothrow) uint8_t[chain::Chain::bytes()];
        if (o.head) copy_bytes(o.head, &chain_, chain::Chain::bytes());
        const bool any = chain_.tracks.any() || song_notes_.count();
        if (any && !o.lines) o.lines = new (std::nothrow) uint8_t[kLinesMost];
        o.lines_bytes = any && o.lines ? chain_.tracks.file_bytes() : 0;
        if (o.lines_bytes) {
            copy_bytes(o.lines, &chain_.tracks, o.lines_bytes);
            if (song_notes_.count()) o.lines_bytes += song_notes_.write(o.lines + o.lines_bytes);
        }
        o.lines_known = !any || o.lines;
    }
    bool order_give(int which) {                           // into chain_; false: nothing there
        const Order &o = orders_[which];
        if (o.head) copy_bytes(&chain_, o.head, chain::Chain::bytes());
        else if ((orders_known_ && !o.there) || !load_chain(which, &chain_, chain::Chain::bytes())) return false;
        if (chain_.magic != chain::Chain::kMagic) return false;
        const uint8_t *from = o.lines;
        int32_t got = o.lines_known ? int32_t(o.lines_bytes) : load_chain_file(which, "AUTOS.BIN", file_, kLinesMost);
        if (!o.lines_known) from = file_;
        chain::Tracks &t = chain_.tracks;
        constexpr int32_t head = offsetof(chain::Tracks, lines);
        chain_.clear_tracks();
        if (got >= head) copy_bytes(&t, from, uint32_t(head));
        if (const int32_t lines = int32_t(t.file_bytes()); got < head || t.magic != chain::Tracks::kMagic || t.count > chain::kLines || got < lines) chain_.clear_tracks();
        else {
            copy_bytes(&t, from, uint32_t(lines));
            song_notes_.read(from + lines, uint32_t(got - lines));
        }
        return true;
    }
    bool order_write(int which) {                          // its files, from RAM: SONG.BIN last
        Order &o = orders_[which];
        if (!kept(save_chain_file(which, "AUTOS.BIN", o.lines, o.lines_bytes))) return false;
        write_list(which, *reinterpret_cast<const chain::Chain *>(o.head));
        if (!kept(save_chain(which, o.head, chain::Chain::bytes()))) return false;
        o.there = chain_kept_[which] = true;
        return true;
    }
    // LISTE.TXT, for a computer: which folder each place plays, and what it was copied from.
    void write_list(int which, const chain::Chain &c) {
        char *const text = reinterpret_cast<char *>(file_);
        int n = 0;
        const auto put_in = [&](const char *s) { while (*s) text[n++] = *s++; };
        const auto number = [&](int v) { if (v > 9) text[n++] = char('0' + v / 10); text[n++] = char('0' + v % 10); };
        put_in(which < kChains ? "SONG " : "ENFANT "), number(which < kChains ? which + 1 : which - kChains + 1);
        if (which < kChains && chain_names_.song[which][0]) put_in(" "), put_in(chain_names_.song[which]);
        put_in("\r\n");
        for (int p = 0; p < chain::kPlaces; p++) {
            const chain::Place &at = c.places[p];
            if (!at.slot || at.slot > chain::kCopies) continue;
            const chain::Copy &of = c.copies[at.slot - 1];
            put_in("PLACE "), number(p + 1), put_in(": DOSSIER M");
            if (at.slot < 10) put_in("0");
            number(at.slot), put_in(", JOUE "), number(at.times), put_in(" FOIS");
            if (of.from) put_in(", COPIE DU MORCEAU "), number(of.from);
            if (of.title[0]) put_in(" "), put_in(of.title);
            put_in("\r\n");
        }
        save_chain_file(which, "LISTE.TXT", text, uint32_t(n));
    }
    void orders_write() {                                  // stopped: those changed while it played, one a pass
        for (int i = 0; i < kAllChains; i++) {
            if (!(orders_due_ >> i & 1u)) continue;
            if (int32_t(now_ - order_again_) < 0) return;
            if (!orders_[i].head || order_write(i)) orders_due_ &= ~(1u << i);
            else order_again_ = now_ + 1000;
            return;
        }
    }
    uint32_t order_again_ = 0;
