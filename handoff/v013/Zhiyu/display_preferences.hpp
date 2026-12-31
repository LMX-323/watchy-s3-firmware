#pragma once
#include <stdint.h>
namespace lab {
// No NVS writes: v0.13 explicitly prohibits factory storage modifications.
// RTC journal survives supported warm/deep resets; cold/unsafe reset defaults safe.
struct DisplayPreferences {
  bool round=false, gray=false, partial=false, original=false;
  void cycleFace(){if(round){round=false;original=true;}else if(original){original=false;}else round=true;}
  void selectFace(bool r,bool w){round=r;original=w&&!r;}
  bool grayActive() const { return round && !original && gray; }
  bool partialActive() const { return partial && !grayActive(); }
};
struct DisplayJournal { uint32_t magic, flags, complement; };
inline DisplayJournal encodeDisplay(DisplayPreferences p) {
  uint32_t f=unsigned(p.round)|(unsigned(p.gray)<<1)|(unsigned(p.partial)<<2)|(unsigned(p.original)<<3);
  return {0x57445031u,f,~f};
}
inline DisplayPreferences decodeDisplay(DisplayJournal r,bool retained) {
  DisplayPreferences p;
  if(!retained||r.magic!=0x57445031u||(r.flags&~15u)||(r.flags&9u)==9u||r.complement!=~r.flags)return p;
  p.round=r.flags&1;p.gray=r.flags&2;p.partial=r.flags&4;p.original=r.flags&8;
  return p;
}
}
