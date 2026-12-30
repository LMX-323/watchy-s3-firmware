#pragma once
#include <stdint.h>
namespace lab {
// No NVS writes: v0.13 explicitly prohibits factory storage modifications.
// RTC journal survives supported warm/deep resets; cold/unsafe reset defaults safe.
struct DisplayPreferences {
  bool round=false, gray=false, partial=false;
  bool grayActive() const { return round && gray; }
  bool partialActive() const { return partial && !grayActive(); }
};
struct DisplayJournal { uint32_t magic, flags, complement; };
inline DisplayJournal encodeDisplay(DisplayPreferences p) {
  uint32_t f=unsigned(p.round)|(unsigned(p.gray)<<1)|(unsigned(p.partial)<<2);
  return {0x57445031u,f,~f};
}
inline DisplayPreferences decodeDisplay(DisplayJournal r,bool retained) {
  DisplayPreferences p;
  if(!retained||r.magic!=0x57445031u||(r.flags&~7u)||r.complement!=~r.flags)return p;
  p.round=r.flags&1;p.gray=r.flags&2;p.partial=r.flags&4;
  return p;
}
}
