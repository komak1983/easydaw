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
        name_changed(which, kSmallTitles);
    }
    // Read once, as the app opens (known.inc). Refused by the card: read again later, and its file never written over meanwhile.
    void read_titles() {
        if (titles_read_) return;
        titles_read_ = load_titles(title_[0], kTitlesBytes);
        for (int i = 0; i < kSlots; i++) mend_title(title_[i]);
    }
    static void mend_title(char *t) {
        t[kTitle] = 0;
        for (int i = 0; i < kTitle; i++) if (t[i] && !can_write(t[i])) t[i] = 0;
    }
    // SONGS/NOMS.BIN: the last song open (F4's middle page), MODE SIMPLE's too, and the songs' names and icons. (Their copies': in the songs, chain::Copy.)
    static constexpr uint32_t kTitlesBytes = uint32_t(kSlots) * (kTitle + 1);
    struct ChainNames {
        static constexpr uint32_t kMagic = 0x324D4E53u;    // "SNM2"
        uint32_t magic = 0;
        uint8_t last = 0, kid_last = 0, spare[2] = {};
        char song[kAllChains][kTitle + 1] = {};
        uint8_t song_icon[kAllChains] = {};
    };
    ChainNames chain_names_;
    int chain_last_ = 0, kid_last_ = 0;
    bool chain_names_read_ = false, chain_kept_[kAllChains] = {};   // (kept: it is on the card)
    void read_chain_names() {
        if (chain_names_read_) return;
        ChainNames &n = chain_names_;
        chain_names_read_ = load_chain_names(&n, sizeof n);
        if (n.magic != ChainNames::kMagic) n = ChainNames();
        n.magic = ChainNames::kMagic;
        chain_last_ = n.last < kChains ? n.last : 0, kid_last_ = n.kid_last < kKidChains ? n.kid_last : 0;
        for (int i = 0; i < kAllChains; i++) {
            mend_title(n.song[i]);
            if (n.song_icon[i] >= kFavourites) n.song_icon[i] = 0;
        }
    }
    void keep_chain_names() {
        if (!chain_names_read_) return;
        chain_names_.last = uint8_t(chain_last_), chain_names_.kid_last = uint8_t(kid_last_);
        kept(save_chain_names(&chain_names_, sizeof chain_names_));
    }
    // A morceau's name or icon changed: the 64's file, or the song its copy is in.
    void name_changed(int which, uint16_t file, bool turned = false) { if (which < kSlots) keep_small(file, turned); else if (own(which)) chain_edited(); }
    // "SONG 3", or its name after its number.
    void chain_name(char *out, int which, bool named = true) const {
        const char *const own = which >= 0 && which < kAllChains && named && chain_names_.song[which][0] ? chain_names_.song[which] : nullptr;
        if (which < 0 || which >= kAllChains) { copy_bytes(out, english() ? "SET" : "SONG", english() ? 4 : 5); return; }
        label(out, own ? "" : english() ? "SET" : "SONG", (which < kChains ? which : which - kChains) + 1, false);
        if (!own) return;
        int n = text_length(out);
        out[n++] = ' ';
        copy_bytes(out + n, own, uint32_t(text_length(own)) + 1);
    }
    // The recording of the whole song: under its name, else "SONG 3".
    void name_live(const char *file) {
        if (chain_song_ < 0) return;
        char name[20];
        chain_name(name, chain_song_, false);
        set_live_label(file, chain_names_.song[chain_song_][0] ? chain_names_.song[chain_song_] : name);
        if (chain_names_.song_icon[chain_song_]) set_live_icon(file, chain_names_.song_icon[chain_song_]);
    }
    void write_chain() { write_open(kWriteChain, chain_names_.song[chain_song_], chain_names_.song_icon[chain_song_]); }
    void list_move(int by) { song_cursor_ = (song_cursor_ + by + kChainFirst) % kChainFirst; }   // (the child's 32 after the 64)
    bool kid_list() const { return song_cursor_ >= kSlots; }
    static bool can_write(char c) {
        if (c == ' ' || (c >= 'A' && c <= 'Z')) return true;
        for (const char *s = kSigns; *s; s++) if (*s == c) return true;
        return false;
    }
    void forget_title(int which) {
        tempos_[which] = 0;
        if (title_[which][0]) set_title(which, nullptr);
        if (favourite_[which]) favourite_[which] = 0, name_changed(which, kSmallFavourites);
    }
    // A song copied whole: its name too, with the next number (DEPART, DEPART2), so that the list tells them apart.
    void copy_title(int from, int to) {
        if (from < 0 || to < 0 || from >= kAllSlots || to >= kAllSlots || from == to) return;
        tempos_[to] = from == slot() ? uint8_t(tempo_) : tempos_[from];
        const char *const was = song_name(from);
        if (!was) { set_title(to, nullptr); return; }
        const int first = 0, past = kSlots;                // (the list it goes into)
        const auto there = [&](const char *name) { for (int i = first; i < past; i++) if (i != to && song_here(i) && same_name(title_[i], name)) return true; return false; };
        if (from < first || from >= past) {                // (from another list: its icon too, and its name as it is if it can be)
            if (favourite_[from] != favourite_[to]) favourite_[to] = favourite_[from], name_changed(to, kSmallFavourites);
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
            name_changed(write_to_, kSmallFavourites);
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
            label(what + n, "", song ? (simple() ? chain_song_ - kChains : chain_song_) + 1 : slot_number(write_to_), false);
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
    void draw_song_list(enaga::Canvas &canvas) {
        const int bank = song_cursor_ / kBankSlots;
        char t[24] = "DOSSIER A";
        t[8] = char('A' + bank);
        const bool kid = bank * kBankSlots >= kSlots;      // (MODE SIMPLE's: OK makes a copy of one, among the 64)
        say(canvas, 4, 20, kid ? "MODE SIMPLE" : t, 15);
        label(t, "", slot_number(bank * kBankSlots), false);
        int n = text_length(t);
        t[n++] = '-';
        label(t + n, "", slot_number(bank * kBankSlots) + kBankSlots - 1, false);
        say_right(canvas, 125, 20, t, 9);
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
            if (kid && simple_icon_[i - kSlots]) icon(canvas, x + 56, y, small_icon(kKidIcons[simple_icon_[i - kSlots]]), 7, 15);
            else if (!kid && favourite_[i]) icon(canvas, x + 56, y, small_icon(kFavouriteIcons[favourite_[i]]), 7, here ? 0 : 15);
        }
        if (!paste_ask_) draw_song_tabs(canvas);
        if (paste_ask_) { draw_paste(canvas); return; }
        const bool told = now_ < show_until_;
        if (!told && copy_state_ != kNoCopy) copy_waits_text(t);
        if (told || copy_state_ != kNoCopy) say(canvas, 4, 111, told ? shown_ : t, 15);
        else if (kid) say(canvas, 4, 111, "OK: OUVRE UNE COPIE", 9);
        else say_pressed(canvas, 4, 111, "OK:OUVRE VALUE*NOM", 9, 9);
    }
    char title_[kAllSlots][kTitle + 1] = {};               // (TITRES.BIN; a song's own: SONGS.BIN)
    bool titles_read_ = false;
    char write_[9] = {};
    int write_to_ = kWriteNone, write_n_ = 0, write_at_ = 0, write_icon_ = 0, write_pad_ = -1;
    uint32_t write_pad_at_ = 0;
    uint16_t wrote_pads_ = 0;                              // the pads that wrote, still down
    bool signs_ = false;                                   // the numbers' page
