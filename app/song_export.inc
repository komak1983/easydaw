// EasyDAW, the mode song's export (simon, 26 Dec: made right with REC, touched up, then "exporter quand on est sûr que le morceau est bien",
// without playing it): the whole song into one stereo WAV, computed off line. REC held on the song's page, stopped. Included in app.cpp.
//
// It is the song as PLAY gives it, same passages, same automations, by the very same code: audio() silent (audio_off_), the main context files the
// jobs itself, one after the other as fast as they are computed, their ticks from the song's clock driven by hand (Lead::drive), and
// between two jobs does what it does while playing (watch_decks, chain_follow). What comes out goes where a recording's does
// (render_job, export_: LIVE/R001.WAV, in PRISES under the song's name). LOOP: one round.

    bool export_song_ = false;                         // the export under way is the song's
    int export_song_at_ = 0;                           // the place shown before
    uint32_t export_song_from_ = 0;                    // (CHANSON: when it began, and at which byte)
    uint32_t export_song_byte_ = 0;
    uint32_t export_left_ = 0, export_left_at_ = 0;
    bool goes_round() const { return chain_.loop && !export_song_; }

    void ask_song_export() {
        pick_settle();
        if (ready_on_ || copy_busy()) return;
        if (export_state_ != 0) { show_text("EXPORT EN COURS"); return; }
        if (chain_.next(-1, false) < 0) { show_text("RIEN DANS LA SONG"); return; }
        if (song_clock_.outside()) { show_text("CLOCK SRC: METS INT"); return; }
        ask(kAskSong);
    }
    const char *song_line(char *text) {                // "UN WAV STEREO, 3:05"
        int n = 0;
        char time[12];
        add_text(text, n, tr("UN WAV STEREO"));
        if (song_time(time)) add_text(text, n, ", "), add_text(text, n, time);
        return text;
    }
    void begin_song_export() {
        const int a = chain_.next(-1, false);
        if (a < 0 || song_clock_.running()) return;
        stop_preview();
        live_armed_ = recording_ = false;
        chain_view_ = kChainGrid;
        export_song_at_ = chain_at_;
        make_ready(a, chain_.next(a, false), kThenExport);
    }
    bool song_export_waits() const { return decks_.leaving() || shapes_.busy() || export_state_ != 0; }
    // All is there (ready_step): the song's first place under way, nothing heard.
    void song_export_go(int a) {
        begin_live(true);
        if (export_state_ != 1) return;
        audio_off_ = true;
        export_song_ = true, export_left_ = 0xffffffffu;
        show_until_ = now_;                            // (CHARGE %)
        exporting_ = kExporting;
        enaga::system::set_busy(true);
        empty_jobs();
        rinse_decks();
        for (Groove &g : decks_.groove) g.hold_midi(true), g.set_lean(0), g.set_metronome(false);
        if (chanson_ready_) { chanson_on_ = false; chanson_heard(); }
        chain_go(a, false);
    }
    // The jobs filed, then silent ones up to a whole one: the next begins a job.
    void empty_jobs() {
        while (ahead_.pending()) render_next();
        const float in[2 * kHalfFrames] = {};
        enaga::clock::State still = song_clock_.state();
        still.running = false;
        while (!ahead_.even()) ahead_.file(in, nullptr, 0, still, midi_block_);
        while (ahead_.pending()) render_next();
    }
    void rinse_decks() {                               // (what rang before isn't in the file, nor what is left of the file heard after)
        for (int d = 0; d < 2; d++) if (d == deck_at() || desk_[1]) for (int step = 0; decks_.groove[d].rinse(step);) step++;
    }
    void song_job() {
        const float in[2 * kHalfFrames] = {};
        for (uint32_t k = 0; k < kJobBlocks; k++) {
            enaga::clock::Tick ticks[kAheadTicks / kJobBlocks];
            enaga::clock::State clock;
            const uint32_t n = song_clock_.driven(ticks, kAheadTicks / kJobBlocks, clock);
            ahead_.file(in, ticks, n, clock, midi_block_);
        }
        while (ahead_.pending()) {
            ahead_.set_ready(decks_.parts_ready(ahead_.part() != 0));
            render_next();
        }
        render_spare();                                // (four jobs of a track in a row: its code read once)
    }
    // Has the card taken and given all the next job needs?
    bool song_job_ready() {
        if (export_state_ == 1 && export_.status().buffered + 2 * kJobFrames * 4 > kExportRing) return false;
        if (stems_.loading() || (desk_[1] && stems_of_[other()].loading())) return false;
        for (const Groove &g : decks_.groove) if (!g.stems_ready()) return false;
        // (CHANSON is read by Enaga as if it were heard: no faster)
        if (!chanson_on_) { export_song_from_ = 0; return true; }
        if (export_song_from_ == 0) export_song_from_ = now_ ? now_ : 1, export_song_byte_ = export_bytes_;
        return (export_bytes_ - export_song_byte_) / 192u <= now_ - export_song_from_;
    }
    void run_song_export() {                           // update(): a few ms
        const uint32_t from = enaga::ms();
        watch_stems();
        watch_chanson();
        for (int k = 0; k < 64 && export_state_ != 3 && song_job_ready() && enaga::ms() - from < 8; k++) {
            song_job();
            watch_decks();
            if (chain_on_) chain_follow();
            watch_live();
            if (export_.status().state < 0) { song_export_end(false); return; }
            if (export_state_ == 1 && export_bytes_ >= export_max_) export_state_ = 2;
        }
        if (export_state_ != 3) return;
        const uint32_t left = export_.status().buffered;   // (what is left goes as the file is closed: once the card takes no more by itself, less than one of its pieces)
        if (left != export_left_) { export_left_ = left, export_left_at_ = now_; return; }
        if (now_ - export_left_at_ < 150) return;
        watch_export();
        export_done_until_ = now_;                     // (the page says it, not the box)
        song_export_end(export_ok_);
    }
    void song_export_end(bool ok) {
        if (export_state_ != 0) {                      // cut short: nothing half made is left behind
            export_.close();
            char path[ENAGA_FILE_PATH_MAX + 1];
            live_file(exported(), path, sizeof path);
            enaga::files::remove(path);
            export_state_ = 0;
            live_song_ = false, live_tail_ = 0;
        }
        song_clock_.stop();
        chain_ended();
        if (chanson_ready_) { chanson_on_ = false; chanson_rewind_ = true; chanson_heard(); }
        for (Groove &g : decks_.groove) g.hush();
        groove_.reset_playhead();
        for (int k = 0; k < 2 * int(Groove::kLeadJobs); k++) song_job();   // (the steps already sequenced: gone)
        while (decks_.leaving()) decks_.let_go(), song_job(), decks_.rinse_some();
        rinse_decks();
        song_job(), song_job();
        song_clock_.drive(false);
        ahead_.play_from_here();
        for (Groove &g : decks_.groove) g.hold_midi(false);
        chain_rest_at_ = now_ ? now_ : 1;
        chain_at_ = export_song_at_;
        audio_off_ = false;
        enaga::system::set_busy(false);
        exporting_ = ok ? kExportDone : kExportFailed;
        export_song_ = false, export_was_song_ = true;
    }
    bool export_was_song_ = false;                     // (the page said last: the song's)
    void draw_song_export(enaga::Canvas &canvas) {
        char t[24];
        if (exporting_ == kExportDone) {
            chain_name(t, chain_song_);
            canvas.text(4, 32, t, 15);
            say(canvas, 4, 44, "UN WAV STEREO", 15);
            say(canvas, 4, 58, "DANS LES PRISES", 9);
            say(canvas, 4, 72, "SUR LA CARTE:", 9);
            canvas.text(1, 82, export_name_, 9);
            say(canvas, 4, 112, "UNE TOUCHE: RETOUR", 9);
            return;
        }
        chain_name(t, chain_song_);
        canvas.text(4, 32, t, 15);
        const int ms = song_ms();
        const uint32_t all = ms > 0 ? uint32_t(ms) / 1000u : 0, done = export_bytes_ / 192000u, part = done < all ? done : all;
        if (song_time(t)) canvas.text(4, 43, t, 9);
        canvas.rect(4, 62, 120, 10, 6);
        canvas.rect(5, 63, 118, 8, 0);
        if (all) canvas.rect(6, 64, int(part * 116u / all), 6, 15);
        say(canvas, 4, 80, export_state_ == 3 ? "ECRIT SUR LA CARTE" : live_tail_ ? "FIN DES ECHOS" : "CALCUL DU SON", 11);
        say(canvas, 4, 112, "STOP: ANNULER", 9);
    }
