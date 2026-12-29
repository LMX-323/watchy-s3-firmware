#pragma once
// Optional experiment; no data is trusted after cold/unknown reset.
// Protects exact prior acknowledged glass baseline, not controller RAM.
#include <stdint.h>
#include <stddef.h>
#include "sleep_runtime.hpp"

namespace lab {
struct RetainedPanelFrame {
  static constexpr uint32_t Magic=0x44363731u; // D671
  static constexpr uint32_t Version=1;
  static constexpr uint32_t MaxAge=300000;
  static constexpr uint32_t MaxPartials=5;
  uint32_t magic=0,version=0,seq=0,count=0,ageMs=0,epoch=0;
  uint8_t pixels[5000]{};
  uint32_t crc=0;

  void invalidate(){magic=0;}
  bool seal(uint32_t sequence,uint8_t partials,uint32_t age,uint64_t utc){
    if(!sequence||partials>MaxPartials||age>MaxAge||!sleepdetail::validEpoch(utc)){
      invalidate();return false;
    }
    magic=Magic;version=Version;seq=sequence;count=partials;ageMs=age;epoch=uint32_t(utc);
    crc=sleepdetail::crc32(reinterpret_cast<const uint8_t*>(this),offsetof(RetainedPanelFrame,crc));
    return true;
  }
  bool restore(uint32_t expectedSeq,uint64_t now,uint32_t &totalAge)const{
    if(magic!=Magic||version!=Version||!expectedSeq||expectedSeq!=seq||
       count>MaxPartials||ageMs>MaxAge||!sleepdetail::validEpoch(epoch)||
       !sleepdetail::validEpoch(now)||now<epoch)return false;
    if(crc!=sleepdetail::crc32(reinterpret_cast<const uint8_t*>(this),offsetof(RetainedPanelFrame,crc)))return false;
    const uint64_t age=uint64_t(ageMs)+(now-epoch+1)*1000; // round upward for unknown subsecond
    totalAge=age<MaxAge?uint32_t(age):MaxAge;
    return true;
  }
};
static_assert(sizeof(RetainedPanelFrame)==5028,"RTC frame footprint");
static_assert(offsetof(RetainedPanelFrame,crc)==5024,"RTC record CRC layout");
}
