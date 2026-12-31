"""Full natural-discharge candidate: requires explicit verified storage/calibration/cutoff build gates."""
def patch_entry(path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('full-discharge entry drift: '+a[:100])
  s=s.replace(a,b)
 edit('#include "battery_file.hpp"','#include "battery_file.hpp"\n#include "battery_full.hpp"\n#include "battery_end_bitmap.hpp"')
 edit('uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;','''uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;
 RTC_NOINIT_ATTR batfull::Session fullSession;
 uint8_t terminal=0;bool terminalSubmitted=false;uint32_t terminalAt=0;
 bool fullActive(){return batfull::valid(fullSession);}
 void fullClear(){fullSession={};}''')
 edit('void restoreBatLog(){','''void restoreBatLog(){
 if(!sleep.restored()||!batfull::ready()||!batpersist::FileIO::verified())fullClear();''')
 edit('void batLogTick(uint64_t epoch){batLogTickInner(epoch);persistOrStop();}', '''bool fullSave(batpersist::Kind kind,const void*data,size_t n){
   batpersist::FileIO io;if(!io.openFile(fullSession.epoch,false))return false;
   batpersist::Log<batpersist::FileIO> log(io);if(log.scan()!=batpersist::Scan::Ready)return false;
   return log.append(kind,data,n);
 }
 void fullFinish(bool complete,uint32_t epoch,unsigned reason){
   if(!fullActive())return;uint8_t end[8]{};batpersist::put(end,epoch);batpersist::put(end+4,reason);
   const bool saved=fullSave(batpersist::Kind::End,end,sizeof end);fullClear();terminal=saved?(complete?1:2):3;terminalSubmitted=false;
   Serial.printf("BAT FULL outcome=%u persisted=%d\\n",terminal,saved);
 }
 void fullTick(uint64_t epoch){
   if(!fullActive())return;
   if(!batteryLogLoadOK()||!battery::validEpoch(epoch)||epoch<fullSession.last){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Load));return;}
   const bool first=fullSession.last==fullSession.epoch;
   if(first&&epoch-fullSession.epoch>=900){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Limit));return;}
   if(!first&&sleep.usbConnected()){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Usb));return;}
   if(!sleep.batteryUsbClear()||!batteryIdle()||(!first&&epoch-fullSession.last<300))return;
   batlog::Sample sample{};
   if(!batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&batteryLogLoadOK()&&batteryIdle();},sample)){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::ReadAbort));return;}
   const auto r=batfull::decide(sample,first,WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV);
   const auto t=powerLedger.status(millis());const auto sec=[](uint64_t ms){return uint32_t(ms/1000>UINT32_MAX?UINT32_MAX:ms/1000);};
   const batlog::Row row{uint32_t(epoch),sec(t.awake),sec(t.deepWindow),sample,powerMask(),0};
   if(!fullSave(batpersist::Kind::Sample,&row,sizeof row)){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Full));return;}
   fullSession.last=uint32_t(epoch);fullSession.check=batfull::seal(fullSession);
   if(r!=batfull::Result::Continue)fullFinish(r==batfull::Result::Complete,uint32_t(epoch),unsigned(r==batfull::Result::Complete?batlog::End::CalibratedLow:batlog::End::ReadAbort));
 }
 bool fullTerminal(){
   if(!terminal)return false;
   if(panel.fault()||renderFault){terminal=0;sleep.inhibit("terminal-panel-fault");return false;}
   if(panel.busy())return true;
   if(!terminalSubmitted){memset(frame.data,0,sizeof frame.data);const uint8_t*p=terminal==1?batfull::done:terminal==2?batfull::abort:batfull::fault;memcpy(frame.data+60*25,p,sizeof batfull::done);if(!panel.request(frame.data,true,nullptr)){if(terminal==3){terminal=0;sleep.inhibit("terminal-display-failed");return false;}terminal=3;return true;}terminalSubmitted=true;terminalAt=millis();return true;}
   if(!panel.lastTrace().acknowledged){terminal=3;terminalSubmitted=false;return true;}
   if(terminal==1){
     Serial.println("BAT FULL terminal frame ACK; entering no-timer sleep");
     if(sleep.batteryUsbClear()&&panel.prepareSleep()&&panel.readyForSleep())sleep.tryTerminalSleep();
     // If entry rejected or USB/input intervened, do not retain a false
     // shutdown claim on the glass. Replace with distinct fault screen.
     terminal=3;terminalSubmitted=false;return true;
   }
   // Abort/fault messages are not shutdown claims. Resume ordinary sleep after a short display.
   if(uint32_t(millis()-terminalAt)>=5000){terminal=0;forceFull=dirty=true;return false;}
   return true;
 }
 void batLogTick(uint64_t epoch){batLogTickInner(epoch);persistOrStop();fullTick(epoch);}''')
 edit(' if(!strncmp(b,"BAT LOG PERSIST",15)', ''' if(!strncmp(b,"BAT FULL",8)){
   if(!sleep.usbConnected()){Serial.println("BAT FULL local USB required");return;}
   if(!strcmp(b,"BAT FULL STOP")){fullFinish(false,uint32_t(sleep.epoch()),unsigned(batlog::End::User));return;}
   if(!strcmp(b,"BAT FULL HOME")){if(!fullActive()){terminal=0;forceFull=dirty=true;}return;}
   if(!strcmp(b,"BAT FULL ARM VERIFIED")){
     const uint64_t epoch=sleep.epoch();
     if(!batfull::ready()||!batteryRuntime.fullCalibrationValid(WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV)||!batpersist::FileIO::verified()||!batteryIdle()||!batteryLogLoadOK()||batteryLog.active()||fullActive()||terminal||!battery::validEpoch(epoch)){Serial.println("BAT FULL LOCKED: storage, measured calibration, charge polarity, verified full/cutoff evidence, healthy Home required");return;}
     batpersist::FileIO io;batpersist::Log<batpersist::FileIO> log(io);uint8_t meta[16]{};batpersist::put(meta,uint32_t(epoch));batpersist::put(meta+4,5);batpersist::put(meta+8,WATCHY_BAT_FULL_START_MV);batpersist::put(meta+12,WATCHY_BAT_FULL_STOP_MV);
     if(!io.openFile(uint32_t(epoch),true)||log.scan()!=batpersist::Scan::Blank||!log.append(batpersist::Kind::Begin,meta,sizeof meta)){Serial.println("BAT FULL storage failed; not armed");return;}
     fullSession={uint32_t(epoch),uint32_t(epoch),0};fullSession.check=batfull::seal(fullSession);Serial.println("BAT FULL ARMED natural profile 5min; physically disconnect all charge sources");return;
   }
   Serial.println("BAT FULL ARM VERIFIED / STOP / HOME; explicit approval and measured evidence required");return;
 }
 if(fullActive()&&!strncmp(b,"BAT LOG",7)){Serial.println("BAT FULL active; STOP first");return;}
 if(!strncmp(b,"BAT LOG PERSIST",15)''')
 edit('if(mask&&batteryLog.active())','if(mask&&fullActive())fullFinish(false,uint32_t(sleep.epoch()),unsigned(batlog::End::User));\n  if(mask&&terminal&&!fullActive()){if(terminalSubmitted){terminal=0;forceFull=dirty=true;}return;}\n  if(mask&&batteryLog.active())')
 edit('    wasBusy=panel.busy();','    wasBusy=panel.busy();\n    if(fullTerminal())return;')
 path.write_text(s)

def patch_sleep(path):
 s=path.read_text();anchor='  bool wantsSleep(bool uiIdle,uint64_t renderedEpoch) {'
 assert s.count(anchor)==1
 s=s.replace(anchor,'''  bool tryTerminalSleep(){
    const uint32_t now=millis();observeUsb(now);
    if(!keys_.releasedFor(now,80)||readRaw()||!usbClear(now)||Serial.available()>0)return false;
    clearWakeSources(); // no timer, only existing verified RTC-key recovery
    if(!configureRtcKeys()||esp_sleep_enable_ext1_wakeup_io(sleepdetail::kRtcMask,ESP_EXT1_WAKEUP_ANY_LOW)!=ESP_OK||!rtcKeysHigh()||usbHost()||Serial.available()>0){clearWakeSources();restoreDigitalKeys();return false;}
    sleepdetail::rtcRecord.magic=0;
    (void)esp_deep_sleep_try_to_start();
    clearWakeSources();restoreDigitalKeys();return false;
  }
'''+anchor);path.write_text(s)

def patch_runtime(path):
 s=path.read_text();anchor=' public:\n  static void calInfo()';assert s.count(anchor)==1
 s=s.replace(anchor,''' public:
  static bool fullCalibrationValid(int start,int stop){const auto c=calibration();return c.valid()&&(c.chargeActive==0||c.chargeActive==1)&&start<=c.cellHigh&&stop>=c.cellLow&&start>stop;}
  static void calInfo()''');path.write_text(s)
