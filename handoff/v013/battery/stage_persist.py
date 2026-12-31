"""Opt-in file-backed extension of supervised RTC logger. No ordinary build changes."""
def patch_entry(path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('persistent logger entry drift: '+a[:100])
  s=s.replace(a,b)
 edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "battery_file.hpp"\n#include <esp_random.h>')
 edit('batlog::Recorder batteryLog(rtcBatLog);','''batlog::Recorder batteryLog(rtcBatLog);
 RTC_NOINIT_ATTR uint32_t batFileEpoch,batFileCheck,batFileNonce,batFileNonce2;
 uint32_t persistedCount=UINT32_MAX;bool persistedClosed=false;''')
 edit('void restoreBatLog(){','''bool persistentRequested(){return batFileEpoch&&batFileCheck==~(batFileEpoch^batFileNonce^batFileNonce2)&&batteryLog.journal().magic==batlog::Magic&&batteryLog.journal().armedEpoch==batFileEpoch;}
 bool persistSync(){
   if(!persistentRequested())return true;
   const auto& j=batteryLog.journal();const bool ended=j.state==batlog::State::Stopped;
   if(persistedCount==j.count&&persistedClosed==ended)return true;
   batpersist::FileIO io;if(!io.openFile(batFileEpoch,false))return false;
   batpersist::Log<batpersist::FileIO> log(io);const auto scan=log.scan();
   uint8_t meta[16]{};batpersist::put(meta,batFileEpoch);batpersist::put(meta+4,j.minutes);batpersist::put(meta+8,batFileNonce);batpersist::put(meta+12,batFileNonce2);
   if(!log.matchesBegin(meta,sizeof meta))return false;
   if(scan==batpersist::Scan::Closed){if(!ended||log.count()!=size_t(j.count)+2)return false;}
   else if(scan!=batpersist::Scan::Ready||log.count()<1||log.count()>size_t(j.count)+1)return false;
   const size_t prior=log.count()-1-(scan==batpersist::Scan::Closed?1:0);
   uint8_t record[batpersist::Slot];for(size_t i=0;i<prior;i++)if(!log.read(i+1,record)||record[8]!=uint8_t(batpersist::Kind::Sample)||record[9]!=sizeof(j.rows[i])||memcmp(record+12,&j.rows[i],sizeof(j.rows[i])))return false;
   if(scan==batpersist::Scan::Closed){if(!log.read(log.count()-1,record)||record[9]!=8||batpersist::get(record+12)!=j.endEpoch||batpersist::get(record+16)!=unsigned(j.why))return false;persistedCount=j.count;persistedClosed=true;return true;}
   static_assert(sizeof(batlog::Row)<=batpersist::Payload,"record row too large");
   for(size_t i=log.count()-1;i<j.count;i++)if(!log.append(batpersist::Kind::Sample,&j.rows[i],sizeof(j.rows[i])))return false;
   if(ended){uint8_t end[8]{};batpersist::put(end,j.endEpoch);batpersist::put(end+4,unsigned(j.why));if(!log.append(batpersist::Kind::End,end,sizeof end))return false;}
   persistedCount=j.count;persistedClosed=ended;return true;
 }
 void persistOrStop(){if(!persistSync()){batteryLog.stop(batlog::End::ReadAbort,sleep.epoch());batFileEpoch=batFileCheck=0;Serial.println("BAT PERSIST failed; stopped; valid prefix may remain in file");}}
 void restoreBatLog(){''')
 edit(' batteryLog.restore(sleep.restored(),warm,sleep.sleepSequence(),sleep.epoch());',''' batteryLog.restore(sleep.restored(),warm,sleep.sleepSequence(),sleep.epoch());
 if(!persistentRequested())batFileEpoch=batFileCheck=0;else persistOrStop();''')
 edit('void batLogTick(uint64_t epoch){','void batLogTickInner(uint64_t epoch){')
 edit('void commandLine(const char* b){','''void batLogTick(uint64_t epoch){batLogTickInner(epoch);persistOrStop();}
 void commandLine(const char* b){
 if(!strncmp(b,"BAT LOG PERSIST",15)&&(b[15]==0||b[15]==' ')){
   if(!sleep.usbConnected()){Serial.println("BAT PERSIST local USB only");return;}
   if(!strcmp(b,"BAT LOG PERSIST STATUS")){Serial.printf("BAT PERSIST verified_partition=%d active=%d epoch=%lu full_run=LOCKED\\n",batpersist::FileIO::verified(),persistentRequested(),(unsigned long)batFileEpoch);return;}
   if(!strncmp(b,"BAT LOG PERSIST EXPORT ",23)){
     if(batteryLog.active()){Serial.println("BAT PERSIST STOP first");return;}
     char*end=nullptr;unsigned long epoch=strtoul(b+23,&end,10);if(!end||*end||epoch<1700000000u||epoch>UINT32_MAX){Serial.println("BAT PERSIST invalid epoch");return;}
     batpersist::FileIO io;if(!io.openFile(uint32_t(epoch),false,batpersist::FileKind::Legacy,true)){Serial.println("BAT PERSIST unavailable");return;}
     batpersist::Log<batpersist::FileIO> log(io);auto status=log.scan();Serial.printf("BATPERSIST_BEGIN state=%u rows=%u\\n",unsigned(status),unsigned(log.count()));
     uint8_t p[batpersist::Slot];for(size_t i=0;i<log.count();i++){if(!log.read(i,p))break;for(unsigned char c:p)Serial.printf("%02x",unsigned(c));Serial.println();}Serial.println("BATPERSIST_END");return;
   }
   if(!strcmp(b,"BAT LOG PERSIST ARM 1")||!strcmp(b,"BAT LOG PERSIST ARM 5")||!strcmp(b,"BAT LOG PERSIST ARM 15")){
     const unsigned m=!strcmp(b,"BAT LOG PERSIST ARM 1")?1:!strcmp(b,"BAT LOG PERSIST ARM 5")?5:15;
     const auto epoch=sleep.epoch();
     if(!batpersist::FileIO::verified()||!boardOK()||!batteryIdle()||!batteryLogLoadOK()||!batteryLog.arm(m,epoch,batlog::Profile::Natural)){Serial.println("BAT PERSIST rejected: verified existing FAT required; no format, healthy Home and cleared prior RTC log");return;}
     batpersist::FileIO io;bool ok=io.openFile(uint32_t(epoch),true);batpersist::Log<batpersist::FileIO> log(io);
     uint32_t nonce=esp_random(),nonce2=esp_random();uint8_t meta[16]{};batpersist::put(meta,uint32_t(epoch));batpersist::put(meta+4,m);batpersist::put(meta+8,nonce);batpersist::put(meta+12,nonce2);
     if(!ok||log.scan()!=batpersist::Scan::Blank||!log.append(batpersist::Kind::Begin,meta,sizeof meta)){batteryLog.stop(batlog::End::ReadAbort,epoch);Serial.println("BAT PERSIST failed, no test started; previous files untouched");return;}
     batFileEpoch=uint32_t(epoch);batFileNonce=nonce;batFileNonce2=nonce2;batFileCheck=~(batFileEpoch^nonce^nonce2);persistedCount=0;persistedClosed=false;Serial.println("BAT PERSIST ARM OK: short natural profile only, unplug all cables; full discharge LOCKED");return;
   }
   Serial.println("BAT PERSIST full-run locked pending measured calibration/cutoff and storage verification");return;
 }
''')
 edit('batteryLog.stop(batlog::End::User,sleep.epoch());batLogStatus();return;','batteryLog.stop(batlog::End::User,sleep.epoch());persistOrStop();batLogStatus();return;')
 edit('if(!batteryLog.active())batteryLog.clear();','if(!batteryLog.active()){batFileEpoch=batFileCheck=0;batteryLog.clear();}')
 edit('if(mask&&batteryLog.active())batteryLog.stop(batlog::End::User,sleep.epoch());','if(mask&&batteryLog.active()){batteryLog.stop(batlog::End::User,sleep.epoch());persistOrStop();}')
 path.write_text(s)


