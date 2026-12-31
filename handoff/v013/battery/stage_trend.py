"""Opt-in TF raw diagnostic and bounded natural ADC trend; no full-discharge gates."""
def patch_entry(path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('trend entry drift: '+a[:100])
  s=s.replace(a,b)
 edit('#include "battery_file.hpp"','''#include "battery_file.hpp"
#include "battery_tf_raw.hpp"
#include "battery_tf_test.hpp"
#include "battery_trend.hpp"
#include <atomic>
#include <errno.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#if WATCHY_BAT_FILE_VERIFIED || (defined(WATCHY_BAT_FULL_VERIFIED) && WATCHY_BAT_FULL_VERIFIED) || (defined(WATCHY_BAT_FULL_PLATFORM_VERIFIED) && WATCHY_BAT_FULL_PLATFORM_VERIFIED)
#error Trend build cannot use internal FAT or full-discharge gates
#endif
#ifndef WATCHY_BAT_TREND_VERIFIED
#define WATCHY_BAT_TREND_VERIFIED 0
#endif
#ifndef WATCHY_BAT_TREND_PROOF_EPOCH
#define WATCHY_BAT_TREND_PROOF_EPOCH 0
#define WATCHY_BAT_TREND_PROOF_SEED 0
#define WATCHY_BAT_TREND_PROOF_CRC 0
#endif''')
 edit('uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;','''uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;
 RTC_NOINIT_ATTR battrend::Session trendSession;
 RTC_NOINIT_ATTR uint32_t trendStopCookie,trendStopCheck;
 enum : uint8_t {JIdle,JPending,JOK,JFail};
 enum class TrendJob:uint8_t {Probe,TestWrite,TestRead,Begin,Row,End,Export,LegacyExport};
 struct TrendWork {TrendJob op;battrend::Session session;uint32_t epoch,seed,crc,reason,stage,error,generation;uint64_t bytes;uint8_t data[40];};
 static TrendWork trendWork{};static std::atomic<uint8_t> trendJob{JIdle};static batprobe::Result tfResult{};
 static battrend::BeginControl beginControl{};static uint32_t nextGeneration=0,trendEndAt=0;
 static uint32_t trendJobAt=0,trendJobLimit=0,trendBootMs=0,trendBootWall=0,trendEndReason=0,tfAuthAt=0,trendAuthAt=0;
 static bool tfAuthorized=false,trendSupervised=false,trendStopping=false,trendHung=false,tfProbed=false,tfProofMatched=false,tfLinkLost=false;
 bool trendActive(){return battrend::valid(trendSession);}
 void trendStop(unsigned,uint32_t);
 uint32_t trendElapsed(){return uint32_t(millis()-trendBootMs)/1000;}
 void trendClear(){trendSession={};trendStopping=false;trendEndReason=trendEndAt=0;beginControl={};}
 void trendLatch(){trendStopCookie=0x54535450u;trendStopCheck=~trendStopCookie;trendHung=true;trendClear();}''')
 # Do not resume prior legacy persistence when entering this profile. Its RTC data
 # remains available for explicit export; no boot-time legacy file writes.
 start=s.index('bool persistSync(){');end=s.index(' void persistOrStop(){',start)
 s=s[:start]+'bool persistSync(){return true;} // no legacy writes in trend profile\n'+s[end:]
 edit('void restoreBatLog(){','''void restoreBatLog(){
 const auto resetTrend=esp_reset_reason();const uint32_t nowTrend=uint32_t(sleep.epoch());trendBootMs=millis();trendBootWall=nowTrend;
 if(trendStopCookie==0x54535450u&&trendStopCheck==~trendStopCookie&&resetTrend!=ESP_RST_POWERON&&!(resetTrend==ESP_RST_DEEPSLEEP&&esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT1)){trendLatch();}
 else{trendStopCookie=trendStopCheck=0;if(!battrend::recover(trendSession,sleep.restored(),sleep.sleepSequence(),nowTrend)){if(trendActive()&&resetTrend!=ESP_RST_POWERON){Serial.println("BAT TREND reset: no automatic resume; file valid prefix retained");}trendClear();}}''')
 edit('void batLogTick(uint64_t epoch){batLogTickInner(epoch);persistOrStop();}', '''void trendWorker(void*){
 const TrendWork w=trendWork;bool ok=false;
 if(w.op==TrendJob::Probe){batprobe::RawSD raw;tfResult=batprobe::probe(raw);ok=tfResult.card&&!tfResult.error;}
 else if(w.op==TrendJob::TestWrite){uint32_t crc=0;{batpersist::FileIO io;trendWork.stage=1;errno=0;ok=io.openFile(w.epoch,true,batpersist::FileKind::Test,false,w.bytes);if(ok){trendWork.stage=2;ok=battest::write(io,w.seed,crc);}if(!ok)trendWork.error=errno;const bool closed=io.closeFile();if(!closed){ok=false;trendWork.stage=5;trendWork.error=errno;}}
   if(ok){batpersist::FileIO io;trendWork.stage=3;errno=0;ok=io.openFile(w.epoch,false,batpersist::FileKind::Test,true,w.bytes);if(ok){trendWork.stage=4;ok=battest::verify(io,w.seed,crc);}if(!ok)trendWork.error=errno;if(!io.closeFile()){ok=false;trendWork.stage=5;trendWork.error=errno;}}trendWork.crc=crc;
 }else if(w.op==TrendJob::TestRead){batpersist::FileIO io;trendWork.stage=3;errno=0;ok=io.openFile(w.epoch,false,batpersist::FileKind::Test,true,w.bytes);if(ok){trendWork.stage=4;ok=battest::verify(io,w.seed,w.crc);}if(!ok)trendWork.error=errno;if(!io.closeFile()){ok=false;trendWork.stage=5;trendWork.error=errno;}}
 else if(w.op==TrendJob::Export){batpersist::FileIO io;if(io.openFile(w.epoch,false,batpersist::FileKind::Trend,true)){batpersist::Log<batpersist::FileIO> l(io);const auto st=l.scan();uint8_t p[batpersist::Slot];if(l.count()&&l.read(0,p)&&p[8]==uint8_t(batpersist::Kind::Begin)&&p[9]==24&&battrend::validMeta(p+12,w.epoch)){const unsigned cap=batpersist::get(p+24),intervalMin=batpersist::get(p+16);uint32_t prev=0;bool logical=true;Serial.printf("BATTREND_BEGIN state=%u rows=%u\\n",unsigned(st),unsigned(l.count()));
   Serial.println("epoch,elapsed_s,sequence,raw_min,raw_med,raw_max,mv_min,mv_med,mv_max,flags,raw_high_saturated,rail_suspect,charge_level,charge_known,charging,cell_mv_0_unknown,awake_s,deep_window_s,owner_mask,usb,quality,crc32");
   for(size_t i=1;i<l.count();i++){if(!l.read(i,p)){logical=false;break;}if(p[8]==uint8_t(batpersist::Kind::End))break;if(p[8]!=uint8_t(batpersist::Kind::Sample)||p[9]!=40||!battrend::validRow(p+12,w.epoch,unsigned(i),cap,prev,intervalMin)){logical=false;Serial.println("BATTREND invalid row sequence/interval; prefix only");break;}const auto*q=p+12;prev=batpersist::get(q+4);auto u=[](const uint8_t*r){return unsigned(r[0])|unsigned(r[1])<<8;};Serial.printf("%lu,%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%d,%u,%lu,%lu,%u,%u,%u,%08lx\\n",(unsigned long)batpersist::get(q),(unsigned long)batpersist::get(q+4),u(q+8),u(q+10),u(q+12),u(q+14),u(q+16),u(q+18),u(q+20),unsigned(q[22]),unsigned((q[22]&batlog::RawValid)&&u(q+12)>=4090&&u(q+12)<=4095),unsigned(bool(q[22]&batlog::RailSuspect)),int(int8_t(q[23])),unsigned(bool(q[22]&batlog::ChargeKnown)),(q[22]&batlog::ChargeKnown)?int(bool(q[22]&batlog::Charging)):-1,u(q+24),(unsigned long)batpersist::get(q+26),(unsigned long)batpersist::get(q+30),u(q+34),unsigned(q[36]),unsigned(q[37]),(unsigned long)batpersist::get(p+52));}Serial.println("BATTREND_END");if(logical&&st==batpersist::Scan::Closed&&l.count()&&l.read(l.count()-1,p)&&p[8]==uint8_t(batpersist::Kind::End)&&p[9]==8&&batpersist::get(p+12)>=w.epoch+prev)Serial.printf("BATTREND_RESULT end_epoch=%lu reason=%lu\\n",(unsigned long)batpersist::get(p+12),(unsigned long)batpersist::get(p+16));else Serial.println("BATTREND_RESULT missing or invalid End; recovered prefix only");ok=true;}else Serial.println("BAT TREND wrong Begin/epoch; no file data exported");}if(!io.closeFile())ok=false;}
 else if(w.op==TrendJob::LegacyExport){batpersist::FileIO io;if(io.openFile(w.epoch,false,batpersist::FileKind::Legacy,true)){batpersist::Log<batpersist::FileIO> l(io);auto st=l.scan();Serial.printf("BATPERSIST_BEGIN state=%u rows=%u\\n",unsigned(st),unsigned(l.count()));uint8_t p[batpersist::Slot];ok=true;for(size_t i=0;i<l.count();i++){if(!l.read(i,p)){ok=false;break;}for(unsigned char c:p)Serial.printf("%02x",unsigned(c));Serial.println();}Serial.println("BATPERSIST_END");}if(!io.closeFile())ok=false;}
 else {batpersist::FileIO io;const bool create=w.op==TrendJob::Begin;if(io.openFile(w.session.epoch,create,batpersist::FileKind::Trend)){batpersist::Log<batpersist::FileIO> l(io);const auto st=l.scan();uint8_t meta[24]{};battrend::meta(meta,w.session);
   if(create)ok=st==batpersist::Scan::Blank&&l.append(batpersist::Kind::Begin,meta,sizeof meta);
   else if(st==batpersist::Scan::Ready&&l.count()==size_t(w.session.rows)+1&&l.matchesBegin(meta,sizeof meta)){
      if(w.op==TrendJob::Row)ok=l.append(batpersist::Kind::Sample,w.data,sizeof w.data);
      else {uint8_t e[8]{};batpersist::put(e,w.epoch);batpersist::put(e+4,w.reason);ok=l.append(batpersist::Kind::End,e,sizeof e);}
   }
 }if(!io.closeFile())ok=false;}trendJob.store(ok?JOK:JFail,std::memory_order_release);vTaskDelete(nullptr);
 }
 bool trendStart(const TrendWork&w,uint32_t limit){if(trendJob.load()!=JIdle||trendHung)return false;trendWork=w;if(w.op==TrendJob::Begin){if(++nextGeneration==0)++nextGeneration;trendWork.generation=nextGeneration;beginControl.begin(nextGeneration);}trendJobAt=millis();trendJobLimit=limit;trendJob.store(JPending,std::memory_order_release);if(xTaskCreate(trendWorker,"trend-io",8192,nullptr,2,nullptr)!=pdPASS){trendJob.store(JFail);return false;}return true;}
 void trendStop(unsigned why,uint32_t epoch){
 const auto job=trendJob.load();
 if(job!=JIdle&&trendWork.op==TrendJob::Begin){beginControl.cancel(trendWork.generation,why,epoch);return;}
 if(!trendActive())return;
 if(!trendStopping){trendStopping=true;trendEndReason=why;trendEndAt=epoch;}
 if(job==JIdle){TrendWork w{};w.op=TrendJob::End;w.session=trendSession;w.epoch=trendEndAt<trendSession.last?trendSession.last:trendEndAt;w.reason=trendEndReason;if(!trendStart(w,2500)){trendLatch();}}
 }
 bool trendService(uint64_t epoch){const bool usb=sleep.usbConnected();if(!usb){tfAuthorized=false;trendSupervised=false;tfProbed=false;tfProofMatched=false;tfLinkLost=true;}const auto job=trendJob.load(std::memory_order_acquire);
 // Inspect host transitions before the pending/completed job branch, so
 // disconnect/reconnect and STOP are not lost during Begin or Row I/O.
 if(job!=JIdle&&trendWork.op==TrendJob::Begin)beginControl.observe(trendWork.generation,usb,unsigned(batlog::End::Usb),uint32_t(epoch));
 if(trendActive()&&battrend::observeUsb(trendSession,usb))trendStop(unsigned(batlog::End::Usb),uint32_t(epoch));
 if(trendHung){
   // Raw read-only probe cleanup may still own slot1 / GPIO40. Never sleep,
   // release pins from another task, or reset it while a worker is in flight.
   if(trendWork.op==TrendJob::Probe&&job==JPending)return true;
   if(trendStopCookie==0x54535450u||!sleep.usbConnected())sleep.tryTerminalSleep(false);
   return true;
 }
 if(job==JPending){if(uint32_t(millis()-trendJobAt)>=trendJobLimit){Serial.println("BAT TF/TREND task timeout; no further card I/O; manual recovery needed");if(trendWork.op==TrendJob::Probe){trendHung=true;Serial.println("BAT TF probe timeout: worker owns cleanup; do not retry or unplug; manual reset only if it cannot return");}else if(trendActive()||!sleep.usbConnected()||(trendWork.op==TrendJob::Begin&&beginControl.cancelled)){trendLatch();sleep.tryTerminalSleep(false);}else trendHung=true;}return true;}
 if(job==JOK||job==JFail){const auto op=trendWork.op;const bool ok=job==JOK;trendJob.store(JIdle);
   if(op==TrendJob::Probe){tfProbed=ok&&usb&&!tfLinkLost;Serial.printf("BAT TF physical=%d type=%s bytes=%llu fs=%s fs_total=%llu (0=unknown) free=unknown mounted=0 stage=%u error=%d release_error=%d ms=%u pins=4/3/5 width=1 power40=%s fat_lifecycle_safe=%d\\n",tfResult.card,tfResult.cardType,(unsigned long long)tfResult.bytes,tfResult.fs.type,(unsigned long long)tfResult.fs.total,tfResult.stage,tfResult.error,tfResult.releaseError,tfResult.ms,WATCHY_BAT_SD_ENABLE40_LOW?"probe-low-then-input":"untouched",batpersist::FileIO::tfLifecycleSafe());if(tfResult.releaseError){trendHung=true;Serial.println("BAT TF cleanup failed/partial init quarantined; manual reset before retry");}}
   else if(op==TrendJob::TestWrite||op==TrendJob::TestRead){if(op==TrendJob::TestRead){trendSupervised=false;tfProofMatched=ok&&usb&&!tfLinkLost&&tfProbed&&WATCHY_BAT_TREND_PROOF_EPOCH&&trendWork.epoch==uint32_t(WATCHY_BAT_TREND_PROOF_EPOCH)&&trendWork.seed==uint32_t(WATCHY_BAT_TREND_PROOF_SEED)&&trendWork.crc==uint32_t(WATCHY_BAT_TREND_PROOF_CRC);}Serial.printf("BAT TF TEST ok=%d epoch=%lu seed=%lu crc=%lu stage=%lu errno=%lu reset=%u wake=%u; no existing files modified\\n",ok,(unsigned long)trendWork.epoch,(unsigned long)trendWork.seed,(unsigned long)trendWork.crc,(unsigned long)trendWork.stage,(unsigned long)trendWork.error,unsigned(esp_reset_reason()),unsigned(esp_sleep_get_wakeup_cause()));}
   else if(op==TrendJob::Begin){
     const auto ctl=beginControl;beginControl={};
     if(ok){trendSession=trendWork.session;trendSession.offline=ctl.offline;trendSession.checksum=battrend::seal(trendSession);trendBootMs=millis();trendBootWall=uint32_t(epoch);
       if(ctl.cancelled&&ctl.generation==trendWork.generation){trendStop(ctl.reason,ctl.epoch);return true;}
       Serial.println("BAT TREND ARMED: physically unplug ALL charging leads; supervised 15min max");
     }else Serial.println("BAT TREND begin failed, not armed; valid prefix may remain");
   }
   else if(op==TrendJob::Row){if(ok&&trendActive()){trendSession.rows++;trendSession.last=trendWork.epoch;trendSession.checksum=battrend::seal(trendSession);}else {Serial.println("BAT TREND write failed; valid prefix retained");trendLatch();sleep.tryTerminalSleep(false);return true;}}
   else if(op==TrendJob::Export||op==TrendJob::LegacyExport){if(!ok)Serial.println("BAT EXPORT failed or close failed; no repair attempted");}
   else if(op==TrendJob::End){Serial.printf("BAT TREND ended reason=%u persisted=%d\\n",trendEndReason,ok);trendClear();if(!ok){trendLatch();sleep.tryTerminalSleep(false);return true;}}
 }
 if(!trendActive())return false;
 const uint32_t now=uint32_t(epoch);
 if(trendStopping){trendStop(trendEndReason,now);return true;}
 if(!batteryLogLoadOK()){trendStop(unsigned(batlog::End::Load),now);return true;}
 if(!battery::validEpoch(epoch)||!battrend::clockOK(now,trendBootWall,trendElapsed())||now<trendSession.last){trendStop(unsigned(batlog::End::Time),now);return true;}
 if(battrend::expired(trendSession,now,trendElapsed())){trendStop(unsigned(batlog::End::Limit),now);return true;}
 if(!sleep.batteryUsbClear()||!batteryIdle()||!battrend::due(trendSession,now))return false;
 batlog::Sample obs{};if(!batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&batteryLogLoadOK()&&batteryIdle();},obs,true)){trendStop(unsigned(batlog::End::ReadAbort),now);return true;}
 const auto l=powerLedger.status(millis());const auto sec=[](uint64_t ms){return uint32_t(ms/1000>UINT32_MAX?UINT32_MAX:ms/1000);};TrendWork w{};w.op=TrendJob::Row;w.session=trendSession;w.epoch=now;battrend::row(w.data,trendSession,now,obs,sec(l.awake),sec(l.deepWindow),powerMask(),false);
 if(obs.flags&batlog::Charging){trendStopping=true;trendEndReason=unsigned(batlog::End::Charge);trendEndAt=now;}
 if(!trendStart(w,2500)){trendLatch();sleep.tryTerminalSleep(false);}return true;
 }
 void batLogTick(uint64_t epoch){if(trendActive()||trendJob.load()!=JIdle||trendHung)return;batLogTickInner(epoch);persistOrStop();}''')
 edit(' if(!strncmp(b,"BAT LOG PERSIST",15)', ''' if(trendHung){if(!strcmp(b,"BAT TF STATUS")||!strcmp(b,"BAT TREND STATUS")){const auto js=trendJob.load();if(trendWork.op==TrendJob::Probe&&js!=JPending)Serial.printf("BAT TF blocked: probe worker returned; cleanup=%d; manual reset before retry\\n",tfResult.releaseError);else Serial.println("BAT TF/TREND blocked: I/O deadline exceeded, no further I/O; manual recovery");}return;}
 if(!strncmp(b,"BAT TF",6)||!strncmp(b,"BAT TREND",9)){
   if(!sleep.usbConnected()){Serial.println("BAT TF/TREND local USB only");return;}
   if(!strcmp(b,"BAT TF INFO")||!strcmp(b,"BAT TF STATUS")){if(trendJob.load()==JPending){Serial.println("BAT TF busy; physical result pending");return;}Serial.printf("BAT TF pins=4/3/5 width=1 GPIO40=%s raw_probe_mount=none job=%u physical_known=%d bytes=%llu fs=%s free=unknown write_gate=%d fat_lifecycle_safe=%d\\n",WATCHY_BAT_SD_ENABLE40_LOW?"probe-low-then-input":"untouched",unsigned(trendJob.load()),tfProbed,(unsigned long long)tfResult.bytes,tfResult.fs.type,WATCHY_BAT_TF_TEST_ALLOWED,batpersist::FileIO::tfLifecycleSafe());return;}
   if(!strcmp(b,"BAT TREND STATUS")){Serial.printf("BAT TREND active=%d rows=%lu interval=%lu max_s=900 gate=%d\\n",trendActive(),(unsigned long)trendSession.rows,(unsigned long)trendSession.minutes,WATCHY_BAT_TREND_VERIFIED);return;}
   if(!strcmp(b,"BAT TREND STOP")){trendStop(unsigned(batlog::End::User),uint32_t(sleep.epoch()));return;}
   if(trendJob.load()!=JIdle||trendActive()||batteryLog.active()){Serial.println("BAT TF/TREND busy; STOP first");return;}
   if(!boardOK()||!batteryIdle()||nav.state().page!=mite::Page::Home||!sleep.enabled()){Serial.println("BAT TF/TREND healthy idle Home required");return;}
   if(!strcmp(b,"BAT TF PROBE")){tfLinkLost=false;tfProbed=tfAuthorized=tfProofMatched=trendSupervised=false;TrendWork w{};w.op=TrendJob::Probe;trendStart(w,12000);return;}
   if(!strcmp(b,"BAT TF UNMOUNT")){tfAuthorized=tfProbed=tfProofMatched=trendSupervised=false;tfLinkLost=true;Serial.println("BAT TF no persistent mount; probe/test jobs release own host");return;}
   if(!strcmp(b,"BAT TF TEST AUTHORIZE")){tfAuthorized=batpersist::FileIO::tfLifecycleSafe()&&WATCHY_BAT_TF_TEST_ALLOWED==1&&tfProbed&&tfResult.bytes>=batpersist::Bytes*2;tfAuthAt=millis();Serial.printf("BAT TF write authorization=%d one-shot new file only\\n",tfAuthorized);return;}
   if(!strcmp(b,"BAT TF TEST START")){if(!tfAuthorized||!tfProbed||uint32_t(millis()-tfAuthAt)>=60000||!battery::validEpoch(sleep.epoch())){Serial.println("BAT TF TEST locked: explicit AUTHORIZE and verified test build/probe required");return;}tfAuthorized=tfProofMatched=trendSupervised=false;TrendWork w{};w.op=TrendJob::TestWrite;w.epoch=uint32_t(sleep.epoch());w.seed=esp_random();w.bytes=tfResult.bytes;trendStart(w,30000);return;}
   if(!strncmp(b,"BAT TF TEST CHECK ",18)){unsigned long e=0,seed=0,crc=0;char tail; if(!batpersist::FileIO::tfLifecycleSafe()||!tfProbed||WATCHY_BAT_TF_TEST_ALLOWED!=1||sscanf(b+18,"%lu %lu %lu %c",&e,&seed,&crc,&tail)!=3||!battery::validEpoch(e)){Serial.println("BAT TF CHECK requires fresh probe and exact prior epoch seed crc");return;}TrendWork w{};w.op=TrendJob::TestRead;w.epoch=e;w.seed=seed;w.crc=crc;w.bytes=tfResult.bytes;trendStart(w,30000);return;}
   if(!strcmp(b,"BAT TREND SUPERVISE")){trendSupervised=batpersist::FileIO::tfLifecycleSafe()&&WATCHY_BAT_TREND_VERIFIED==1&&WATCHY_BAT_TF_VERIFIED==1&&tfProbed&&tfProofMatched&&tfResult.bytes==uint64_t(WATCHY_BAT_TF_BYTES);trendAuthAt=millis();Serial.printf("BAT TREND supervised authorization=%d one-shot\\n",trendSupervised);return;}
   if(!strncmp(b,"BAT TREND ARM",13)){unsigned m=5;char tail;if(b[13]&&sscanf(b+13,"%u %c",&m,&tail)!=1)m=0;
     if(!trendSupervised||uint32_t(millis()-trendAuthAt)>=60000||!tfProofMatched||WATCHY_BAT_TREND_VERIFIED!=1||WATCHY_BAT_TF_VERIFIED!=1||!battrend::interval(m)||!batteryLogLoadOK()||batteryLog.journal().magic==batlog::Magic||!battery::validEpoch(sleep.epoch())){Serial.println("BAT TREND LOCKED: verified TF write/read/deep/restart proof, supervised normal charged cell, clear old RTC log, Home/sleep ON, no extra loads required");return;}
     trendSupervised=tfProofMatched=tfProbed=tfAuthorized=false;TrendWork w{};w.op=TrendJob::Begin;w.session.epoch=w.session.last=uint32_t(sleep.epoch());w.session.minutes=m;w.session.nonce=esp_random();w.session.nonce2=esp_random();w.session.checksum=battrend::seal(w.session);trendStart(w,30000);return;}
   if(!strncmp(b,"BAT TREND EXPORT ",17)){unsigned long e=0;char tail;if(sscanf(b+17,"%lu %c",&e,&tail)!=1||!battery::validEpoch(e)||WATCHY_BAT_TF_VERIFIED!=1){Serial.println("BAT TREND EXPORT requires verified TF and exact epoch");return;}TrendWork w{};w.op=TrendJob::Export;w.epoch=e;trendStart(w,12000);return;}
   Serial.println("BAT TF INFO/PROBE/STATUS/TEST AUTHORIZE/TEST START/TEST CHECK epoch seed crc/UNMOUNT; BAT TREND STATUS/SUPERVISE/ARM [1|5|10|15]/STOP/EXPORT epoch");return;
 }
 if(trendActive()||trendJob.load()!=JIdle)return;
 if(!strncmp(b,"BAT LOG PERSIST EXPORT ",23)){unsigned long e=0;char tail;if(!sleep.usbConnected()||!boardOK()||!batteryIdle()||nav.state().page!=mite::Page::Home||!sleep.enabled()||batteryLog.active()||WATCHY_BAT_TF_VERIFIED!=1||sscanf(b+23,"%lu %c",&e,&tail)!=1||!battery::validEpoch(e)){Serial.println("BAT PERSIST EXPORT requires local USB, verified TF and exact epoch");return;}TrendWork w{};w.op=TrendJob::LegacyExport;w.epoch=e;trendStart(w,12000);return;}
 if(!strncmp(b,"BAT LOG PERSIST ARM",19)){Serial.println("Use BAT TREND; legacy persistence ARM disabled in trend profile");return;}
 if(!strncmp(b,"BAT LOG PERSIST",15)''')
 edit('if(mask&&batteryLog.active())','if(mask&&(trendActive()||(trendJob.load()!=JIdle&&trendWork.op==TrendJob::Begin))){trendStop(unsigned(batlog::End::User),uint32_t(sleep.epoch()));return;}\\n  if((trendJob.load()!=JIdle||trendHung)&&trendWork.op!=TrendJob::Probe)return;\\n  if(mask&&batteryLog.active())'.replace('\\n','\n'))
 edit('void powerBeforeSleep(uint32_t seq){','void powerBeforeSleep(uint32_t seq){\\n if(trendActive()){trendSession.budget+=trendElapsed();trendBootMs=millis();trendBootWall=uint32_t(sleep.epoch());trendSession.wakeWall=trendBootWall;trendSession.seq=seq;trendSession.checksum=battrend::seal(trendSession);}'.replace('\\n','\n'))
 edit('    wasBusy=panel.busy();','    wasBusy=panel.busy();\\n    if(trendService(epoch))return;'.replace('\\n','\n'))
 path.write_text(s)


