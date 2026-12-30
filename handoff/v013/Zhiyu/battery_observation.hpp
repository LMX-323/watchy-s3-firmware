#pragma once
#include <stdint.h>
#include <stddef.h>
#include <initializer_list>
namespace lab { namespace battery {
// GPIO9 is the seller-provided VBAT ADC input; GPIO46 charge status is
// input-only. No divider value, polarity, or battery chemistry is assumed.
constexpr unsigned Samples=9;
constexpr int AdcMinMv=150,AdcMaxMv=3000,MaxSpreadMv=80;
constexpr uint32_t IntervalMs=60000;
struct Quality { int low=0,median=0,high=0; bool good=false; };
inline Quality summarize(const uint16_t (&values)[Samples]){
  uint16_t sorted[Samples];
  for(unsigned i=0;i<Samples;++i){
    unsigned j=i;while(j&&sorted[j-1]>values[i]){sorted[j]=sorted[j-1];--j;}sorted[j]=values[i];
  }
  Quality q;q.low=sorted[0];q.median=sorted[Samples/2];q.high=sorted[Samples-1];
  q.good=q.low>=AdcMinMv&&q.high<=AdcMaxMv&&q.high-q.low<=MaxSpreadMv;
  return q;
}
struct Calibration {
  int adcLow=0,adcHigh=0,cellLow=0,cellHigh=0,chargeActive=-1;
  bool valid() const {
    return adcLow>=AdcMinMv && adcHigh<=AdcMaxMv && adcHigh-adcLow>=100 &&
      cellLow>=3000 && cellLow<=3800 && cellHigh>=3950 && cellHigh<=4450 &&
      cellHigh-cellLow>=300 && (chargeActive==0||chargeActive==1);
  }
};
struct Observation { bool known=false,chargeKnown=false,charging=false; uint8_t pct=0; int cellMv=0; };
inline Observation interpret(Quality q,Calibration c,int level,bool usb){
  Observation out;
  if((c.chargeActive==0||c.chargeActive==1)&&(level==0||level==1)){
    out.chargeKnown=true;out.charging=level==c.chargeActive;
  }
  if(!c.valid()||!q.good||usb||!out.chargeKnown||out.charging||q.median<c.adcLow||q.median>c.adcHigh)return out;
  int span=c.cellHigh-c.cellLow;
  out.cellMv=c.cellLow+((q.median-c.adcLow)*span+(c.adcHigh-c.adcLow)/2)/(c.adcHigh-c.adcLow);
  // Coarse voltage proxy is NOT fuel-gauge SOC. Truncate in 10% steps.
  out.pct=uint8_t(((out.cellMv-c.cellLow)*10/span)*10);
  out.known=true;
  return out;
}
inline bool due(uint32_t now,uint32_t previous,bool sampled){return !sampled||uint32_t(now-previous)>=IntervalMs;}
// RTC journal never trusts arbitrary retained bytes. Fingerprint all calibration
// inputs plus schema, cache only safe noncharging/no-USB samples and use trusted
// monotonic wall time from SleepRuntime. No factory NVS or flash writes.
constexpr uint32_t JournalMagic=0x57425432u;
constexpr uint64_t MinEpoch=1735689600ULL,MaxEpoch=4102444800ULL;
inline bool validEpoch(uint64_t t){return t>=MinEpoch&&t<MaxEpoch;}
inline uint32_t mix(uint32_t h,uint32_t v){
  for(unsigned n=0;n<4;++n){h^=(v>>(8*n))&255u;h*=16777619u;}return h;
}
inline uint32_t fingerprint(Calibration c){
  uint32_t h=2166136261u;
  for(int v:{c.adcLow,c.adcHigh,c.cellLow,c.cellHigh,c.chargeActive})h=mix(h,uint32_t(v));
  return mix(h,JournalMagic);
}
struct Journal {
  uint64_t sampleEpoch;
  uint32_t magic,calibration,flags,pct,checksum,complement;
};
static_assert(sizeof(Journal)==32,"battery RTC budget");
inline uint32_t journalChecksum(const Journal& j){
  uint32_t h=2166136261u;
  h=mix(h,JournalMagic);h=mix(h,j.calibration);h=mix(h,j.flags);h=mix(h,j.pct);
  h=mix(h,uint32_t(j.sampleEpoch));return mix(h,uint32_t(j.sampleEpoch>>32));
}
inline Journal record(Calibration c,bool enabled,uint64_t epoch,Observation o){
  Journal j{};if(!c.valid()||!enabled)return j;
  j.magic=JournalMagic;j.calibration=fingerprint(c);j.flags=1;
  if(validEpoch(epoch)){
    j.sampleEpoch=epoch;
    if(o.known&&o.chargeKnown&&!o.charging&&o.pct<=100&&o.pct%10==0){j.flags|=2;j.pct=o.pct;}
  }
  j.checksum=journalChecksum(j);j.complement=~j.checksum;return j;
}
inline bool validJournal(const Journal& j,Calibration c,bool trustedReset,uint64_t now){
  return trustedReset&&validEpoch(now)&&c.valid()&&j.magic==JournalMagic&&j.calibration==fingerprint(c)&&
    (j.flags==1||j.flags==3)&&j.checksum==journalChecksum(j)&&j.complement==~j.checksum&&
    (!j.sampleEpoch||(validEpoch(j.sampleEpoch)&&j.sampleEpoch<=now))&&
    ((j.flags==3&&validEpoch(j.sampleEpoch)&&j.pct<=100&&j.pct%10==0)||(j.flags==1&&j.pct==0));
}
inline bool retainedDue(const Journal& j,uint64_t now){
  return !j.sampleEpoch||(validEpoch(now)&&now>=j.sampleEpoch&&now-j.sampleEpoch>=60);
}
inline Observation cached(const Journal& j,Calibration c,bool verifiedDeep,uint64_t now,bool usb){
  Observation o;
  if(!usb&&validJournal(j,c,verifiedDeep,now)&&j.flags==3&&now-j.sampleEpoch<=60){
    o.known=true;o.pct=uint8_t(j.pct);
    // Cache is a past safe observation, not current GPIO46 status.
  }
  return o;
}
}}
