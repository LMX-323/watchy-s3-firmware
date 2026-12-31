#pragma once
#include "battery_observation.hpp"
#include "battery_review.hpp"
#include "battery_log.hpp"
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
      values[i]=boundedSample(analogReadMilliVolts(9));
      if(!clear())return false;
      if(digitalRead(46)!=first)level=-1;
    }
    if(!clear())return false;
    quality=summarize(values);return true;
  }
 public:
  static void calInfo(){const auto c=calibration();Serial.printf("BAT CAL INFO applied=%d adc_low=%d cell_low=%d adc_high=%d cell_high=%d charge_level_declared=%d adc_limit=%d mode=%s\n",c.valid(),c.adcLow,c.cellLow,c.adcHigh,c.cellHigh,c.chargeActive,AdcMaxMv,c.valid()?"voltage-band-measured-fit":"rough-or-unknown");}
  static bool calCheck(const char* args){int v[7]{};if(!parseReview(args,v))return false;const auto r=review(v[0],v[1],v[2],v[3],v[4],v[5],v[6]);
    Serial.printf("BAT CAL CHECK plausible=%d fit_ok=%d ui_candidate=%d predicted_mid_mv=%d check_residual_mv=%d reason=%s applied=0\n",r.plausible,r.fitOk,r.uiReady,r.predicted,r.residual,r.why);return true;}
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
    // Explicit diagnostic only: a separate unsynchronised batch of nine
    // 12-bit codes helps distinguish a possible ADC rail from a calibrated
    // mV out-of-range result. This never authorizes bars or changes the
    // automatic sample interval, journal, GPIO, range, or display.
    uint16_t codes[Samples];
    for(unsigned i=0;i<Samples;++i)codes[i]=boundedSample(analogRead(9));
    const auto rawCode=summarize(codes);
    const auto o=interpret(q,calibration(),level,usb);
    Serial.printf("BAT RAW adc_mv_min=%d median=%d max=%d quality=%d charge_level=%d usb=%d calibrated=%d bars_known=%d estimated_cell_mv=%d bars=%u reason=%s raw12_min=%d raw12_median=%d raw12_max=%d raw12_valid=%d raw12_rail_suspect=%d\n",
      q.low,q.median,q.high,q.good,level,usb,calibration().valid(),o.known,o.cellMv,unsigned(o.bars),qualityReason(q),rawCode.low,rawCode.median,rawCode.high,rawCode.high<=4095,rawCode.high<=4095&&(rawCode.high>=4090||rawCode.low<=5));
    return true;
  }
  // Independent, explicitly authorized logger. Absolute mV and raw codes
  // are separate batches, not paired instantaneous readings. No cache/UI change.
  template<class Clear> bool logRead(Clear clear,batlog::Sample& out,bool retainUnknownCharge=false){
    if(!active_||!clear())return false;
    int level=-1;Quality q;
    if(!acquire(level,q,clear)||!clear())return false;
    uint16_t codes[Samples];const int first=level;
    for(unsigned i=0;i<Samples;++i){
      if(!clear())return false;
      codes[i]=boundedSample(analogRead(9));
      if(!clear())return false;
      if(digitalRead(46)!=first)level=-1;
    }
    if(!clear())return false;
    const auto raw=summarize(codes);const auto c=calibration();const auto o=interpret(q,c,level,false);
    const bool rawValid=raw.high<=4095;const bool rail=rawValid&&(raw.high>=4090||raw.low<=5);
    out={uint16_t(q.low),uint16_t(q.median),uint16_t(q.high),uint16_t(raw.low),uint16_t(raw.median),uint16_t(raw.high),int8_t(level==0||level==1?level:-1),uint8_t((q.good?batlog::MvValid:0)|(rawValid?batlog::RawValid:0)|(rail?batlog::RailSuspect:0)|(o.chargeKnown?batlog::ChargeKnown:0)|(o.charging?batlog::Charging:0)|(o.known&&o.calibrated&&rawValid&&!rail?batlog::Calibrated:0)),uint16_t(o.known&&o.calibrated&&rawValid&&!rail?o.cellMv:0)};
    // A known polarity with unstable status cannot prove noncharging.
    if(!retainUnknownCharge&&(c.chargeActive==0||c.chargeActive==1)&&!o.chargeKnown)return false;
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
    Serial.printf("BAT OBS quality=%d charge_known=%d charging=%d usb=%d bars_known=%d bars=%u calibrated=%d reason=%s adc_mv_min=%d median=%d max=%d\n",
      q.good,out.chargeKnown,out.charging,false,out.known,unsigned(out.bars),out.calibrated,qualityReason(q),q.low,q.median,q.high);
    return true;
  }
};
}}

