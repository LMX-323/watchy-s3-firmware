"""Full natural-discharge candidate: requires explicit verified storage/calibration/cutoff build gates."""
def patch_entry(path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('full-discharge entry drift: '+a[:100])
  s=s.replace(a,b)
 edit('#include "battery_file.hpp"','#include "battery_file.hpp"\n#include "battery_full.hpp"\n#include "battery_end_bitmap.hpp"\n#include <atomic>\n#include <freertos/FreeRTOS.h>\n#include <freertos/task.h>\n#include <esp_random.h>')
 edit('uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;','''uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;
 RTC_NOINIT_ATTR batfull::Session fullSession;
 RTC_NOINIT_ATTR uint32_t fullStopMagic,fullStopCheck;
 uint8_t terminal=0;bool terminalSubmitted=false;uint32_t terminalAt=0,terminalStart=0,bootWall=0,bootMs=0;
 enum : uint8_t {JobIdle,JobPending,JobOK,JobFail};
 struct FullJob {batfull::Session session;batlog::Row row;uint32_t epoch,reason;bool sample,end;};
 static FullJob fullJob{};static std::atomic<uint8_t> jobState{JobIdle};static uint32_t jobAt=0;
 void fullFinish(bool,uint32_t,unsigned);
 bool fullActive(){return batfull::valid(fullSession)&&!terminal;}
 void fullClear(){fullSession={};}
 void fullLatch(uint8_t outcome){fullStopMagic=0x53414645u;fullStopCheck=~fullStopMagic;terminal=outcome;terminalSubmitted=false;terminalStart=millis();fullClear();}
 uint32_t bootElapsed(){return uint32_t(millis()-bootMs)/1000u;}''')
 edit('void restoreBatLog(){','''void restoreBatLog(){
 const uint32_t now=uint32_t(sleep.epoch());bootWall=now;bootMs=millis();
 const auto fullReset=esp_reset_reason();
 if(fullReset!=ESP_RST_POWERON&&!(fullReset==ESP_RST_DEEPSLEEP&&esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT1)&&fullStopMagic==0x53414645u&&fullStopCheck==~fullStopMagic){fullLatch(3);}
 else {fullStopMagic=fullStopCheck=0;const bool wasFull=batfull::valid(fullSession);if(!batfull::ready()||!batpersist::FileIO::verified()||!batfull::recover(fullSession,sleep.restored(),sleep.sleepSequence(),now)){if(wasFull&&fullReset!=ESP_RST_POWERON)fullLatch(3);else fullClear();}}''')
 edit('void batLogTick(uint64_t epoch){batLogTickInner(epoch);persistOrStop();}', '''void fullWorker(void*){
   const auto j=fullJob;bool ok=false;
   {batpersist::FileIO io;if(io.openFile(j.session.epoch,false)){
     batpersist::Log<batpersist::FileIO> log(io);uint8_t meta[24]{};batfull::metadata(meta,j.session,WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV);
     ok=log.scan()==batpersist::Scan::Ready&&log.count()==size_t(j.session.rows)+1&&log.matchesBegin(meta,sizeof meta);
     if(ok&&j.sample)ok=log.append(batpersist::Kind::Sample,&j.row,sizeof j.row);
     if(ok&&j.end){uint8_t e[8]{};batpersist::put(e,j.epoch);batpersist::put(e+4,j.reason);ok=log.append(batpersist::Kind::End,e,sizeof e);}
   }} // close/unmount happens in the worker only; main never waits for its lock
   jobState.store(ok?JobOK:JobFail,std::memory_order_release);vTaskDelete(nullptr);
 }
 bool startFullJob(const FullJob& j){
   if(jobState.load()!=JobIdle)return false;fullJob=j;jobAt=millis();jobState.store(JobPending,std::memory_order_release);
   if(xTaskCreate(fullWorker,"bat-file",8192,nullptr,2,nullptr)!=pdPASS){jobState.store(JobFail);return false;}return true;
 }
 void fullFinish(bool complete,uint32_t epoch,unsigned reason){
   if(!fullActive())return;const auto copy=fullSession;
   fullLatch(complete?1:2); // latch FIRST. No sampled load or ordinary sleep may follow.
   if(jobState.load()!=JobIdle){terminal=3;return;}
   if(!startFullJob({copy,{},epoch,reason,false,true}))terminal=3;
 }
 void fullTick(uint64_t epoch){
   if(!fullActive())return;
   if(!batteryLogLoadOK()||!battery::validEpoch(epoch)||!batfull::clockOK(uint32_t(epoch),bootWall,bootElapsed())||batfull::expired(fullSession,uint32_t(epoch),bootElapsed())){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Time));return;}
   if(jobState.load()!=JobIdle)return;
   const bool first=fullSession.rows==0;
   if(!first&&sleep.usbConnected()){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::Usb));return;}
   if(!sleep.batteryUsbClear()||!batteryIdle()||(!first&&epoch-fullSession.last<batfull::SampleSec))return;
   batlog::Sample sample{};
   if(!batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&batteryLogLoadOK()&&batteryIdle();},sample)){fullFinish(false,uint32_t(epoch),unsigned(batlog::End::ReadAbort));return;}
   const auto r=batfull::decide(sample,first,WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV);
   const auto t=powerLedger.status(millis());const auto sec=[](uint64_t ms){return uint32_t(ms/1000>UINT32_MAX?UINT32_MAX:ms/1000);};
   const batlog::Row row{uint32_t(epoch),sec(t.awake),sec(t.deepWindow),sample,powerMask(),0};
   const auto copy=fullSession;
   if(r!=batfull::Result::Continue)fullLatch(r==batfull::Result::Complete?1:3);
   const unsigned reason=unsigned(r==batfull::Result::Complete?batlog::End::CalibratedLow:batlog::End::ReadAbort);
   if(!startFullJob({copy,row,uint32_t(epoch),reason,true,r!=batfull::Result::Continue})){if(!terminal)fullLatch(3);else terminal=3;}
 }
 bool fullTerminal(){
   const auto job=jobState.load(std::memory_order_acquire);
   if(job==JobPending){
     if(batfull::terminalAction(true,uint32_t(millis()-jobAt),0,false,false,false,false)==batfull::TerminalAction::Wait)return true;
     // Never close, delete or wait on a stuck worker. Sleep fallback may
     // interrupt a write; valid prefix is recoverable, FAT itself is not assured.
     if(!terminal)fullLatch(3);else terminal=3;
     sleep.tryTerminalSleep(false);return true;
   }
   if(job==JobOK||job==JobFail){
     if(!terminal&&job==JobOK){fullSession.rows++;fullSession.last=fullJob.epoch;fullSession.lastBudget=fullSession.budget+bootElapsed();fullSession.check=batfull::seal(fullSession);}
     else if(job==JobFail){if(!terminal)fullLatch(3);else terminal=3;}
     jobState.store(JobIdle);
   }
   if(!terminal)return false;
   const auto next=batfull::terminalAction(false,0,uint32_t(millis()-terminalStart),panel.fault()||renderFault,panel.busy(),terminalSubmitted,panel.lastTrace().acknowledged);
   if(next==batfull::TerminalAction::SleepNoKeys){sleep.tryTerminalSleep(false);return true;}
   if(next==batfull::TerminalAction::Wait)return true;
   if(next==batfull::TerminalAction::Render){
     if(terminal==1&&!sleep.terminalPreflight()){terminal=3;sleep.tryTerminalSleep(false);return true;}
     memset(frame.data,0,sizeof frame.data);const uint8_t*p=terminal==1?batfull::done:terminal==2?batfull::abort:batfull::fault;memcpy(frame.data+60*25,p,sizeof batfull::done);
     if(!panel.request(frame.data,true,nullptr)){sleep.tryTerminalSleep(false);return true;}
     terminalSubmitted=true;terminalAt=millis();return true;
   }
   if(panel.prepareSleep()&&panel.readyForSleep())sleep.tryTerminalSleep(true);
   sleep.tryTerminalSleep(false);return true;
 }
 void batLogTick(uint64_t epoch){if(terminal){if(!enabled)sleep.tryTerminalSleep(false);return;}if(fullActive()||jobState.load()!=JobIdle){fullTick(epoch);return;}batLogTickInner(epoch);persistOrStop();}''')
 edit(' if(!strncmp(b,"BAT LOG PERSIST",15)', ''' if(terminal)return;
 if(jobState.load()!=JobIdle){if(fullActive()&&!strcmp(b,"BAT FULL STOP"))fullFinish(false,uint32_t(sleep.epoch()),unsigned(batlog::End::User));return;}
 if(!strncmp(b,"BAT FULL",8)){
   if(!sleep.usbConnected()){Serial.println("BAT FULL local USB required");return;}
   if(!strcmp(b,"BAT FULL STATUS")){Serial.printf("BAT FULL active=%d candidate_preset_3200=%d candidate_preset_3400=%d stop_cell_mv=%d start_cell_mv=%d voltage_gate=%d platform_gate=%d calibration_covers=%d storage_config=%d ready_parameters=%d; physical evidence still required\\n",fullActive(),WATCHY_BAT_FULL_CUTOFF_PRESET_3200,WATCHY_BAT_FULL_CUTOFF_PRESET_3400,WATCHY_BAT_FULL_STOP_MV,WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_VERIFIED,WATCHY_BAT_FULL_PLATFORM_VERIFIED,batteryRuntime.fullCalibrationValid(WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV),batpersist::FileIO::verified(),batfull::ready());return;}
   if(!strcmp(b,"BAT FULL STOP")){fullFinish(false,uint32_t(sleep.epoch()),unsigned(batlog::End::User));return;}
   if(!strcmp(b,"BAT FULL ARM VERIFIED")){
     const uint64_t epoch=sleep.epoch();
     if(!batfull::ready()||!batteryRuntime.fullCalibrationValid(WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV)||!batpersist::FileIO::verified()||!batteryIdle()||!batteryLogLoadOK()||batteryLog.journal().magic==batlog::Magic||fullActive()||terminal||!battery::validEpoch(epoch)){Serial.println("BAT FULL LOCKED: storage, measured calibration, charge polarity, verified full/cutoff evidence, healthy Home required");return;}
     batpersist::FileIO io;batpersist::Log<batpersist::FileIO> log(io);batfull::Session candidate{};candidate.epoch=candidate.last=uint32_t(epoch);candidate.nonce=esp_random();candidate.nonce2=esp_random();candidate.check=batfull::seal(candidate);uint8_t meta[24]{};batfull::metadata(meta,candidate,WATCHY_BAT_FULL_START_MV,WATCHY_BAT_FULL_STOP_MV);
     if(!io.openFile(uint32_t(epoch),true)||log.scan()!=batpersist::Scan::Blank||!log.append(batpersist::Kind::Begin,meta,sizeof meta)){Serial.println("BAT FULL storage failed; not armed");return;}
     fullSession=candidate;bootWall=uint32_t(epoch);bootMs=millis();fullStopMagic=fullStopCheck=0;Serial.println("BAT FULL ARMED natural profile 5min; physically disconnect all charge sources");return;
   }
   Serial.println("BAT FULL STATUS / ARM VERIFIED / STOP; recover via RTC key or physical reset; explicit approval and measured evidence required");return;
 }
 if(fullActive()&&!strncmp(b,"BAT LOG",7)){Serial.println("BAT FULL active; STOP first");return;}
 if(!strncmp(b,"BAT LOG PERSIST",15)''')
 edit('if(mask&&batteryLog.active())','if(mask&&fullActive())fullFinish(false,uint32_t(sleep.epoch()),unsigned(batlog::End::User));\n  if(terminal||jobState.load()!=JobIdle)return;\n  if(mask&&batteryLog.active())')
 edit('void powerBeforeSleep(uint32_t seq){', 'void powerBeforeSleep(uint32_t seq){\n if(fullActive()){fullSession.budget+=bootElapsed();bootMs=millis();bootWall=uint32_t(sleep.epoch());fullSession.wakeWall=uint32_t(sleep.epoch());fullSession.seq=seq;fullSession.check=batfull::seal(fullSession);}')
 edit('    wasBusy=panel.busy();','    wasBusy=panel.busy();\n    if(fullTerminal())return;')
 path.write_text(s)

def patch_sleep(path):
 s=path.read_text();anchor='  bool wantsSleep(bool uiIdle,uint64_t renderedEpoch) {'
 assert s.count(anchor)==1
 s=s.replace(anchor,'''  bool terminalPreflight(){return esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL)==ESP_OK;}
  void tryTerminalSleep(bool allowKeys){
    // No timer allowed even if keys are held or USB arrives. A key wake is
    // optional; physical reset/reconnect recovery is required for fallback.
    const auto clear=[](){return esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL)==ESP_OK;};
    if(!clear()){if(!clear()){sleepdetail::rtcRecord.magic=0;esp_restart();return;}}
    if(allowKeys&&esp_sleep_disable_ext1_wakeup_io(0)==ESP_OK&&keys_.releasedFor(millis(),80)&&!readRaw()&&!usbHost()&&Serial.available()==0){
      if(!configureRtcKeys()||esp_sleep_enable_ext1_wakeup_io(sleepdetail::kRtcMask,ESP_EXT1_WAKEUP_ANY_LOW)!=ESP_OK||!rtcKeysHigh()||usbHost()||Serial.available()>0){if(!clear()){esp_restart();return;}restoreDigitalKeys();}
    }
    sleepdetail::rtcRecord.magic=0;
    (void)esp_deep_sleep_try_to_start();
    // Rejection: remove *all* sources and invoke unconditional deep sleep.
    if(!clear()){esp_restart();return;}
    esp_deep_sleep_start();
  }
''' +anchor);path.write_text(s)

def patch_runtime(path):
 s=path.read_text();anchor=' public:\n  static void calInfo()';assert s.count(anchor)==1
 s=s.replace(anchor,''' public:
  static bool fullCalibrationValid(int start,int stop){const auto c=calibration();return c.valid()&&(c.chargeActive==0||c.chargeActive==1)&&start<=c.cellHigh&&stop>=c.cellLow&&start>stop;}
  static void calInfo()''');path.write_text(s)


