// In EasyDaw (app.cpp): what the card holds, known in RAM (simon, 25 Dec: F4 opened while playing took ages, it looked at every place on the
// card each time). Looked at once as the app opens, a small piece a pass, read in the background: which songs are there and their tempos,
// the names, the drawings, the mode song's songs and their orders, the takes. From then on whatever saves, copies, names or deletes keeps it
// true (song_known, forget_title, chain_store, scan_lives), and F4 opens no file.
    enum Look : int { kLookSmall, kLookList, kLookListing, kLookSong, kLookHead, kLookTempo, kLookOrder, kLookOrdering, kLookTakes, kLookDone };
    int look_ = kLookSmall, look_at_ = 0, look_in_ = -1;   // look_in_: the mode song's folder being listed (-1: the data folder)
    uint32_t look_next_ = 0;
    bool look_refused_ = false, songs_known_ = false, orders_known_ = false, lives_known_ = false, favourites_read_ = false;
    bool look_songs_[kAllSlots] = {};                      // a folder for it is there: its song to look at
    bool look_orders_[kChains] = {};                       // S01 to S16
    bool look_waits_ = false;
    int32_t look_got_ = 0;
    uint32_t look_words_[2] = {};
    uint8_t look_byte_ = 0;
    enaga::files::File look_file_;
    // The mode song's songs, as their files are: the 16, and MODE SIMPLE's. due: changed while the music played, for the card at STOP.
    struct Order { uint8_t *head = nullptr; chain::Tracks *tracks = nullptr; bool there = false, old = false, tracks_there = false; };
    Order orders_[kChains + 1];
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
        const bool folder = e.flags & ENAGA_FILE_FOLDER;
        const int number = n[1] >= '0' && n[1] <= '9' && n[2] >= '0' && n[2] <= '9' && !n[3] ? (n[1] - '0') * 10 + n[2] - '0' : 0;
        if (look_in_ >= 0) {                               // S03: its 16, its order
            if (folder && n[0] == 'M' && number >= 1 && number <= kBankSlots) look_songs_[kChainFirst + look_in_ * kBankSlots + number - 1] = true;
            else if (same_name(n, "SONG.BIN")) orders_[look_in_].there = true, orders_[look_in_].old = false;
            else if (same_name(n, "AUTOS.BIN")) orders_[look_in_].tracks_there = true;
        } else if (folder && number >= 1) {
            if (n[0] == 'M' && number <= kSlots) look_songs_[number - 1] = true;
            else if (n[0] == 'J' && number <= kSimpleSlots) look_songs_[kSlots + number - 1] = true;
            else if (n[0] == 'S' && number <= kChains) look_orders_[number - 1] = true;
        } else if (!folder && n[0] == 'S' && n[1] == 'O' && n[2] == 'N' && n[3] == 'G' && n[5] == '.') {
            if (n[4] == 'J') orders_[kChains].there = true;
            else if (n[4] >= 'A' && n[4] <= 'D' && !orders_[n[4] - 'A'].there) orders_[n[4] - 'A'].there = orders_[n[4] - 'A'].old = true;   // (the first version's)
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
            look_in_ = -1, look_ = kLookList;
            break;
        case kLookList: {                                  // the folders there: the data folder's, then each song's
            char path[ENAGA_FILE_PATH_MAX + 1];
            if (look_in_ >= 0) chain_folder(look_in_, path, sizeof path); else data_folder_path(path, sizeof path);
            look_waits_ = true;
            const int32_t r = enaga::files::list<&EasyDaw::look_entry, &EasyDaw::look_done>(path, this);
            if (r < 0) look_done(r);
            look_ = kLookListing;
            break;
        }
        case kLookListing:
            look_refused_ = look_refused_ || look_refuses(look_got_);
            do look_in_++; while (look_in_ < kChains && !look_orders_[look_in_]);
            look_ = look_in_ < kChains ? kLookList : kLookSong, look_at_ = 0;
            break;
        case kLookSong: {                                  // is its song there; its tempo, off its file
            while (look_at_ < kAllSlots && !look_songs_[look_at_]) look_at_++;
            if (look_at_ == kAllSlots) {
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
        case kLookOrder: {                                 // the orders, 9 KB each, and their automations when they have any (72)
            while (look_at_ <= kChains && (!orders_[look_at_].there || (orders_[look_at_].head && (orders_[look_at_].tracks || !orders_[look_at_].tracks_there)))) look_at_++;
            if (look_at_ > kChains) {
                orders_known_ = !look_refused_;
                look_ = kLookTakes;
                break;
            }
            Order &o = orders_[look_at_];
            const bool head = !o.head;
            void *const to = head ? static_cast<void *>(new (std::nothrow) uint8_t[chain::Chain::bytes()]) : static_cast<void *>(new (std::nothrow) chain::Tracks);
            if (!to) { look_at_++; break; }                // (no room: read off the card when it is opened)
            look_to_ = to, look_waits_ = true, look_head_ = head;
            const uint32_t bytes = head ? chain::Chain::bytes() : uint32_t(sizeof(chain::Tracks));
            const int32_t r = load_chain_later(look_at_, !head, o.old, to, bytes, &enaga::files::detail::done<EasyDaw, &EasyDaw::look_done>, this);
            if (r < 0) look_done(r);
            look_ = kLookOrdering;
            break;
        }
        case kLookOrdering: {
            Order &o = orders_[look_at_];
            const bool whole = look_got_ == int32_t(look_head_ ? chain::Chain::bytes() : uint32_t(sizeof(chain::Tracks)));
            if (!whole) {
                look_refused_ = look_refused_ || look_refuses(look_got_);
                (look_head_ ? o.there : o.tracks_there) = false;
            } else if (look_head_ && look_at_ < kChains) chain_kept_[look_at_] = true;
            if (look_head_ && whole && !o.head) o.head = static_cast<uint8_t *>(look_to_);   // (else changed meanwhile: what is in RAM is the last)
            else if (!look_head_ && whole && !o.tracks) o.tracks = static_cast<chain::Tracks *>(look_to_);
            else if (look_head_) delete[] static_cast<uint8_t *>(look_to_);
            else delete static_cast<chain::Tracks *>(look_to_);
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
    void *look_to_ = nullptr;                              // (where an order is being read)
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
        for (int i = 0; i < kAllSlots; i++) if (!song_here(i)) title_[i][0] = 0;
    }

    // ---- an order in RAM ----
    void order_take(int which) {                           // chain_ as it is, into its place
        Order &o = orders_[which];
        if (!o.head) o.head = new (std::nothrow) uint8_t[chain::Chain::bytes()];
        if (o.head) copy_bytes(o.head, &chain_, chain::Chain::bytes());
        o.old = false;
        if (which == kChains || !(chain_tracks_kept_ || chain_.tracks.any())) return;
        if (!o.tracks) o.tracks = new (std::nothrow) chain::Tracks;
        if (o.tracks) copy_bytes(o.tracks, &chain_.tracks, sizeof chain_.tracks);
    }
    bool order_give(int which, bool &old) {                // into chain_; false: nothing there
        const Order &o = orders_[which];
        old = false;
        if (o.head) {
            copy_bytes(&chain_, o.head, chain::Chain::bytes());
            old = o.old;
            return !old;
        }
        if (orders_known_ && !o.there) return false;
        if (load_chain(which, &chain_, chain::Chain::bytes())) return true;
        chain_.clear();
        // The first version's four (A to D): taken over once, its file left as it is; its morceaux are copied in (bring_old).
        old = which < 4 && load_old_chain(which, &chain_, chain::Chain::bytes());
        return false;
    }
    bool order_give_tracks(int which) {
        const Order &o = orders_[which];
        if (o.tracks) { copy_bytes(&chain_.tracks, o.tracks, sizeof chain_.tracks); return true; }
        return !(orders_known_ && !o.tracks_there) && load_chain_tracks(which, &chain_.tracks, sizeof chain_.tracks);
    }
    bool order_write(int which, const void *head, const chain::Tracks *tracks) {
        if (tracks && which < kChains) {                   // (its tracks' automations: only once there are any)
            if (!kept(save_chain_tracks(which, tracks, sizeof *tracks))) return false;
            orders_[which].tracks_there = true;
        }
        if (!kept(save_chain(which, head, chain::Chain::bytes()))) return false;
        orders_[which].there = true;
        if (which < kChains) chain_kept_[which] = true;
        return true;
    }
    void orders_write() {                                  // stopped: those changed while it played, one a pass
        for (int i = 0; i <= kChains; i++) {
            if (!(orders_due_ >> i & 1u)) continue;
            if (int32_t(now_ - order_again_) < 0) return;
            if (order_write(i, orders_[i].head, orders_[i].tracks)) orders_due_ &= ~(1u << i);
            else order_again_ = now_ + 1000;
            return;
        }
    }
    uint32_t order_again_ = 0;
