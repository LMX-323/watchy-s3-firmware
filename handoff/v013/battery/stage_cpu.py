"""Opt-in short supervised CPU diagnostic, independent of persistent/full modes."""
def patch_entry(path):
 s=path.read_text(encoding='utf8')
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('CPU battery entry drift: '+a[:90])
  s=s.replace(a,b)
 edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "battery_cpu.hpp"\n#include "battery_cpu_view.hpp"')
 edit('batlog::Recorder batteryLog(rtcBatLog);','''batlog::Recorder batteryLog(rtcBatLog);
 batcpu::Control cpuBat;
 RTC_NOINIT_ATTR uint32_t cpuHalt,cpuHaltCheck;
 bool cpuTerminalSubmitted=false;
 uint32_t cpuTerminalAt=0,cpuStoppedAt=0;
 void cpuFinish(uint64_t);
 void cpuStop(batcpu::Why,bool=false);
 bool cpuShow(){return cpuBat.shown();}
 bool cpuHalted(){return cpuHalt==0x43505534u&&cpuHaltCheck==~cpuHalt;}
 ''')
 edit(' batteryLog.restore(sleep.restored(),warm,sleep.sleepSequence(),sleep.epoch());',''' batteryLog.restore(sleep.restored(),warm,sleep.sleepSequence(),sleep.epoch());
 // No CPU workload ever auto-resumes after a reset. A safety halt is
 // sticky until power-on or deliberate EXT1 key wake.
 if(reset==ESP_RST_POWERON||(reset==ESP_RST_DEEPSLEEP&&esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT1))cpuHalt=cpuHaltCheck=0;
 if(cpuHalted()){cpuBat.phase=batcpu::Phase::Stopped;cpuBat.why=batcpu::Why::Read;cpuBat.terminal=true;}
 ''')
 edit('void action(uint8_t mask){','''void action(uint8_t mask){
  if(mask&&cpuBat.active()){cpuStop(batcpu::Why::User);return;}
  if(cpuHalted())return;
  if(mask&&cpuShow()){cpuBat={};dirty=forceFull=true;return;}
 ''')
 edit('void commandLine(const char* b){','''void cpuFinish(uint64_t epoch){
   if(cpuBat.active())return;
   // The controller stopped FIRST; only then journal and display.
   batteryLog.stop(batcpu::logReason(cpuBat.why),epoch);
   dirty=true;cpuStoppedAt=millis();
   if(cpuBat.terminal){cpuHalt=0x43505534u;cpuHaltCheck=~cpuHalt;cpuTerminalAt=millis();cpuTerminalSubmitted=false;}
 }
 void cpuStop(batcpu::Why why,bool terminal){
   if(cpuBat.stop(why,terminal))cpuFinish(sleep.epoch());
 }
 bool cpuGuard(){return batteryLogLoadOK()&&!grayEnabled&&!patternMode;}
 void cpuTick(uint64_t epoch){
   if(!cpuBat.active())return;
   const uint32_t now=millis();
   if(cpuBat.service(now,epoch,sleep.usbConnected(),sleep.batteryUsbClear(),cpuGuard())){cpuFinish(epoch);return;}
   if(!cpuBat.due(now,sleep.batteryUsbClear(),batteryIdle()))return;
   batlog::Sample sample{};
   if(!batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&cpuGuard()&&batteryIdle();},sample,true)||
      !sleep.batteryUsbClear()||!cpuGuard()){cpuStop(batcpu::Why::Read,cpuBat.running());return;}
   // Sampling itself may take time: check deadlines again before acceptance.
   if(cpuBat.service(millis(),epoch,sleep.usbConnected(),sleep.batteryUsbClear(),cpuGuard())){cpuFinish(epoch);return;}
   cpuBat.accept(sample,millis());
   if(cpuBat.logDue(epoch)){
     const auto t=powerLedger.status(millis());
     const auto sec=[](uint64_t ms)->uint32_t{return ms/1000>UINT32_MAX?UINT32_MAX:uint32_t(ms/1000);};
     if(!batteryLog.append({uint32_t(epoch),sec(t.awake),sec(t.deepWindow),sample,powerMask(),0},millis())){
       if(cpuBat.active())cpuBat.stop(batcpu::Why::Read,cpuBat.running());
     }
     cpuBat.lastLogWall=uint32_t(epoch);dirty=true; // once per recorded minute
   }
   if(!cpuBat.active())cpuFinish(epoch);
 }
 bool cpuTerminalService(){
   if(!cpuHalted()){
     if(cpuBat.shown()&&!cpuBat.active()&&!panel.busy()&&uint32_t(millis()-cpuStoppedAt)>=10000){cpuBat={};dirty=forceFull=true;}
     return false;
   }
   if(panel.fault()||renderFault||!enabled||uint32_t(millis()-cpuTerminalAt)>=10000){sleep.tryTerminalSleep(false);return true;}
   if(cpuTerminalSubmitted&&!panel.busy()){
     if(panel.lastTrace().acknowledged&&panel.prepareSleep()&&panel.readyForSleep())sleep.tryTerminalSleep(true);
     sleep.tryTerminalSleep(false);return true;
   }
   return false;
 }
 void cpuBurnSlice(){
   // Single-core bounded ALU work; never drive sensor, radio, motor or rail.
   // Pause during display transport; existing loop delay remains in place.
   if(!cpuBat.burn(millis(),cpuGuard(),sleep.batteryUsbClear(),panel.busy()))return;
   const int64_t start=esp_timer_get_time();volatile uint32_t x=0x85ebca6b;
   for(unsigned i=0;i<30000;++i){x^=x<<13;x^=x>>17;x^=x<<5;
     if((i&63u)==63u&&esp_timer_get_time()-start>=2000)break;
   }
   (void)x;
 }
 void commandLine(const char* b){
 if(!strncmp(b,"BAT CPU",7)&&(b[7]==0||b[7]==' ')){
   if(!sleep.usbConnected()){Serial.println("BAT CPU local USB only");return;}
   if(!strcmp(b,"BAT CPU STATUS")){Serial.printf("BAT CPU phase=%u cutoff=%u start_min=%u voltage_gate=%d platform_gate=%d calibration_covers=%d rows=%u reason=%s storage=RTC_ONLY\\n",unsigned(cpuBat.phase),batcpu::StopMv,batcpu::StartMv,WATCHY_BAT_CPU_VOLTAGE_VERIFIED,WATCHY_BAT_CPU_PLATFORM_VERIFIED,batteryRuntime.cpuCalibrationValid(),unsigned(batteryLog.journal().count),batcpu::reason(cpuBat.why));return;}
   if(!strcmp(b,"BAT CPU STOP")){cpuStop(batcpu::Why::User);return;}
   if(!strcmp(b,"BAT CPU ARM VERIFIED 5")||!strcmp(b,"BAT CPU ARM VERIFIED 15")){
     const unsigned mins=!strcmp(b,"BAT CPU ARM VERIFIED 5")?5:15;
     const uint64_t epoch=sleep.epoch();
     if(cpuHalted()||!boardOK()||!cpuGuard()||!batteryIdle()||batteryLog.journal().magic==batlog::Magic||
        !cpuBat.arm(millis(),epoch,mins,batteryRuntime.cpuCalibrationValid())){
       Serial.println("BAT CPU LOCKED: measured voltage/charge/polarity and independent platform proof, valid idle Home, old log exported/cleared required");return;}
     if(!batteryLog.arm(1,epoch,batlog::Profile::Cpu)){cpuBat={};Serial.println("BAT CPU log unavailable; no test");return;}
     dirty=forceFull=true;Serial.println("BAT CPU ARMED: supervised only; unplug all cables within 120s; no load till first valid >=3650mV; stop at 3400mV; RTC only");return;
   }
   Serial.println("BAT CPU STATUS / ARM VERIFIED 5|15 / STOP; BAT LOG EXPORT after stop");return;
 }
 if(cpuHalted())return;
 if(cpuBat.active()){Serial.println("BAT CPU active; STOP first");return;}
 ''')
 edit('  state.nowEpochSeconds=epoch;\n  batLogTick(epoch);','  state.nowEpochSeconds=epoch;\n  if(cpuShow())cpuTick(epoch);else batLogTick(epoch);')
 edit(' && nav.state().page==mite::Page::Home)dirty=true;',' && nav.state().page==mite::Page::Home&&!cpuShow())dirty=true;')
 edit('    wasBusy=panel.busy();','    wasBusy=panel.busy();\n    if(cpuTerminalService())return;')
 # The original normal automatic battery polling cannot trigger extra draws
 # or interfere with a guarded CPU sample while the test page is visible.
 edit('    if(usbClear&&batteryIdle()){','    if(usbClear&&batteryIdle()&&!cpuShow()){')
 edit('      if(patternMode){d67TestPattern(frame.data,patternId);r.rendered=true;}','      if(cpuShow()){edges=nullptr;r=renderCpuBattery(cpuBat,millis(),batteryLog.journal().count,frame);}\n      else if(patternMode){d67TestPattern(frame.data,patternId);r.rendered=true;}')
 edit('        ++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();','        ++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();\n        if(cpuHalted())cpuTerminalSubmitted=true;')
 edit('const bool idle=!batteryLog.preventSleep()&&','const bool idle=!cpuBat.active()&&!cpuHalted()&&!batteryLog.preventSleep()&&')
 edit('  powerObserve();\n  delay(panel.fastProfile()', '  if(cpuTerminalService())return;\n  cpuBurnSlice();\n  powerObserve();\n  delay(panel.fastProfile()')
 path.write_text(s,encoding='utf8')

def patch_runtime(path):
 s=path.read_text(encoding='utf8')
 anchor=' public:\n  static void calInfo()'
 if s.count(anchor)!=1:raise SystemExit('CPU calibration anchor drift')
 s=s.replace(anchor,''' public:
  static bool cpuCalibrationValid(){const auto c=calibration();return c.valid()&&(c.chargeActive==0||c.chargeActive==1)&&c.cellLow<=3400&&c.cellHigh>=3650;}
  static void calInfo()''')
 path.write_text(s,encoding='utf8')
