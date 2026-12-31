#pragma once
#include <stdint.h>
#include <cstring>
namespace lab {
// Existing three faces retain RTC bit positions; new optional faces occupy bits 4..7.
constexpr uint8_t MerchantFaceCount=8;
inline const char* merchantFaceName(uint8_t i){
 static const char* const names[]={"","简约","终端","画板","像素对战","跳跃","方块","星空","数码白"};
 return names[i<=MerchantFaceCount?i:0];
}
inline const char* merchantFaceId(uint8_t i){
 static const char* const ids[]={"","basic","dos","macpaint","pokemon","mario","tetris","starry","light"};
 return ids[i<=MerchantFaceCount?i:0];
}
inline uint8_t merchantFaceCommand(const char* b){
 if(!b||std::strncmp(b,"FACE ",5))return 0;
 static const char* const cmd[]={"","BASIC","DOS","MACPAINT","POKEMON","MARIO","TETRIS","STARRY","LIGHT"};
 for(uint8_t i=1;i<=MerchantFaceCount;++i)if(!std::strcmp(b+5,cmd[i]))return i;
 return 0;
}
// No NVS writes. Legacy warm/deep journal values remain compatible.
struct DisplayPreferences {
 bool round=false, gray=false, partial=false, original=false;
 uint8_t merchant=0;
 void cycleFace(){
  if(round){round=false;original=true;merchant=0;}
  else if(original){original=false;merchant=1;}
  else if(merchant){if(++merchant>MerchantFaceCount)merchant=0;}
  else round=true;
 }
 void selectFace(bool r,bool w){round=r;original=w&&!r;merchant=0;}
 void selectMerchant(uint8_t i){if(i&&i<=MerchantFaceCount){round=original=false;merchant=i;}}
 const char* faceName()const{return merchant?merchantFaceName(merchant):round?"圆体":original?"Watchy":"MiteOS";}
 const char* faceId()const{return merchant?merchantFaceId(merchant):round?"D":original?"original":"stock";}
 bool grayActive() const {return round&&!original&&!merchant&&gray;}
 bool partialActive() const {return partial&&!grayActive();}
};
struct DisplayJournal {uint32_t magic, flags, complement;};
inline DisplayJournal encodeDisplay(DisplayPreferences p){
 uint32_t f=unsigned(p.round)|(unsigned(p.gray)<<1)|(unsigned(p.partial)<<2)|(unsigned(p.original)<<3)|(unsigned(p.merchant)<<4);
 return {0x57445031u,f,~f};
}
inline DisplayPreferences decodeDisplay(DisplayJournal r,bool retained){
 DisplayPreferences p;
 const uint32_t n=r.flags>>4;
 if(!retained||r.magic!=0x57445031u||n>MerchantFaceCount||(r.flags&9u)==9u||(n&&(r.flags&9u))||r.complement!=~r.flags)return p;
 p.round=r.flags&1;p.gray=r.flags&2;p.partial=r.flags&4;p.original=r.flags&8;p.merchant=uint8_t(n);
 return p;
}
}
