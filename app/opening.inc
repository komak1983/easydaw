    // ---- A song opened (simon, 25 Dec: "it must not try to be immediate when it can't, and then it says so"). Included in EasyDaw (app.cpp).
    // Its files are read into RAM first (SongReader), the song before still whole: after kOpeningShows the screen says which song, how far (by
    // their bytes) and which tracks are there. Then it is opened all at once, from RAM. What still comes after that (the long tracks of
    // the LOOPER, an ETIREMENT to work out again) is said until it is there: CHARGE %, the track's icon grey, its pads and PLAY.
    static constexpr uint32_t kOpeningShows = 300;         // (sooner: nothing is shown)
    static constexpr const char *kOpenFiles[] = {kSongFile, kBlocksFile, kDrumFile, kSynthFile, kStripFile, kNudgeFile, kKnobFile, kPadsFile, kAutosFile, kLoopsFile,
        kAssignFile, kStemFile, kChansonFile, Shapes::kFile,
        "SON1.WAV", "SON2.WAV", "SON3.WAV", "SON4.WAV", "SON5.WAV", "SON6.WAV", "SON7.WAV", "SON8.WAV", "VOIX.WAV", "VOIX2.WAV", "VOIX3.WAV",
        "BOUCLE1.WAV", "BOUCLE2.WAV", "BOUCLE3.WAV", "BOUCLE4.WAV", "BOUCLE5.WAV", "BOUCLE6.WAV", "BOUCLE7.WAV", "BOUCLE8.WAV",
        "FORME00.WAV", "FORME01.WAV", "FORME02.WAV", "FORME03.WAV", "FORME04.WAV", "FORME05.WAV", "FORME06.WAV", "FORME07.WAV", "FORME08.WAV", "FORME09.WAV",
        "FORME10.WAV", "FORME11.WAV", "FORME12.WAV", "FORME13.WAV", "FORME14.WAV", "FORME15.WAV", "FORME16.WAV", "FORME17.WAV", "FORME18.WAV"};
    static constexpr int kOpenCount = int(sizeof kOpenFiles / sizeof kOpenFiles[0]), kOpenSounds = kOpenCount - 2 * Shapes::kSounds;   // (then the sounds in their order, and what is made of them)
    static_assert(kOpenSounds == 14 && kOpenCount <= SongReader::kMost);
    SongReader reader_;
    uint32_t opening_since_ = 0;

    int opening_to() const { return go_slot_ >= 0 ? go_slot_ : reader_.on() ? reader_.slot() : -1; }
    bool opening_shows() const { return opening_to() >= 0 && now_ - opening_since_ >= kOpeningShows; }
    // true: to be opened now. One of the mode song's is in RAM already; with no memory for it, it is read from the card as it opens.
    bool read_ahead(int to) {
        if (shelved(to) && !reader_.on()) return true;
        if (!reader_.on()) {
            if (go_slot_ < 0 && copy_state_ != kNoCopy) opening_since_ = now_;   // (a paste: its files were counted till now)
            reader_.begin(to, kOpenFiles, kOpenCount);
        }
        return reader_.step();
    }
    static int sound_track(int i) {                        // (sound_at: the drums' 0-7, the voices' 8-10, the loops 11-18)
        return i < kRows ? int(kDrums) : i == kRows ? int(kVoice) : i == kRows + 1 ? int(kVoice2) : int(kVoice3);
    }
    // The sounds on the card that could not be read, a bit each (sound_at's order).
    uint32_t broken_ = 0;
    void sound_read(int i, uint32_t frames) {
        if (filling_ || frames > 0 || !reader_.on() || (!reader_.bytes(kOpenSounds + i) && !reader_.bad(kOpenSounds + i))) return;
        broken_ |= 1u << i;
    }
    void opened_from(int to) {                             // open_slot's end: what the song keeps goes to the card again
        if (reader_.on() && reader_.slot() == to) reader_.end();
    }

    // ---- what is left once it is open ----
    bool load_on_ = false, load_shapes_ = false;           // (something was left at the last look; ETIREMENT's part of it)
    int load_count_ = 0;                                   // how many results had to be worked out again
    uint32_t load_since_ = 0;
    void load_begins() {
        load_count_ = 0;
        for (int i = 0; i < Shapes::kSounds; i++) load_count_ += shapes_.busy(i);
        load_shapes_ = load_count_ > 0;
        load_on_ = true, load_since_ = opening_since_ ? opening_since_ : now_;
        opening_since_ = 0;
    }
    bool left_to_load() const { return stems_.loading() || (load_shapes_ && shapes_.busy()); }
    int left_percent() const {
        int left = 0, all = 0, done = 0;
        if (load_shapes_ && load_count_ > 0) {
            for (int i = 0; i < Shapes::kSounds; i++) left += shapes_.busy(i);
            const int now = 100 * (load_count_ - left) + (left > 0 ? shapes_.percent_done() % 100 : 0);
            all++, done += now < 0 ? 0 : now / load_count_;
        }
        if (stems_.any()) all++, done += stems_.percent();
        const int p = all > 0 ? done / all : 0;
        return p > 99 ? 99 : p;
    }
    bool track_waits(int t) const {
        if (t == kVoice3 && stems_.loading()) return true;
        if (!load_shapes_) return false;
        for (int i = 0; i < Shapes::kSounds; i++) if (shapes_.busy(i) && sound_track(i) == t) return true;
        return false;
    }
    void watch_load() {
        if (load_shapes_ && !shapes_.busy()) load_shapes_ = false;
        const bool left = left_to_load();
        if (left && !load_on_) load_on_ = true, load_since_ = now_;
        if (left) {
            const bool here = mode_ == kPlaying || mode_ == kOverview || mode_ == kTrack;
            if (!here || now_ < show_until_ || now_ - load_since_ < kOpeningShows || opening_to() >= 0) return;
            say_load(left_percent(), 300);
            return;
        }
        if (!load_on_) return;
        load_on_ = false;                                  // all there, but for what can't be: said once, then by its pad
        for (int r = 0; r < kRows; r++) if (stems_.holds(r) && stems_.missing(r)) { say_why(kVoice3, r); return; }
        for (int i = 0; i < Shapes::kSounds; i++) if (broken_ >> i & 1u) { say_why(sound_track(i), i < kRows ? i : i - kRows - kVoiceTracks); return; }
    }
    uint32_t why_until_ = 0;                               // (what a pad can't play, said until then)
    void say_load(int percent, uint32_t ms) {
        say_part(english() ? "LOAD" : "CHARGE", percent, ms);
        why_until_ = show_until_;
    }
    void say_part(const char *what, int percent, uint32_t ms) {   // "CHARGE 45%"
        label(shown_, what, percent, false), add_mark(shown_, '%');
        show_until_ = now_ + ms;
    }
    void say_why(int t, int row) {                         // "TRK7 PAD4 ILLISIBLE"; SPLIT, KEY: their one sound
        char text[22] = "TRK0 PAD0";
        int at = 0;
        while (kTrackOrder[at] != t) at++;
        text[3] = char('1' + at);
        if (t == kVoice || t == kVoice2) text[4] = 0;
        else text[8] = char('1' + row);
        const bool stem = t == kVoice3 && stems_.holds(row);
        add_say(text, stem && stems_.pad(row) == StemTracks::kMissing ? "ABSENT" : stem && stems_.pad(row) == StemTracks::kNoRoom ? "SANS PLACE" : "ILLISIBLE");
        show_text(text);
        why_until_ = show_until_ = now_ + 4000;
    }
    // A pad pressed whose sound isn't there: why. (Another one, all right: that no longer.)
    void say_not_there(int row) {
        if (show_until_ == why_until_) show_until_ = now_;
        if (track_ == kVoice3 && stems_.holds(row)) {
            if (stems_.missing(row)) say_why(kVoice3, row);
            else if (stems_.pad(row) != StemTracks::kPlays) say_load(stems_.percent(), 1000);
            return;
        }
        const int i = track_ == kDrums ? row : track_ == kVoice ? kRows : track_ == kVoice2 ? kRows + 1 : track_ == kVoice3 ? kRows + kVoiceTracks + row : -1;
        if (i < 0) return;
        if ((broken_ >> i & 1u) && groove_.made_length(i) > 1) broken_ &= ~(1u << i);   // (another in its place since)
        if (broken_ >> i & 1u) say_why(track_, row);
        else if (load_shapes_ && shapes_.busy(i)) say_load(left_percent(), 1000);
    }
    void draw_opening(enaga::Canvas &canvas) {
        const int to = opening_to();
        const bool reads = reader_.on();
        char text[24];
        canvas.clear();
        canvas.rect(0, 0, 128, 11, 15);
        if (to >= kChainFirst) label(text, "PLACE", chain_at_ + 1, false);
        else label(text, "MORCEAU", slot_number(to), false);
        canvas.text(2, 2, text, 0);
        if (const char *const name = song_name(to)) canvas.text(126 - 6 * text_length(name), 2, name, 0);
        const int p = reader_.percent() > 99 ? 99 : reader_.percent();
        if (reads) label(text, english() ? "LOAD" : "CHARGE", p, false), add_mark(text, '%');   // (10 letters at most, this big)
        const char *const big = reads ? text : tr(copy_state_ != kNoCopy ? "COPIE..." : "SAUVE...");
        big_text(canvas, 64 - 6 * text_length(big), 28, big, 15, 2);
        canvas.rect(2, 50, 124, 7, 4), canvas.rect(3, 51, 122, 5, 0);
        if (reads) canvas.rect(3, 51, 122 * p / 100, 5, 15);
        else say(canvas, 2, 62, "PUIS IL S'OUVRE", 9);
        for (int i = 0; i < kTrackCount; i++) {            // its tracks, lit once all they need is there
            const int t = kTrackOrder[i], x = 2 + i * 18;
            bool there = reads && reader_.there(0) && p > 0;
            for (int k = 0; k < kOpenCount && there; k++) if (k < kOpenSounds || sound_track((k - kOpenSounds) % Shapes::kSounds) == t) there = reader_.there(k);
            canvas.rect(x, 78, 16, 25, there ? 15 : 2);
            icon(canvas, x + 2, 81, track_icon(t), kIconSize, there ? 0 : 6);
            const char n[2] = {char('1' + i), 0};
            canvas.text(x + 5, 94, n, there ? 0 : 6);
        }
        if (play_waits_) say_mid(canvas, 64, 113, "PLAY ATTEND", (now_ / 250) % 2 ? 15 : 9);
    }
    static void add_mark(char *t, char c) { while (*t) t++; *t++ = c, *t = 0; }
