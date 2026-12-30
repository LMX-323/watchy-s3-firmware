#pragma once
#include <stdint.h>
#include <string.h>

namespace watch_round {
// The existing frame supplies the high bit of ink coverage. Only the two
// intermediate shades have differing bits. Non-font pixels stay binary.
struct Coverage {
    uint8_t edges[25 * 200];
    bool clipped;
    void clear() { memset(edges, 0, sizeof edges); clipped = false; }
    void record(int x, int y, unsigned ink) {
        if (unsigned(x) >= 200 || unsigned(y) >= 200) { clipped = true; return; }
        if (ink == 1 || ink == 2)
            edges[y*25+x/8] |= uint8_t(0x80u >> (x%8));
    }
};

inline bool& enabled() {
#ifdef WATCHY_DISPLAY_SETTINGS
    static bool value=false;
#else
    static bool value=true;
#endif
    return value;
}

// Shared between the home renderer and sketch. Cleared before each render.
inline Coverage& coverage() {
    static Coverage plane{};
    return plane;
}
}
