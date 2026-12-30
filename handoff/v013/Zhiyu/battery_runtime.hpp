#pragma once
#include "battery_observation.hpp"
#include <Arduino.h>
#ifndef WATCHY_BAT_ADC_LOW_MV
#define WATCHY_BAT_ADC_LOW_MV 0
#endif
#ifndef WATCHY_BAT_ADC_HIGH_MV
#define WATCHY_BAT_ADC_HIGH_MV 0
#endif
#ifndef WATCHY_BAT_CELL_LOW_MV
#define WATCHY_BAT_CELL_LOW_MV 0
#endif
#ifndef WATCHY_BAT_CELL_HIGH_MV
#define WATCHY_BAT_CELL_HIGH_MV 0
#endif
#ifndef WATCHY_BAT_CHARGE_ACTIVE
#define WATCHY_BAT_CHARGE_ACTIVE -1
#endif
namespace lab { namespace battery {
class Runtime {
  bool active_=true,initialized_=false,sampled_=false,rawSampled_=false;
  uint32_t last_=0,lastRaw_=0;
  Journal retained_{};
  uint64_t delayedEpoch_=0;
  static Calibration calibration(){
    Calibration c;c.adcLow=WATCHY_BAT_ADC_LOW_MV;c.adcHigh=WATCHY_BAT_ADC_HIGH_MV;
    c.cellLow=WATCHY_BAT_CELL_LOW_MV;c.cellHigh=WATCHY_BAT_CELL_HIGH_MV;c.chargeActive=WATCHY_BAT_CHARGE_ACTIVE;return c;
  }
  void initInputs(){
    if(initialized_)return;
    pinMode(46,INPUT);             // never drive or enable a pull on seller status pin
    analogReadResolution(12);
    analogSetPinAttenuation(9,ADC_11db);
    initialized_=true;
  }
  template<class Clear> bool acquire(int& level,Quality& quality,Clear clear){
    if(!clear())return false;
    initInputs();
    uint16_t values[Samples];level=digitalRead(46);
    const int first=level;
    for(unsigned i=0;i<Samples;++i){
      if(!clear())return false;
      values[i]=uint16_t(analogReadMilliVolts(9));
      if(!clear())return false;
      if(digitalRead(46)!=first)level=-1;
    }
    if(!clear())return false;
    quality=summarize(values);return true;
  }
 public:
  bool active()const{return active_;}
  bool start(){if(!active_){active_=true;sampled_=false;delayedEpoch_=0;retained_=record(calibration(),true,0,Observation{});}return true;}
  void stop(){active_=false;sampled_=false;delayedEpoch_=0;retained_=record(calibration(),false,0,Observation{});}
  const Journal& journal()const{return retained_;}
  Observation restore(const Journal& j,bool trustedReset,bool verifiedDeep,uint64_t epoch,bool usb){
    active_=true;sampled_=false;delayedEpoch_=0;retained_=record(calibration(),true,0,Observation{});
    if(!validJournal(j,calibration(),trustedReset,epoch))return Observation{};
    retained_=j;active_=(j.flags&1u)!=0;delayedEpoch_=j.sampleEpoch;
    if(!active_)return Observation{};
    if(usb){retained_=record(calibration(),true,j.sampleEpoch,Observation{});}
    return cached(j,calibration(),verifiedDeep,epoch,usb);
  }
  void invalidateCache(){if(active_)retained_=record(calibration(),true,retained_.sampleEpoch,Observation{});}
  void invalidateTime(){if(active_){delayedEpoch_=0;retained_=record(calibration(),true,0,Observation{});}}
  bool clockInvalid(uint64_t epoch)const{return active_&&delayedEpoch_&&(!validEpoch(epoch)||epoch<delayedEpoch_);}
  bool raw(uint32_t now,bool usb){
    if(rawSampled_&&uint32_t(now-lastRaw_)<1000)return false;
    rawSampled_=true;lastRaw_=now;
    int level;Quality q;acquire(level,q,[]{return true;});
    const auto o=interpret(q,calibration(),level,usb);
    Serial.printf("BAT RAW adc_mv_min=%d median=%d max=%d quality=%d charge_level=%d usb=%d calibrated=%d bars_known=%d estimated_cell_mv=%d bars=%u\n",
      q.low,q.median,q.high,q.good,level,usb,calibration().valid(),o.known,o.cellMv,unsigned(o.bars));
    return true;
  }
  // The caller supplies a live guard, not a one-time bool snapshot. Fail
  // closed even if USB reappears inside an ADC batch; no old bar survives.
  template<class Clear> bool poll(uint32_t now,uint64_t epoch,Clear clear,Observation& out){
    if(!active_||!clear()||!due(now,last_,sampled_))return false;
    if(delayedEpoch_&&(!validEpoch(epoch)||epoch<delayedEpoch_||epoch-delayedEpoch_<60))return false;
    int level;Quality q;
    if(!acquire(level,q,clear)||!clear()){
      invalidateCache();out=Observation{};
      Serial.printf("BAT SKIP: USB guard closed during acquisition\n");
      return true; // caller must clear the visible cache, not publish partial data
    }
    delayedEpoch_=0;
    sampled_=true;last_=now;
    out=interpret(q,calibration(),level,false,(retained_.flags&2u)?int(retained_.bars):-1);
    retained_=record(calibration(),true,epoch,out);
    Serial.printf("BAT OBS quality=%d charge_known=%d charging=%d usb=%d bars_known=%d bars=%u calibrated=%d\n",
      q.good,out.chargeKnown,out.charging,false,out.known,unsigned(out.bars),out.calibrated);
    return true;
  }
};
}}
