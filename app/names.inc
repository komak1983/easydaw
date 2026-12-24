// In EasyDaw (app.cpp): the names, a song's (F4, MORCEAUX) and a recording's (PRISES), and the list of songs. (simon, 24 Dec: 16 STEP
// and 15 pads are 31 keys, a keyboard, with a few drawings.) VALUE pushed opens it: A to P the STEPs, Q to W the TRK pads, X Y Z and
// the 5 drawings the lower ones; OCTAVE + the numbers, OCTAVE - the letters; the screen shows the keys as they lie. Nothing plays
// from the pads meanwhile; PLAY and STOP work. Only what a file's name takes on any computer: the export carries the song's name.
    static constexpr int kTitle = 7, kKeyboard = 31, kLetterKeys = kKeyboard - 5;
    enum : int { kWriteNone = -2, kWriteTake = -1, kWriteChain = -3 };       // else the song's slot
    static constexpr const char *kSigns = "1234567890-+!()";
    bool writing() const { return write_to_ != kWriteNone && mode_ == kSongs; }
    int write_most() const { return write_to_ == kWriteTake ? 8 : kTitle; }

    bool song_here(int i) const { return i >= 0 && i < kAllSlots && (has_song_[i] || i == slot()); }
    const char *song_name(int which) const { return which >= 0 && which < kAllSlots && title_[which][0] ? title_[which] : nullptr; }
    void set_title(int which, const char *name) {
        char *const to = title_[which];
        int n = 0;
        for (; name && name[n] && n < kTitle; n++) to[n] = name[n];
        for (int i = n; i <= kTitle; i++) to[i] = 0;
        keep_small(which < kSlots ? kSmallTitles : kSmallSongs);
    }
    // As the songs' screen opens: read once; a song gone from the card leaves no name to the next one there.
    void read_titles() {
        if (!titles_read_) {
            titles_read_ = true;
            if (!load_titles(title_[0], kTitlesBytes)) __builtin_memset(title_, 0, kTitlesBytes);
            for (int i = 0; i < kSlots; i++) mend_title(title_[i]);
        }
        for (int i = 0; i < kSlots; i++) if (!song_here(i)) title_[i][0] = 0;
        for (uint8_t &i : favourite_) i = i < kFavourites ? i : 0;
    }
    static void mend_title(char *t) {
        t[kTitle] = 0;
        for (int i = 0; i < kTitle; i++) if (t[i] && !can_write(t[i])) t[i] = 0;
    }
    // SONGS.BIN: the last song (F4's middle page), the 16 songs' names and icons, and their morceaux's.
    static constexpr uint32_t kTitlesBytes = uint32_t(kSlots) * (kTitle + 1), kOwnSlots = uint32_t(kAllSlots - kChainFirst);
    struct ChainNames {
        static constexpr uint32_t kMagic = 0x314D4E53u;    // "SNM1"
        uint32_t magic = 0, last = 0;
        char song[kChains][kTitle + 1] = {}, title[kOwnSlots][kTitle + 1] = {};
        uint8_t song_icon[kChains] = {}, icon[kOwnSlots] = {};
    };
    ChainNames chain_names_;
    int chain_last_ = 0;
    bool chain_names_read_ = false, chain_kept_[kChains] = {};   // (kept: it is on the card)
    void read_chain_names() {
        if (chain_names_read_) return;
        chain_names_read_ = true;
        ChainNames &n = chain_names_;
        if (!load_chain_names(&n, sizeof n) || n.magic != ChainNames::kMagic) n = ChainNames();
        n.magic = ChainNames::kMagic;
        chain_last_ = n.last < uint32_t(kChains) ? int(n.last) : 0;
        for (int i = 0; i < kChains; i++) {
            mend_title(n.song[i]);
            if (n.song_icon[i] >= kFavourites) n.song_icon[i] = 0;
            chain_kept_[i] = chain_there(i) || (i < 4 && load_old_chain(i, file_, chain::Chain::bytes()));
            render_pending();
        }
        for (uint32_t i = 0; i < kOwnSlots; i++) {
            mend_title(n.title[i]);
            copy_bytes(title_[kChainFirst + i], n.title[i], kTitle + 1);
            favourite_[kChainFirst + i] = n.icon[i] < kFavourites ? n.icon[i] : uint8_t(0);
        }
    }
    void keep_chain_names() {
        if (!chain_names_read_) return;
        ChainNames &n = chain_names_;
        n.last = uint32_t(chain_last_);
        copy_bytes(n.title, title_[kChainFirst], uint32_t(sizeof n.title));
        copy_bytes(n.icon, favourite_ + kChainFirst, uint32_t(sizeof n.icon));
        kept(save_chain_names(&n, sizeof n));
    }
    // "SONG 3", or its name after its number.
    void chain_name(char *out, int which, bool named = true) const {
        const char *const own = which >= 0 && which < kChains && named && chain_names_.song[which][0] ? chain_names_.song[which] : nullptr;
        if (which < 0 || which >= kChains) { copy_bytes(out, english() ? "SET" : "SONG", english() ? 4 : 5); return; }
        label(out, own ? "" : english() ? "SET" : "SONG", which + 1, false);
        if (!own) return;
        int n = text_length(out);
        out[n++] = ' ';
        copy_bytes(out + n, own, uint32_t(text_length(own)) + 1);
    }
    void write_chain() { write_open(kWriteChain, chain_names_.song[chain_song_], chain_names_.song_icon[chain_song_]); }
    // The list the arrows go through: the 64, or the 16 of a song.
    int list_base() const { return in_folder() ? chain_first() : 0; }
    int list_size() const { return in_folder() ? kBankSlots : kSlots; }
    void list_move(int by) { song_cursor_ = list_base() + (song_cursor_ - list_base() + by + list_size()) % list_size(); }
    static bool can_write(char c) {
        if (c == ' ' || (c >= 'A' && c <= 'Z')) return true;
        for (const char *s = kSigns; *s; s++) if (*s == c) return true;
        return false;
    }
    void forget_title(int which) {
        tempos_[which] = 0;
        if (title_[which][0]) set_title(which, nullptr);
        if (favourite_[which]) favourite_[which] = 0, keep_small(which < kSlots ? kSmallFavourites : kSmallSongs);
    }
    // A song copied whole: its name too, with the next number (DEPART, DEPART2), so that the list tells them apart.
    void copy_title(int from, int to) {
        if (from < 0 || to < 0 || from >= kAllSlots || to >= kAllSlots || from == to) return;
        tempos_[to] = 0;                                   // (read again)
        const char *const was = song_name(from);
        if (!was) { set_title(to, nullptr); return; }
        const int first = to < kSlots ? 0 : to / kBankSlots * kBankSlots, past = to < kSlots ? kSlots : first + kBankSlots;   // (the list it goes into)
        const auto there = [&](const char *name) { for (int i = first; i < past; i++) if (i != to && song_here(i) && same_name(title_[i], name)) return true; return false; };
        if (from < first || from >= past) {                // (from another list: its icon too, and its name as it is if it can be)
            if (favourite_[from] != favourite_[to]) favourite_[to] = favourite_[from], keep_small(to < kSlots ? kSmallFavourites : kSmallSongs);
            if (!there(was)) { set_title(to, was); return; }
        }
        char name[kTitle + 1] = {};
        int n = text_length(was);
        copy_bytes(name, was, uint32_t(n));
        if (n > 1 && name[n - 1] >= '2' && name[n - 1] <= '9') n--;
        if (n == kTitle) n--;
        for (char c = '2'; c <= '9'; c++) {
            name[n] = c, name[n + 1] = 0;
            if (!there(name)) break;
        }
        set_title(to, name);
    }

    // ---- the keyboard ----
    void write_open(int to, const char *now, int drawing) {
        write_to_ = to, write_icon_ = drawing, signs_ = false, write_pad_ = -1;
        write_n_ = 0;
        for (; now && now[write_n_] && write_n_ < write_most(); write_n_++) write_[write_n_] = now[write_n_];
        write_[write_n_] = 0;
        write_at_ = write_n_;
        show_until_ = now_;
    }
    void write_song(int which) {
        if (!song_here(which)) { show_text("MORCEAU VIDE"); return; }
        write_open(which, song_name(which), favourite_[which]);
    }
    void write_take() {
        if (live_count_ == 0 || on_folder()) return;
        stop_preview();
        write_open(kWriteTake, live_label(lives_[live_cursor_].name), live_icon(lives_[live_cursor_].name));
    }
    void write_icon(int drawing) { write_icon_ = drawing; }
    void write_done() {
        while (write_n_ > 0 && write_[write_n_ - 1] == ' ') write_[--write_n_] = 0;   // (no spaces at the ends)
        const char *name = write_;
        while (*name == ' ') name++;
        if (write_to_ == kWriteTake) {
            set_live_label(lives_[live_cursor_].name, name);
            set_live_icon(lives_[live_cursor_].name, write_icon_);
        } else if (write_to_ == kWriteChain) {
            char *const to = chain_names_.song[chain_song_];
            int n = 0;
            for (; name[n] && n < kTitle; n++) to[n] = name[n];
            for (; n <= kTitle; n++) to[n] = 0;
            chain_names_.song_icon[chain_song_] = uint8_t(write_icon_);
            keep_small(kSmallSongs);
        } else {
            set_title(write_to_, name);
            favourite_[write_to_] = uint8_t(write_icon_);
            keep_small(write_to_ < kSlots ? kSmallFavourites : kSmallSongs);
        }
        write_to_ = kWriteNone;
        show_text("NOM GARDE");
    }
    void write_letter(char c) {
        if (write_at_ >= write_most()) { show_text(write_most() == 8 ? "8 LETTRES AU PLUS" : "7 LETTRES AU PLUS"); return; }
        write_[write_at_++] = c;
        if (write_at_ > write_n_) write_n_ = write_at_, write_[write_n_] = 0;
    }
    char letter_of(int k) const { return k < 0 || k >= kLetterKeys ? char(0) : !signs_ ? char('A' + k) : k < text_length(kSigns) ? kSigns[k] : char(0); }
    void write_touch(int k) {                              // the keyboard's keys, from the top left
        if (k >= kLetterKeys) { const int own = k - kLetterKeys + 1; write_icon(write_icon_ == own ? 0 : own); return; }   // (again: none)
        if (const char c = letter_of(k)) write_letter(c);
    }
    void write_pad(int pad, int velocity) {
        wrote_pads_ |= uint16_t(1u << pad);
        const uint32_t at = enaga::event_ms();
        if (velocity < kTrackPadFloor || (pad == write_pad_ && at - write_pad_at_ < 80)) return;   // (a brush; one touch that lands twice)
        write_pad_ = pad, write_pad_at_ = at;
        const int row = row_of_pad(pad);
        if (row >= 0) { write_touch(16 + kTrackPads + row); return; }
        for (int i = 0; i < kTrackPads; i++) if (kTrackPad[i] == pad) write_touch(16 + i);
    }
    bool write_key(int key) {                              // true: used (PLAY, STOP and the help: as everywhere)
        if (key == ENAGA_KEY_F5 || key == ENAGA_KEY_F6 || key == ENAGA_KEY_F3 || key == ENAGA_KEY_F1) return false;
        if (func_) func_used_ = true;
        if (key >= 0 && key < ENAGA_KEY_COUNT) key_long_[key] = true;   // (its letting go: nothing)
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) { write_touch(key - ENAGA_KEY_STEP1); return true; }
        switch (key) {
        case ENAGA_KEY_OCTAVE_RIGHT: signs_ = true; break;
        case ENAGA_KEY_OCTAVE_LEFT: signs_ = false; break;
        case ENAGA_KEY_LEFT: if (write_at_ > 0) write_at_--; break;
        case ENAGA_KEY_RIGHT: if (write_at_ < write_n_) write_at_++; else write_letter(' '); break;
        case ENAGA_KEY_CLR:                                // the letter before the cursor
            if (write_at_ == 0) break;
            for (int i = write_at_ - 1; i < write_n_; i++) write_[i] = write_[i + 1];
            write_at_--, write_n_--;
            break;
        case ENAGA_KEY_OK: case ENAGA_KEY_PUSH_VALUE: write_done(); break;
        case ENAGA_KEY_F2: case ENAGA_KEY_UP: case ENAGA_KEY_DOWN: case ENAGA_KEY_PUSH_A: case ENAGA_KEY_PUSH_B: case ENAGA_KEY_PUSH_C: case ENAGA_KEY_PUSH_D: break;
        default: write_to_ = kWriteNone; show_text("NOM PAS CHANGE"); break;   // (F4, F7, F8, the tabs' keys: left as it was)
        }
        return true;
    }
    void draw_writing(enaga::Canvas &canvas) {
        char what[22];
        if (write_to_ == kWriteTake) say(canvas, 4, 20, "NOM DE LA PRISE", 9);
        else {
            const bool song = write_to_ == kWriteChain;
            const char *const title = song ? (english() ? "NAME OF SET " : "NOM DE LA SONG ") : english() ? "NAME OF SONG " : "NOM DU MORCEAU ";
            const int n = text_length(title);
            copy_bytes(what, title, uint32_t(n));
            label(what + n, "", song ? chain_song_ + 1 : slot_number(write_to_), false);
            canvas.text(4, 20, what, 9);
        }
        if ((now_ / 300) % 2 && write_at_ < write_most()) canvas.rect(4 + 12 * write_at_, 45, 10, 2, 15);
        canvas.text(4, 30, write_, 15, 2);                 // (never through tr: a name is the player's own)
        if (write_icon_) icon(canvas, 110, 30, small_icon(kFavouriteIcons[write_icon_]), 7, 15, 2);
        static constexpr int kLine[5] = {0, 8, 16, 23, 31};
        for (int r = 0; r < 4; r++)
            for (int k = kLine[r]; k < kLine[r + 1]; k++) {
                const int x = (k - kLine[r]) * 16 + (r == 2 ? 8 : 0), y = 51 + r * 14 + (r > 1 ? 2 : 0);
                const char c[2] = {letter_of(k), 0};
                const int drawing = k - kLetterKeys + 1;
                const bool on = drawing > 0 && drawing == write_icon_;
                canvas.rect(x + 1, y, 14, 12, on ? 15 : drawing > 0 || c[0] ? 4 : 1);
                if (drawing > 0) icon(canvas, x + 4, y + 2, small_icon(kFavouriteIcons[drawing]), 7, on ? 0 : 15);
                else if (c[0]) canvas.text(x + 5, y + 2, c, 15);
            }
        const bool told = now_ < show_until_;
        say(canvas, 4, 111, told ? shown_ : signs_ ? "OCTAVE-:LETTRES" : "OCTAVE+:CHIFFRES", told ? 15 : 9);
        say(canvas, 4, 120, "CLR:EFFACE  OK:GARDE", 9);
    }
    void write_lights() {
        for (int k = 0; k < kSteps; k++) enaga::step_led(k + 1, 0, letter_of(k) ? 6 : 0);
        for (int i = 0; i < kTrackPads; i++) { const uint8_t on = letter_of(16 + i) ? 4 : 0; enaga::pad_led(kTrackPad[i], on, on, on); }
        for (int r = 0; r < kRows; r++) {
            const int k = 16 + kTrackPads + r;
            const uint8_t on = k >= kLetterKeys ? (k - kLetterKeys + 1 == write_icon_ ? 10 : 4) : letter_of(k) ? 4 : 0;
            enaga::pad_led(kPadOfRow[r], on, k >= kLetterKeys ? on / 2 : on, k >= kLetterKeys ? 0 : on);   // (the drawings: orange)
        }
    }

    // ---- the list: 16 names at once (simon: "en liste"), two columns as the STEPs' two rows, STEP n opens the nth ----
    uint32_t list_look_ = 0;
    void look_list_tempos() {                              // a song's tempo, read off its file, one every now and then
        if (!on_list() || writing() || copy_state_ != kNoCopy || ready_on_ || song_clock_.running() || now_ - list_look_ < 60) return;
        list_look_ = now_;
        for (int k = 0; k < kBankSlots; k++) {
            const int i = song_cursor_ / kBankSlots * kBankSlots + k;
            if (i != slot() && has_song_[i] && !tempos_[i]) { look_tempo(i); return; }
        }
    }
    void draw_song_list(enaga::Canvas &canvas) {
        const int bank = song_cursor_ / kBankSlots;
        char t[24] = "DOSSIER A";
        if (in_folder()) {                                 // a song's own 16
            chain_name(t, chain_song_);
            put_text(canvas, 4, 20, t, 15);
            say_right(canvas, 125, 20, text_length(t) > 7 ? "SES 16" : "16 MORCEAUX", 9);
        } else {
            t[8] = char('A' + bank);
            say(canvas, 4, 20, t, 15);
            label(t, "", bank * kBankSlots + 1, false);
            int n = text_length(t);
            t[n++] = '-';
            label(t + n, "", (bank + 1) * kBankSlots, false);
            say_right(canvas, 125, 20, t, 9);
        }
        for (int k = 0; k < kBankSlots; k++) {
            const int i = bank * kBankSlots + k, x = k / 8 * 64, y = 31 + k % 8 * 10;
            const bool here = i == slot(), kept = song_here(i);
            if (here) canvas.rect(x, y - 1, 63, 9, 15);
            if (i == song_cursor_ && (now_ / 300) % 2) {   // the arrows' song: framed
                const uint8_t g = here ? 6 : 15;
                canvas.rect(x, y - 1, 63, 1, g), canvas.rect(x, y + 8, 63, 1, g), canvas.rect(x, y - 1, 1, 10, g), canvas.rect(x + 62, y - 1, 1, 10, g);
            }
            label(t, "", slot_number(i), false);
            canvas.text(x + (slot_number(i) < 10 ? 6 : 0) + (here ? 1 : 0), y, t, here ? 0 : kept ? 9 : 5);
            if (!kept) { canvas.rect(x + 15, y + 3, 4, 1, 4); continue; }
            const int bpm = here ? tempo_ : tempos_[i];
            if (const char *own = song_name(i)) canvas.text(x + 15, y, own, here ? 0 : 15);
            else if (bpm >= kTempoMin) label(t, "", bpm, false), copy_bytes(t + text_length(t), "BPM", 4), canvas.text(x + 17, y, t, here ? 0 : 7);
            if (favourite_[i]) icon(canvas, x + 56, y, small_icon(kFavouriteIcons[favourite_[i]]), 7, here ? 0 : 15);
        }
        if (!paste_ask_) draw_song_tabs(canvas);
        if (paste_ask_) { draw_paste(canvas); return; }
        const bool told = now_ < show_until_;
        if (!told && copy_state_ != kNoCopy) copy_waits_text(t);
        if (told || copy_state_ != kNoCopy) say(canvas, 4, 111, told ? shown_ : t, 15);
        else say_pressed(canvas, 4, 111, "OK:OUVRE VALUE*NOM", 9, 9);
    }
    char title_[kAllSlots][kTitle + 1] = {};               // (TITRES.BIN; a song's own: SONGS.BIN)
    bool titles_read_ = false;
    char write_[9] = {};
    int write_to_ = kWriteNone, write_n_ = 0, write_at_ = 0, write_icon_ = 0, write_pad_ = -1;
    uint32_t write_pad_at_ = 0;
    uint16_t wrote_pads_ = 0;                              // the pads that wrote, still down
    bool signs_ = false;                                   // the numbers' page
