#pragma once
#include <stdint.h>

namespace lab {
// SSD1681 200x200, 0x32 register data. Source and polarity: Adafruit's
// Adafruit_SSD1681_Grayscale4 (GDEY0154D67), revision 6d4f5a921338.
// Copyright (c) 2018 Dean Miller for Adafruit Industries. MIT, see
// ../docs/Adafruit-MIT.txt. GDEH0154D67 optical acceptance is still required.
// No voltage overrides, OTP programming or on-device waveform calculations.
static constexpr uint8_t D67GrayLut[] = {
  // Five 12-byte voltage rows, including VCOM
  0x20,0x48,0x01,0,0,0,0,0,0,0,0,0,
  0x02,0x48,0x04,0,0,0,0,0,0,0,0,0,
  0x08,0x48,0x10,0,0,0,0,0,0,0,0,0,
  0x40,0x48,0x80,0,0,0,0,0,0,0,0,0,
  0,0,0,0,0,0,0,0,0,0,0,0,
  // Twelve timing groups
  10,25,0,3,8,0,0, 20,1,0,20,1,0,3, 10,3,0,8,25,0,0, 1,0,0,0,0,0,1,
  0,0,0,0,0,0,0, 0,0,0,0,0,0,0, 0,0,0,0,0,0,0, 0,0,0,0,0,0,0,
  0,0,0,0,0,0,0, 0,0,0,0,0,0,0, 0,0,0,0,0,0,0, 0,0,0,0,0,0,0,
  0x22,0x22,0x22,0x22,0x22,0x22,0,0,0
};
static_assert(sizeof D67GrayLut == 153, "SSD1681 LUT length");

// Four outlined solid swatches, black -> dark -> light -> white.
inline void d67GrayPattern(uint8_t *ink, uint8_t *edges) {
  for (unsigned y=0; y<200; ++y) {
    for (unsigned x=0; x<200; x+=8) {
      const unsigned i=y*25+x/8;
      ink[i]=edges[i]=0;
      if (x<8 || x>=192 || y<36 || y>=164) continue;
      const unsigned shade=(x-8)/48;
      const unsigned col=(x-8)%48;
      if (col==40) continue;
      const uint8_t border=(y==36 || y==163) ? 0xff : col==0 ? 0x80 : col==32 ? 1 : 0;
      ink[i]=shade<2 ? 0xff : border;
      if (shade==1 || shade==2) edges[i]=uint8_t(~border);
    }
  }
}
}
