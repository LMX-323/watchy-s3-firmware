#pragma once
#include "MiteOS.h"
#include "coverage.hpp"

// Rasterized offline at native size. The mono fallback uses ink >= 2.
namespace watch_round {
struct Glyph {
    uint16_t offset;
    uint8_t width, height;
    int8_t top;
};
#include "glyphs.inc"

inline void put(const Glyph& g, int center, int baseline) {
    const int left = center - g.width/2, y0 = baseline - g.top;
    unsigned k = 0;
    for (unsigned row=0; row<g.height; ++row) {
        for (unsigned col=0; col<g.width; ++col, ++k) {
            const unsigned ink = (pixels[g.offset+k/4] >> (6-2*(k%4))) & 3;
            if (!ink) continue;
            const int x = left + int(col), y = y0 + int(row);
            if (ink >= 2) mDisplay.drawPixel(x, y, FOREGROUND_COLOR);
            coverage().record(x, y, ink);
        }
    }
}

inline void clock(const tmElements_t& t) {
    // Optical centers. Fixed positions keep neighboring digits still at rollover.
    put(timeDigits[t.Hour/10], 28, 61);
    put(timeDigits[t.Hour%10], 70, 61);
    put(timeDigits[10], 100, 54);
    put(timeDigits[t.Minute/10], 130, 61);
    put(timeDigits[t.Minute%10], 172, 61);
}

inline int field(unsigned n, int x) {
    if (n >= 10) {
        put(dates[n/10], x+6, 90);
        x += 12;
    }
    put(dates[n%10], x+6, 90);
    return x+12;
}

inline void date(const tmElements_t& t) {
    int x = field(t.Month, 10);
    put(calendar[0], x+9, 90);
    x = field(t.Day, x+19);
    put(calendar[1], x+9, 90);
    unsigned year = 1970u + t.Year;
    for (int i=3; i>=0; --i) {
        put(dates[year%10], 16+i*12, 114);
        year /= 10;
    }
    put(calendar[2], 70, 114);
    put(calendar[t.Wday>=2 && t.Wday<=7 ? 1+t.Wday : 1], 88, 114);
}
} // namespace watch_round
