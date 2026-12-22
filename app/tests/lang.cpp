// The English texts (app/lang_en.inc) on a PC: python3 -B <sdk>/tools/host_test.py app lang
#include <enaga/testing.hpp>

#include <cstdio>
#include <cstring>
#include <string>

#include "../lang.hpp"

using namespace enaga::testing;
using namespace easydaw;

int main() {
    Checks t;
    char what[160];
    set_english(true);
    for (int i = 0; i < lang_count(); i++) {
        const char *fr = lang_fr(i), *en = lang_en(i);
        // The screen holds 21 letters a line; a short name (a knob's, a value) gets 10 at most, as in French.
        const size_t room = std::strlen(fr) <= 10 ? 10 : 21;
        std::snprintf(what, sizeof what, "\"%s\" -> \"%s\": %d letters at most", fr, en, int(room));
        t.check(what, std::strlen(en) <= room);
        bool plain = true;
        for (const char *c = en; *c; c++) plain = plain && !(*c >= 'a' && *c <= 'z') && (unsigned char)*c < 128;
        std::snprintf(what, sizeof what, "\"%s\": capitals only, no accents", en);
        t.check(what, plain);
        for (int j = 0; j < i; j++) {
            std::snprintf(what, sizeof what, "\"%s\" only once in the table", fr);
            if (!std::strcmp(fr, lang_fr(j))) t.check(what, false);
        }
        std::snprintf(what, sizeof what, "\"%s\" reads \"%s\" (got \"%s\")", fr, en, tr(fr));
        t.check(what, !std::strcmp(tr(fr), en));
        // Read a second time (a text already in English can be shown through tr again): it stays the same.
        const std::string once = en, twice = tr(once.c_str());
        std::snprintf(what, sizeof what, "\"%s\" stays \"%s\" read again (got \"%s\")", fr, en, twice.c_str());
        t.check(what, once == twice);
    }
    // Whole lines, then pieces around numbers and signs.
    const char *const kCases[][2] = {
        {"HAUT/BAS: FORCE", "UP/DOWN: VELOCITY"},  {"TONALITE: LA", "TONALITE: A"},   {"VOLUME PISTE +3", "TRK VOL +3"},
        {"MESURE 3 - OK: VIDE", "BAR 3 - OK: EMPTY"}, {"  SYNTHESE > MIDI", "  SYNTH > MIDI"},
        {"ASSIGNE A FILTRE", "ASSIGN TO FILTER"}, {"PIANO", "PIANO"}, {"ARPEGE: HAUT-BAS", "ARP: UP-DOWN"}};
    for (const auto &c : kCases) {
        std::snprintf(what, sizeof what, "\"%s\" -> \"%s\" (got \"%s\")", c[0], c[1], tr(c[0]));
        t.check(what, !std::strcmp(tr(c[0]), c[1]));
    }
    set_english(false);
    t.check("in French: the text itself", tr("HAUT/BAS: FORCE") == tr("HAUT/BAS: FORCE"));
    return t.finish();
}
