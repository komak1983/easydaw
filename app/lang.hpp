#pragma once
// The language on the screen: the app's texts are written in French; in English, tr() looks each one up in
// app/lang_en.inc (a whole line first, else its longest known pieces one by one). Main context only (drawing).
namespace easydaw {

void set_english(bool on);
bool english();
// The text to show: s itself in French, else its English in one of a few kept buffers (valid until a few more
// calls). A text already put in English (one of those buffers) comes back as it is.
const char *tr(const char *s);
// The table, for the host tests: its count and each pair.
int lang_count();
const char *lang_fr(int i);
const char *lang_en(int i);

}  // namespace easydaw
