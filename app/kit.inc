    // ---- The user's own drum sounds (simon, 25 Dec), F8 on TRK 1. Its page SON: the chosen drum's VOLUME, DEBUT, FIN, HAUTEUR over the
    // sound's shape, as SPLIT's and the LOOPER's. And on INSTRU, under the kits, IMPORTER UN KIT: the card's folders (kits.hpp), then one's
    // files, all of them on the 8 pads or one on the pad chosen. The music stopped only: no card while playing. Included in EasyDaw (app.cpp),
    // after tape.inc.
    static constexpr int kCutT = 87;               // DEBUT, FIN of a drum's recorded sound (87-88, the drum chosen: Groove::kDrumCut)
    static bool cut_target(int t) { return t == kCutT || t == kCutT + 1; }
    static constexpr int kDrumFour = 12;           // (four_shown: the page SON's)
    static constexpr int8_t kDrumFourT[4] = {16, kCutT, kCutT + 1, 0};
    bool pencil_sound() const { return pencil_pages() && track_ == kDrums && pencil_page_ == 2 && !simple(); }
    // The drums' pages from left to right: INSTRU, SON, ETIRER (0, 2, 1: ETIRER is 1 for every track).
    static constexpr int kDrumPages[3] = {0, 2, 1};
    int drum_page() const { return pencil_page_ == 0 ? 0 : pencil_page_ == 2 ? 1 : 2; }
    void drum_page_turn(int way) {
        const int to = drum_page() + way;
        pencil_page_ = uint8_t(kDrumPages[to < 0 ? 0 : to > 2 ? 2 : to]);
    }
    bool own_sound(int row) const { return groove_.made_length(row) > 1; }
    bool own_sounds() const { for (int r = 0; r < kRows; r++) if (own_sound(r)) return true; return false; }
    // A drum's sound changes: DEBUT and FIN were the last one's.
    void drum_whole(int row) {
        for (int k = Groove::kDrumCut + row * 2; k < Groove::kDrumCut + row * 2 + 2; k++) {
            groove_.clear_strip_movements(kDrums, k);
            groove_.set_strip(kDrums, k, Groove::strip_start(kDrums, k));
        }
        kit_rows_ = uint8_t(kit_rows_ & ~(1u << row));
        wave_key_[0] = 0xffffffffu;
    }
    void drum_sound_turn(int k, int delta) {
        if (!one_drum()) { show_text("TOUCHE UN PAD: SON"); return; }
        if (cut_target(kDrumFourT[k]) && !own_sound(selected_[kDrums])) { show_text("TES SONS SEULEMENT"); return; }
        target_turn(kDrumFourT[k], delta);
    }
    // The page's keys: UP/DOWN the pad, OK hears it (as ETIRER's).
    bool pencil_sound_key(int key) {
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
            if (one_drum()) selected_[kDrums] = (selected_[kDrums] + (key == ENAGA_KEY_DOWN ? 1 : kRows - 1)) % kRows;
            drum_one_ = selected_[kDrums];
        }
        if (key == ENAGA_KEY_OK || ((key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) && !song_clock_.running())) hear_shape();
        return key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_OK || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT ||
               (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D);
    }
    void draw_pencil_sound(enaga::Canvas &canvas) {
        const int row = selected_[kDrums];
        if (!one_drum()) {
            say(canvas, 2, 31, "TOUCHE UN PAD: SON", 15);
        } else {
            const bool own = own_sound(row);
            const float *data = nullptr;
            uint32_t n = 0;
            const bool sound = own && pad_sound(kDrums, row, &data, &n);
            for (int k = 0; k < 4; k++) {
                const int y = 31 + k * 10, t = kDrumFourT[k];
                const bool cut = cut_target(t), off = cut && !own;
                char letter[2] = {char('A' + k), 0}, text[16] = "-";
                canvas.rect(0, y - 1, 9, 9, off ? 5 : 15);
                say(canvas, 2, y, letter, 0);
                named(canvas, 11, y, kLoopKnobName[k], off ? 5 : 15);
                int lo, hi;
                target_range(t, &lo, &hi);
                const int v = target_value(t);
                if (cut && sound) seconds(text, kDrums, row, v, n);
                else if (!cut) target_text(text, t);
                if (k < 3 && !off) {
                    canvas.rect(62, y + 2, 26, 3, 3);
                    if (cut) canvas.rect(62 + (v - lo) * 25 / (hi - lo), y + 1, 1, 5, 15);
                    else canvas.rect(62, y + 2, (v - lo) * 26 / (hi - lo), 3, 15);
                }
                if (target_moving(t)) auto_mark(canvas, 50, y, 11);
                say_right(canvas, 128, y, text, off ? 5 : 15);
            }
            say(canvas, 2, 74, row_name(row), 15);
            if (sound) {
                int from = target_value(kCutT), to = target_value(kCutT + 1);
                if (from > to) { const int c = from; from = to, to = c; }
                const int a = (from + kSoundMax) * 123 / (2 * kSoundMax), b = (to + kSoundMax) * 123 / (2 * kSoundMax);
                draw_wave(canvas, row, 84, data, n, 15, a, b);
                canvas.rect(2 + a, 83, 1, 24, 15), canvas.rect(2 + b, 83, 1, 24, 15);
            } else if (!own) {
                say(canvas, 2, 86, "UN SON DU KIT.", 9);
                say(canvas, 2, 96, "LE TIEN: PAD + REC", 9);
            }
        }
        if (now_ < show_until_) canvas.rect(0, 109, 128, 9, 0), say(canvas, 2, 110, shown_, 15);
        else if (one_drum()) band_line(canvas, 2, 110, "OK:ECOUTE CLR:DEFAUT");
    }

    // ---- The import. kit_view_: the line under the list, the folders, one's files.
    enum KitView : uint8_t { kKitNone, kKitLine, kKitFolders, kKitFiles };
    bool kit_open() const { return kit_view_ >= kKitFolders && mode_ == kTrack && track_ == kDrums; }
    bool kit_line() const { return kit_view_ == kKitLine; }
    void kit_close() {
        if (kit_view_ >= kKitFolders) {
            if (preview_on_) stop_preview();
            kits_.close();
        }
        kit_view_ = kKitNone, kit_all_ = false, kit_lay_ = -1, kit_hear_ = false;
    }
    // UP/DOWN on the list: past its last sound (or before its first), the line. True: it was for it. `at` the list's place, `all` how many.
    bool kit_arrow(int d, int at, int all) {
        if (kit_line()) { kit_view_ = kKitNone; return at != (d > 0 ? all - 1 : 0); }   // (from the end it was come to: on round the list)
        if (at != (d > 0 ? all - 1 : 0)) return false;
        kit_view_ = kKitLine;
        return true;
    }
    void kit_enter() {
        if (song_clock_.running()) { show_text("STOP D'ABORD"); return; }
        end_preview_note();
        kits_.open();
        kit_view_ = kKitFolders, kit_at_ = 0;
    }
    void end_preview_note() { if (preview_.active) end_preview(); }
    void kit_back() {                              // CLR: one step back
        if (kits_.loading() || kits_.ready()) { kits_.drop(), kit_lay_ = -1; show_text("IMPORT ANNULE"); return; }
        if (preview_on_) stop_preview();
        kit_hear_ = false;
        if (kit_view_ == kKitFiles) { kit_at_ = kits_.chosen() < 0 ? 0 : kits_.chosen(), kits_.open(), kit_view_ = kKitFolders; return; }
        kit_close(), kit_view_ = kKitLine;
    }
    int kit_lines() const { return kit_view_ == kKitFolders ? kits_.folders() : kits_.files() ? kits_.files() + 1 : 0; }   // (the files: the whole kit first)
    bool kit_key(int key) {
        if (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT) { kit_close(); return false; }   // (another page)
        if (kits_.loading() || kits_.ready()) return true;
        const int n = kit_lines();
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) {
            if (!n) return true;
            if (key == ENAGA_KEY_UP) kit_at_ = (kit_at_ + n - 1) % n;
            else if (key == ENAGA_KEY_DOWN) kit_at_ = (kit_at_ + 1) % n;
            else kit_at_ += key == ENAGA_KEY_RIGHT ? 8 : -8, kit_at_ = kit_at_ < 0 ? 0 : kit_at_ >= n ? n - 1 : kit_at_;
            if (kit_view_ == kKitFiles) kit_hear_ = true, kit_turned_ = now_;
            return true;
        }
        if (key == ENAGA_KEY_OK && kits_.there() && n) {
            if (kit_view_ == kKitFolders) {
                kits_.open(kit_at_), kit_view_ = kKitFiles;
                kit_at_ = 0;
                return true;
            }
            kit_all_ = kit_at_ == 0;
            if (!kit_all_ && kits_.file(kit_at_ - 1).frames == 0) { show_text("WAV ILLISIBLE"); return true; }
            bool lost = false;                     // a sound recorded there (not one put by an import just before): asked first
            for (int r = 0; r < kRows; r++) if (kit_takes(r) && own_sound(r) && !(kit_rows_ >> r & 1u)) lost = true;
            if (lost) ask(kAskKit); else kit_load();
            return true;
        }
        return key == ENAGA_KEY_OK || key == ENAGA_KEY_PUSH_VALUE || (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D);
    }
    bool kit_takes(int row) const { return kit_all_ ? row < kits_.whole() : row == selected_[kDrums]; }
    void kit_load() {
        if (!kit_open() || kit_view_ != kKitFiles) return;
        if (preview_on_) stop_preview();
        kit_hear_ = false;
        kit_row_ = kit_all_ ? 0 : selected_[kDrums];
        if (kit_all_) kits_.load(0, kits_.whole()); else kits_.load(kit_at_ - 1, 1);
        kit_lay_ = 0, kit_put_ = 0;
    }
    // Each pass: the card's answers, the file chosen heard, and once all are read, one sound a pass onto its pad.
    void watch_kits() {
        if (kit_view_ == kKitNone) return;
        const bool here = (mode_ == kTrack || (mode_ == kHelp && help_back_ == kTrack)) && track_ == kDrums && pencil_page_ == 0 && !simple();
        if (!here) { kit_close(); return; }
        if (kit_line()) return;
        if (song_clock_.running()) { kit_close(); show_text("IMPORT: STOP D'ABORD"); return; }   // (no card while playing)
        kits_.step();
        if (preview_on_ && now_ - kit_heard_at_ > kRecordMaxFrames / 48) stop_preview();   // (what a pad would keep of it)
        if (kit_hear_ && now_ - kit_turned_ > 120 && !kits_.loading() && kits_.there()) { kit_hear_ = false; kit_hear(); }
        if (kit_lay_ < 0 || !kits_.ready()) return;
        if (kit_lay_ < kits_.count()) {
            const int row = (kit_row_ + kit_lay_) % kRows;
            if (kits_.sound(kit_lay_)) kit_put(row, kits_.sound(kit_lay_), kits_.length(kit_lay_)), kit_put_++;
            kit_lay_++;
            return;
        }
        const bool full = kits_.full();
        const int all = kits_.count();
        kits_.drop();
        kit_lay_ = -1;
        if (kit_put_ < all) show_text(full ? "MEMOIRE PLEINE" : kit_all_ ? "DES WAV ILLISIBLES" : "WAV ILLISIBLE");
        else if (kit_all_) said("KIT IMPORTE", "TOUCHE LES PADS", false);
        else show_text("SON IMPORTE");
        if (kit_put_) groove_.hit(kDrums, kit_row_, 80);
    }
    void kit_put(int row, const float *x, uint32_t n) {
        const float gain = kits_.gain();
        groove_.set_sample_length(row, 0);
        shapes_.reset(row);
        drum_whole(row);
        float *const to = groove_.sample_frames(row);
        n = n > kRecordMaxFrames ? uint32_t(kRecordMaxFrames) : n;
        for (uint32_t i = 0; i < n; i++) to[i] = x[i] * gain;
        groove_.set_sample_length(row, n);
        keeper_.mark(sound_file_name(row), to, n);
        kit_rows_ = uint8_t(kit_rows_ | 1u << row);
    }
    void kit_hear() {
        if (preview_on_) stop_preview();
        const int i = kit_at_ - 1;
        if (kit_view_ != kKitFiles || i < 0 || i >= kits_.files() || export_state_ != 0) return;
        if (!preview_ring_) preview_ring_ = new uint8_t[1u << 18];
        if (!preview_ring_) return;
        char path[ENAGA_FILE_PATH_MAX + 1];
        kits_.path(kits_.chosen(), kits_.file(i).name, path, sizeof path);
        if (preview_player_.open(path, preview_ring_, 1u << 18) < 0) return;
        preview_on_ = true, live_seek_ = false, kit_heard_at_ = now_;
    }
    // CLR on INSTRU: the user's sounds taken off, the kit's come back (the one of the pad chosen, or all).
    void ask_own() {
        ask_row_ = one_drum() ? selected_[kDrums] : -1;
        if (ask_row_ >= 0 ? own_sound(ask_row_) : own_sounds()) ask(kAskOwn); else show_text("RIEN A EFFACER");
    }
    void drop_own() {
        for (int r = 0; r < kRows; r++)
            if ((ask_row_ < 0 || r == ask_row_) && own_sound(r)) drum_plain(r);
        show_text(ask_row_ < 0 ? "SONS D'ORIGINE" : "SON D'ORIGINE");
        if (!song_clock_.running()) groove_.hit(kDrums, selected_[kDrums], 80);
    }
    void drum_plain(int row) {                     // its kit's drum again
        groove_.set_sample_length(row, 0);
        shapes_.reset(row);
        drum_whole(row);
        keeper_.mark(sound_file_name(row), nullptr, 0);
    }
    // A file's name without .WAV, `most` letters; a folder's.
    static void kit_name(char *out, const char *from, int most, bool file) {
        int n = 0;
        while (from[n]) n++;
        if (file && n > 4 && from[n - 4] == '.') n -= 4;
        plain_text(out, from, n < most ? n : most);
    }
    void draw_kit_line(enaga::Canvas &canvas, int y) {
        if (kit_line()) canvas.rect(0, y - 1, 128, 9, 15);
        icon(canvas, 3, y, small_icon("@folder"), 7, kit_line() ? 0 : 9);
        say(canvas, 16, y, one_drum() ? "IMPORTER UN SON" : "IMPORTER UN KIT", kit_line() ? 0 : 9);
    }
    void draw_kits(enaga::Canvas &canvas) {
        char text[24];
        const bool files = kit_view_ == kKitFiles;
        const int n = kit_lines(), rows = files ? 9 : 7, high = files ? 9 : 11, top = files ? 30 : 32;
        if (files && kits_.chosen() >= 0) kit_name(text, kits_.folder(kits_.chosen()), 20, false), canvas.text(64 - 3 * text_length(text), 20, text, 0);
        else say_mid(canvas, 64, 20, "MES KITS", 0);
        const int first = n <= rows || kit_at_ < rows / 2 ? 0 : kit_at_ > n - 1 - rows / 2 ? n - rows : kit_at_ - rows / 2;
        for (int line = 0; line < rows && first + line < n; line++) {
            const int i = first + line, y = top + line * high;
            const bool at = i == kit_at_;
            if (at) canvas.rect(0, y - 1, 128, 9, 15);
            if (!files) {
                icon(canvas, 3, y, small_icon("@folder"), 7, at ? 0 : 9);
                kit_name(text, kits_.folder(i), 15, false);
                canvas.text(16, y, text, at ? 0 : 9);
                if (kits_.inside(i) >= 0) label(text, "", kits_.inside(i), false), say_right(canvas, 126, y, text, at ? 0 : 6);
                continue;
            }
            if (i == 0) {
                const int all = kits_.whole();
                if (all == kRows) say(canvas, 2, y, "LES 8 SUR LES 8 PADS", at ? 0 : 15);
                else if (all == 1) say(canvas, 2, y, "TOUT: PAD 1", at ? 0 : 15);
                else {
                    const char *const w = tr("TOUT: PADS 1 A");
                    int c = 0;
                    for (; w[c]; c++) text[c] = w[c];
                    text[c++] = ' ', text[c++] = char('0' + all), text[c] = 0;
                    canvas.text(2, y, text, at ? 0 : 15);
                }
                continue;
            }
            const Kits::File &f = kits_.file(i - 1);
            const bool cut = Kits::cut(f);
            label(text, "", i, false);
            canvas.text(i < 10 ? 2 : 0, y, text, at ? 0 : 6);
            kit_name(text, f.name, cut ? 8 : 14, true);
            canvas.text(14, y, text, at ? 0 : 11);
            if (!f.frames) { say_right(canvas, 126, y, kits_.there() ? "?" : "", at ? 0 : 6); continue; }
            const uint32_t tenths = ((cut ? uint32_t(kRecordMaxFrames) : f.frames) + 2400u) / 4800u;
            char secs[5] = {char('0' + tenths / 10 % 10), '.', char('0' + tenths % 10), 'S', 0};
            say_right(canvas, 126, y, secs, at ? 0 : cut ? 15 : 6);
            if (cut) say(canvas, 66, y, "COUPE", at ? 0 : 15);
        }
        if (!n && kits_.there()) {
            say(canvas, 2, 34, files ? "AUCUN WAV DEDANS" : "AUCUN DOSSIER", 15);
            if (!files) {
                say(canvas, 2, 48, "SUR LA CARTE, UN", 9);
                say(canvas, 2, 58, "DOSSIER DE WAV DANS:", 9);
                canvas.text(2, 72, "ENAGA/DATA/EASYDAW/", 11);
                canvas.text(2, 82, "KITS", 11);
            }
        }
        if (kits_.loading() || kit_lay_ >= 0) {
            label(text, "CHARGE", kits_.done() < kits_.count() ? kits_.done() + 1 : kits_.count(), false);
            int c = 0;
            while (text[c]) c++;
            text[c++] = '/', text[c++] = char('0' + kits_.count() % 10), text[c] = 0;
            canvas.rect(0, 110, 128, 9, 0), canvas.text(2, 111, text, 15);
        } else if (now_ < show_until_) say(canvas, 2, 111, shown_, 15);
        else if (!kits_.there()) say(canvas, 2, 111, "LECTURE DE LA CARTE", 9);
        else if (!n) band_line(canvas, 2, 111, "CLR:RETOUR");
        else if (!files) band_line(canvas, 2, 111, "OK:OUVRE CLR:RETOUR");
        else if (kit_at_ == 0) band_line(canvas, 2, 111, "OK:TOUT LE KIT");
        else {
            static const char *const kOnPad[kRows] = {"OK:SUR LE PAD 1", "OK:SUR LE PAD 2", "OK:SUR LE PAD 3", "OK:SUR LE PAD 4",
                                                      "OK:SUR LE PAD 5", "OK:SUR LE PAD 6", "OK:SUR LE PAD 7", "OK:SUR LE PAD 8"};
            band_line(canvas, 2, 111, kOnPad[selected_[kDrums]]);
        }
    }
