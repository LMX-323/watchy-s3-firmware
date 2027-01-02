"""Integrated ADC estimate; no experiment, physical cutoff or extra wake."""
from pathlib import Path
import shutil

def install(root, fault):
    root=Path(root);target=root/'Zhiyu';ui=root/'dep_src/ui';core=root/'dep_src/portable/firmware_core.hpp'
    shutil.copy2(Path(__file__).with_name('empirical_curve.hpp'),target/'empirical_curve.hpp')
    def edit(path,a,b):
        s=path.read_text(encoding='utf-8-sig')
        if s.count(a)!=1:raise ValueError(f'{path.name} anchor {s.count(a)}: {a[:100]}')
        path.write_text(s.replace(a,b,1),encoding='utf-8')
    def p(f,a,b):edit(target/f,a,b)
    obs='battery_observation.hpp'
    p(obs,'#include <initializer_list>','#include <initializer_list>\n#include "empirical_curve.hpp"')
    p(obs,'uint8_t bars=0; int cellMv=0;','uint8_t bars=0; int cellMv=0; bool pctKnown=false,pctSaturated=false;uint8_t pct=0;')
    reasonSat='out.reason=Reason::Saturated;' if fault else ''
    reasonEst='out.reason=Reason::Estimated;' if fault else ''
    p(obs,'inline bool due(uint32_t now',f'''inline uint8_t journalBars(uint32_t packed){{return uint8_t(packed&255u);}}
inline uint8_t journalPct(uint32_t packed){{return uint8_t((packed>>8)&255u);}}
inline Observation withEmpirical(Observation out,Quality q,Quality raw,Calibration c,int level,bool usb){{
 if(usb||out.charging||((c.chargeActive==0||c.chargeActive==1)&&(level!=0&&level!=1))||c.adcLow||c.adcHigh||c.cellLow||c.cellHigh)return out;
 if(q.low<EmpiricalFloorMv||q.median<q.low||q.high<q.median||q.high-q.low>MaxSpreadMv||q.high>EmpiricalHighMv)return out;
 if(q.high>AdcMaxMv){{
  // A second nine-code batch, under the existing live USB guard.
  if(raw.low<3500||raw.median<raw.low||raw.high<raw.median||raw.high>4095||raw.high-raw.low>120)return out;
  if(raw.median>=4090&&raw.low>=4085&&q.low>=3100){{
   out.pctKnown=true;out.pctSaturated=true;out.pct=100;{reasonSat}return out;
  }}
  if(raw.high>=4090)return out; // mixed clipping is unresolved
 }} else if(!q.good)return out;
 out.pctKnown=true;out.pct=empiricalPercent(q.median);{reasonEst}
 // Zero bars inhibits existing optional-load guards, not physical cutoff.
 if(out.known&&q.median<=EmpiricalStopMv)out.bars=0;
 return out;
}}
inline bool due(uint32_t now''')
    p(obs,'JournalMagic=0x57425433u','JournalMagic=0x57425434u')
    p(obs,'if(o.known&&!o.charging&&o.bars<=3){j.flags|=2;j.bars=o.bars;}','''if(o.known&&!o.charging&&o.bars<=3){j.flags|=2;j.bars=o.bars;}
    if(o.pctKnown&&!o.charging&&o.pct<=100&&(!o.pctSaturated||o.pct==100)){j.flags|=4u|(o.pctSaturated?8u:0u);j.bars|=uint32_t(o.pct)<<8;}''')
    p(obs,'(j.flags==0||j.flags==1||j.flags==3)&&j.checksum==journalChecksum(j)&&j.complement==~j.checksum&&','((j.flags&~15u)==0)&&(!(j.flags&14u)||(j.flags&1u))&&j.checksum==journalChecksum(j)&&j.complement==~j.checksum&&')
    p(obs,'((j.flags==3&&validEpoch(j.sampleEpoch)&&j.bars<=3)||(j.flags!=3&&j.bars==0&&((j.flags!=0)||!j.sampleEpoch)));','''((j.flags&6u)?validEpoch(j.sampleEpoch):true)&&((j.flags&2u)?journalBars(j.bars)<=3:journalBars(j.bars)==0)&&
    ((j.flags&4u)?journalPct(j.bars)<=100:journalPct(j.bars)==0)&&(!(j.flags&8u)||((j.flags&4u)&&!(j.flags&2u)&&journalPct(j.bars)==100))&&
    (j.bars&0xffff0000u)==0&&(j.flags!=0||!j.sampleEpoch);''')
    p(obs,'j.flags==3&&now-j.sampleEpoch<=60','(j.flags&6u)&&now-j.sampleEpoch<=60')
    old='o.known=true;o.bars=uint8_t(j.bars);o.calibrated=c.valid();'+('o.reason=Reason::Cached;' if fault else '')
    new='o.known=(j.flags&2u)!=0;o.bars=journalBars(j.bars);o.calibrated=o.known&&c.valid();o.pctKnown=(j.flags&4u)!=0;o.pct=journalPct(j.bars);o.pctSaturated=(j.flags&8u)!=0;'+('o.reason=o.pctSaturated?Reason::Saturated:Reason::Cached;' if fault else '')
    p(obs,old,new)
    rt='battery_runtime.hpp'
    p(rt,'    delayedEpoch_=0;\n    sampled_=true;last_=now;','''    Quality rawCode{};
    if(q.high>AdcMaxMv&&q.high<=EmpiricalHighMv){
      uint16_t codes[Samples];const int first=level;
      for(unsigned i=0;i<Samples;++i){
        if(!clear()){invalidateCache();out=Observation{};return true;}
        codes[i]=boundedSample(analogRead(9));
        if(!clear()){invalidateCache();out=Observation{};return true;}
        if(digitalRead(46)!=first)level=-1;
      }
      rawCode=summarize(codes);
    }
    if(!clear()){invalidateCache();out=Observation{};return true;}
    delayedEpoch_=0;
    sampled_=true;last_=now;''')
    if fault:
        for a in ('if(!clear()){invalidateCache();out=Observation{};return true;}',):
            path=target/rt;rawtext=path.read_text(encoding='utf8');assert rawtext.count(a)==3;path.write_text(rawtext.replace(a,a.replace('Observation{}','unknown(Reason::UsbGuard)')),encoding='utf8')
    p(rt,'out=interpret(q,calibration(),level,false,(retained_.flags&2u)?int(retained_.bars):-1);','out=withEmpirical(interpret(q,calibration(),level,false,(retained_.flags&2u)?int(journalBars(retained_.bars)):-1),q,rawCode,calibration(),level,false);')
    p(rt,'    retained_=record(calibration(),true,epoch,out);','''    retained_=record(calibration(),true,epoch,out);
    Serial.printf("BAT ESTIMATE known=%d percent=%u saturated_display=%d adc_mv=%d safety_bars_known=%d safety_bars=%u\\n",out.pctKnown,unsigned(out.pct),out.pctSaturated,q.median,out.known,unsigned(out.bars));''')
    p(rt,'const auto o=interpret(q,calibration(),level,usb);','const auto o=withEmpirical(interpret(q,calibration(),level,usb),q,rawCode,calibration(),level,usb);')
    edit(core,'bool batteryBarsKnown{}; uint8_t batteryBars{};','bool batteryEstimateKnown{},batteryEstimateSaturated{};uint8_t batteryEstimatePct{};\n    bool batteryBarsKnown{}; uint8_t batteryBars{};')
    ino='Zhiyu.ino'
    old='state.batteryBarsKnown'+('!=o.known||state.batteryBars!=o.bars||state.chargingKnown!=o.chargeKnown||state.charging!=o.charging' if fault else '==o.known&&state.batteryBars==o.bars&&state.chargingKnown==o.chargeKnown&&state.charging==o.charging')
    expr='state.batteryEstimateKnown!=o.pctKnown||state.batteryEstimatePct!=o.pct||state.batteryEstimateSaturated!=o.pctSaturated'
    p(ino,old,old+('||'+expr if fault else '&&!('+expr+')'))
    # Media stage may be absent; affect only the browser/reader power gate,
    # never playback, motor, PPG, charging or full-discharge interlocks.
    entry=target/ino
    if 'bool musicBrowseAllowed(){' in entry.read_text(encoding='utf8'):
        old_gate='bool musicBrowseAllowed(){return enabled&&!renderFault&&!panel.fault()&&!patternMode&&!weatherBusy()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!stepRuntime.unsafe()&&(sleep.usbConnected()||(state.batteryBarsKnown&&state.batteryBars>0))'
        new_gate='bool musicBrowseAllowed(){return enabled&&!renderFault&&!panel.fault()&&!patternMode&&!weatherBusy()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!stepRuntime.unsafe()&&battery::storageBrowsePower(sleep.usbConnected(),state.batteryBarsKnown,state.batteryBars,state.batteryEstimateKnown,state.batteryEstimatePct,state.batteryEstimateSaturated)'
        p(ino,old_gate,new_gate)
    p(ino,'state.batteryBarsKnown=o.known;state.batteryBars=o.bars;','state.batteryEstimateKnown=o.pctKnown;state.batteryEstimatePct=o.pct;state.batteryEstimateSaturated=o.pctSaturated;state.batteryBarsKnown=o.known;state.batteryBars=o.bars;')
    p(ino,'(state.batteryBarsKnown||state.chargingKnown||(batteryRuntime.journal().flags&2u))','(state.batteryEstimateKnown||state.batteryBarsKnown||state.chargingKnown||(batteryRuntime.journal().flags&6u))')
    p(ino,'d.batteryBars=state.batteryBars;','d.batteryBars=state.batteryBars;d.estimateKnown=state.batteryEstimateKnown;d.estimatePct=state.batteryEstimatePct;d.estimateSaturated=state.batteryEstimateSaturated;')
    p('settings_list.hpp','bool batteryKnown=false;unsigned batteryBars=0;','bool batteryKnown=false;unsigned batteryBars=0;bool estimateKnown=false,estimateSaturated=false;uint8_t estimatePct=0;')
    p('settings_list.hpp','char b[8];snprintf(b,sizeof b,"%u/3",d.batteryBars<=3?d.batteryBars:3);','char b[8];if(d.estimateKnown&&d.estimatePct<=100)snprintf(b,sizeof b,"%u%%",unsigned(d.estimatePct));else snprintf(b,sizeof b,"%u/3",d.batteryBars<=3?d.batteryBars:3);')
    p('settings_list.hpp','d.batteryKnown?b:', '(d.estimateKnown&&d.estimatePct<=100)||d.batteryKnown?b:')
    if fault:
        edit(ui/'fault_policy.hpp','Cached,ClockInvalid };','Cached,ClockInvalid,Saturated };')
        edit(ui/'fault_policy.hpp',' case Battery::Disabled:return',' case Battery::Saturated:return "饱和上限";\n case Battery::Disabled:return')
        # Reuse already licensed and staged glyphs.
        edit(ui/'fault_policy.hpp',' case Battery::UsbGuard:return "拔线后重测";',' case Battery::Saturated:return "未校准";\n case Battery::UsbGuard:return "拔线后重测";')
        p('settings_list.hpp','watchy::faultui::batteryStatus(d.batteryReason,d.batteryKnown,d.batteryBars)','watchy::faultui::batteryStatus(d.batteryReason,d.estimateKnown||d.batteryKnown,d.estimateKnown?(d.estimatePct==0?0u:d.estimatePct<=33?1u:d.estimatePct<=66?2u:3u):d.batteryBars)')
        p('settings_list.hpp','watchy::faultui::batteryHint(d.batteryReason,d.batteryKnown,d.batteryBars)','watchy::faultui::batteryHint(d.batteryReason,d.estimateKnown||d.batteryKnown,d.estimateKnown?(d.estimatePct==0?0u:d.estimatePct<=33?1u:d.estimatePct<=66?2u:3u):d.batteryBars)')
    u=ui/'mite_theme_stockface';home=u/'home.cpp'
    edit(home,'void batteryArea(const State&s,SEG7Watchface&stock){','''bool displayBatteryKnown(const State&s){return (s.batteryEstimateKnown&&s.batteryEstimatePct<=100)||(s.batteryBarsKnown&&s.batteryBars<=3);}
unsigned displayBatteryBars(const State&s){return s.batteryEstimateKnown&&s.batteryEstimatePct<=100?(s.batteryEstimatePct==0?0:s.batteryEstimatePct<=33?1:s.batteryEstimatePct<=66?2:3):s.batteryBars;}
bool displayBatteryEstimate(const State&s){return s.batteryEstimateKnown&&s.batteryEstimatePct<=100;}
int displayBatteryFill(const State&s,int w){
 if(!displayBatteryEstimate(s)||w<=0)return 0;
 const int fill=(int(s.batteryEstimatePct)*w+50)/100;
 return s.batteryEstimatePct&&fill==0?1:fill;
}
void batteryArea(const State&s,SEG7Watchface&stock){''')
    edit(home,'const bool bands=s.batteryBarsKnown&&s.batteryBars<=3;','const bool bands=displayBatteryKnown(s);')
    edit(home,'const uint8_t bars=s.batteryBars;','const uint8_t bars=uint8_t(displayBatteryBars(s));')
    edit(home,'for(uint8_t i=0;i<bars;++i)mDisplay.fillRect(158+8*i,80,6,10,c);','if(displayBatteryEstimate(s)){const int w=displayBatteryFill(s,26);if(w)mDisplay.fillRect(158,80,w,10,c);}else for(uint8_t i=0;i<bars;++i)mDisplay.fillRect(158+8*i,80,6,10,c);')
    edit(u/'original_draw.inc','if(s.batteryBarsKnown&&s.batteryBars<=3){','if(displayBatteryKnown(s)){')
    edit(u/'original_draw.inc','i<s.batteryBars;','i<displayBatteryBars(s);')
    edit(u/'original_draw.inc','for(unsigned i=0;i<displayBatteryBars(s);++i)mDisplay.fillRect(163+9*i,78,7,11,FOREGROUND_COLOR);','if(displayBatteryEstimate(s)){const int w=displayBatteryFill(s,27);if(w)mDisplay.fillRect(163,78,w,11,FOREGROUND_COLOR);}else for(unsigned i=0;i<displayBatteryBars(s);++i)mDisplay.fillRect(163+9*i,78,7,11,FOREGROUND_COLOR);')
    edit(u/'merchant_games.inc','if(!s.batteryBarsKnown||s.batteryBars>3){','if(!displayBatteryKnown(s)){')
    edit(u/'merchant_games.inc','j<s.batteryBars;','j<displayBatteryBars(s);')
    edit(u/'merchant_games.inc','for(unsigned j=0;j<displayBatteryBars(s);++j)mDisplay.fillRect(x+2+int(j)*cell,y+2,cell-1,4,FOREGROUND_COLOR);','if(displayBatteryEstimate(s)){const int fill=displayBatteryFill(s,w-4);if(fill)mDisplay.fillRect(x+2,y+2,fill,4,FOREGROUND_COLOR);}else for(unsigned j=0;j<displayBatteryBars(s);++j)mDisplay.fillRect(x+2+int(j)*cell,y+2,cell-1,4,FOREGROUND_COLOR);')
