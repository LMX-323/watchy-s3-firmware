#pragma once
#include "../portable/firmware_core.hpp"
#include "mite_theme_zh/zh_text.hpp"
#include <cstddef>
#include <cstdint>
namespace watchy {namespace inbox {
constexpr uint8_t Rows=3,LineChars=12,DetailRows=4;
inline uint8_t count(const State&s){return s.bleDesired&&s.bleConnected?(s.notificationCount<=NotificationCapacity?s.notificationCount:NotificationCapacity):0;}
inline uint8_t first(uint8_t selection,uint8_t n){return n<=Rows?0:selection<Rows?0:uint8_t(selection-Rows+1);}
inline size_t next(const char*p,size_t cap,size_t i){
 if(!p||i>=cap||!p[i])return i;
 const uint8_t x=uint8_t(p[i]);size_t k=x<0x80?1:x>=0xc2&&x<=0xdf?2:x>=0xe0&&x<=0xef?3:x>=0xf0&&x<=0xf4?4:1;
 if(k>cap-i)return cap;
 for(size_t n=1;n<k;n++)if(!p[i+n]||(uint8_t(p[i+n])&0xc0)!=0x80)return i+1;
 return i+k;
}
inline size_t advance(const char*p,size_t cap,size_t i,unsigned chars){
 while(chars--){size_t j=next(p,cap,i);if(j<=i)return i;i=j;}return i;
}
inline size_t lineEnd(const Notification&n,size_t start){return mite_zh::previewLineEnd(n.text,sizeof n.text,start,180);}
inline size_t detailOffset(const Notification&n,unsigned page){
 size_t i=0;for(unsigned row=0;row<page*DetailRows&&i<sizeof n.text&&n.text[i];++row){auto j=lineEnd(n,i);if(j<=i)break;i=j;}return i;
}
inline unsigned pages(const Notification&n){
 unsigned rows=0;size_t i=0;while(i<sizeof n.text&&n.text[i]){auto j=lineEnd(n,i);if(j<=i)break;i=j;++rows;}
 return rows?(rows+DetailRows-1)/DetailRows:1;
}
}}
