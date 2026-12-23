// Added to Enaga's web host (runtime/host/web.cpp) for the try page: reading back a file the app wrote on its card in
// memory (web/demo.mjs keeps the starting song this way).
#include <enaga/testing.hpp>

#include <vector>

#define EXPORT(name) __attribute__((export_name(#name)))

namespace {
std::vector<uint8_t> g_file;
}

extern "C" {
// The file's size, or -1; its bytes are at web_file() until the next call.
EXPORT(web_get_file) int32_t web_get_file(const char *path) {
    const auto found = enaga::testing::card_contents(path);
    g_file = found ? *found : std::vector<uint8_t>();
    return found ? int32_t(g_file.size()) : -1;
}
EXPORT(web_file) const uint8_t *web_file(void) { return g_file.data(); }
}
