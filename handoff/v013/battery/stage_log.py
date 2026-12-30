"""Optional RTC logger, composed after real owner/power overlays. No new wake/TF writes."""
def patch_entry(path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('battery log entry drift: '+a[:100])
  s=s.replace(a,b)
 edit('power::Ledger powerLedger;','power::Ledger powerLedger;\nRTC_NOINIT_ATTR batlog::Journal rtcBatLog;\nbatlog::Recorder batteryLog(rtcBatLog);')
 edit('void powerBeforeSleep(uint32_t seq){','void powerBeforeSleep(uint32_t seq){\n batteryLog.checkpoint(seq);')
 edit('void restorePower(){','''void restoreBatLog(){
 const auto reset=esp_reset_reason();
 const bool warm=(reset==ESP_RST_SW||reset==ESP_RST_INT_WDT||reset==ESP_RST_TASK_WDT||reset==ESP_RST_WDT)&&sleep.timeValid();
 batteryLog.restore(sleep.restored(),warm,sleep.sleepSequence(),sleep.epoch());
}
void restorePower(){''')
 edit('  lab::restorePower();','  lab::restorePower();\n  lab::restoreBatLog();')
 edit('void commandLine(const char* b){','''bool batteryLogLoadOK(){
 // Screen refresh is normal workload; no extra refresh or deliberate load.
 constexpr uint16_t owners=power::BleOwner|power::BleReady|power::WifiOwner|power::StepActive|power::PpgActive|power::SensorOwner|power::Weather|power::Maintenance;
 if(!enabled||renderFault||panel.fault()||patternMode||nav.state().page!=mite::Page::Home||!sleep.enabled()||!sleep.timeValid()||!batteryRuntime.active()||(powerMask()&owners))return false;
#ifdef WATCHY_STEPS_RUNTIME
 if(stepSchedule.enabled())return false;
#endif
#ifdef WATCHY_HEALTH_RUNTIME
 if(ppgSchedule.interval())return false;
#endif
 return true;
}
void batLogStatus(){
 const auto& j=batteryLog.journal();
 Serial.printf("BAT LOG state=%u rows=%u cap=%u interval_min=%u profile=%s max_minutes=%u reason=%s rtc_only=1 physical_charge_unknown=%d\\n",unsigned(j.magic==batlog::Magic?j.state:batlog::State::Empty),unsigned(j.count),batlog::Capacity,unsigned(j.minutes),j.profile==batlog::Profile::Awake?"idle-awake":"ordinary-sleep",batteryLog.limitMinutes(),batlog::reason(j.why),WATCHY_BAT_CHARGE_ACTIVE<0);
}
void batLogExport(){
 if(batteryLog.active()){Serial.println("BAT LOG EXPORT rejected: STOP first");return;}
 const auto&j=batteryLog.journal();
 if(j.magic!=batlog::Magic){Serial.println("BAT LOG EXPORT empty");return;}
 Serial.println("BATLOG_CSV_BEGIN");
 Serial.println("epoch,adc_mv_min,adc_mv_median,adc_mv_max,raw12_min,raw12_median,raw12_max,mv_valid,raw_valid,rail_suspect,charge_level,charge_known,charging,usb_blocked,calibrated_cell_mv,awake_s,deep_window_s,owner_mask,profile,interval_min");
 for(unsigned i=0;i<j.count;i++){const auto&r=j.rows[i];const auto&s=r.sample;const uint8_t f=s.flags;
   Serial.printf("%lu,%u,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%u,%lu,%lu,%u,%s,%u\\n",(unsigned long)r.epoch,unsigned(s.mvMin),unsigned(s.mvMedian),unsigned(s.mvMax),unsigned(s.rawMin),unsigned(s.rawMedian),unsigned(s.rawMax),bool(f&batlog::MvValid),bool(f&batlog::RawValid),bool(f&batlog::RailSuspect),int(s.charge),bool(f&batlog::ChargeKnown),bool(f&batlog::Charging),bool(f&batlog::UsbBlocked),unsigned(s.cellMv),(unsigned long)r.awakeSec,(unsigned long)r.deepSec,unsigned(r.ownerMask),j.profile==batlog::Profile::Awake?"idle-awake":"ordinary-sleep",unsigned(j.minutes));
 }
 Serial.println("BATLOG_CSV_END");batLogStatus();
}
void batLogTick(uint64_t epoch){
 if(!batteryLog.active())return;
 if(!batteryLog.due(epoch,sleep.batteryUsbClear(),batteryLogLoadOK(),batteryIdle(),millis()))return;
 batlog::Sample sample{};
 if(!batteryRuntime.logRead([]{return sleep.batteryUsbClear()&&batteryLogLoadOK()&&batteryIdle();},sample)||!sleep.batteryUsbClear()||!batteryLogLoadOK()){
  batteryLog.stop(batlog::End::ReadAbort,epoch);return;
 }
 const auto t=powerLedger.status(millis());
 const auto sec=[](uint64_t ms)->uint32_t{return ms/1000>UINT32_MAX?UINT32_MAX:uint32_t(ms/1000);};
 batteryLog.append({uint32_t(epoch),sec(t.awake),sec(t.deepWindow),sample,powerMask(),0},millis());
}
void commandLine(const char* b){
 if(!strncmp(b,"BAT LOG",7)&&(b[7]==0||b[7]==' ')){
  if(!sleep.usbConnected()){Serial.println("BAT LOG rejected: local USB required");return;}
  if(!strcmp(b,"BAT LOG STATUS")){batLogStatus();return;}
  if(!strcmp(b,"BAT LOG STOP")){batteryLog.stop(batlog::End::User,sleep.epoch());batLogStatus();return;}
  if(!strcmp(b,"BAT LOG EXPORT")){batLogExport();return;}
  if(!strcmp(b,"BAT LOG CLEAR")){if(!batteryLog.active())batteryLog.clear();else Serial.println("BAT LOG CLEAR rejected: STOP first");batLogStatus();return;}
  if(!strcmp(b,"BAT LOG ARM 1")||!strcmp(b,"BAT LOG ARM 5")||!strcmp(b,"BAT LOG ARM 15")||!strcmp(b,"BAT LOG ARM AWAKE 1")||!strcmp(b,"BAT LOG ARM AWAKE 5")){
   const bool awake=!strncmp(b,"BAT LOG ARM AWAKE ",18);
   const uint8_t mins=(!strcmp(b,"BAT LOG ARM 1")||!strcmp(b,"BAT LOG ARM AWAKE 1"))?1:(!strcmp(b,"BAT LOG ARM 5")||!strcmp(b,"BAT LOG ARM AWAKE 5"))?5:15;
   if(!boardOK()||!batteryIdle()||!batteryLogLoadOK()||!batteryLog.arm(mins,sleep.epoch(),awake?batlog::Profile::Awake:batlog::Profile::Natural))Serial.println("BAT LOG ARM rejected: healthy Home, sleep ON, all radio/sensor schedules OFF, valid time; export and CLEAR older log");
   else {Serial.println(awake?"BAT LOG ARMED: SUPERVISED idle-awake <=15min; automatic normal sleep on end; no artificial load":"BAT LOG ARMED: ordinary sleep <=120min or 48 rows");Serial.println("Unplug ALL cables; stop/export well before power-off; RTC only, lost on power-off");}
   return;
  }
  Serial.println("BAT LOG commands: ARM 1/5/15 or ARM AWAKE 1/5, STATUS, STOP, EXPORT, CLEAR");return;
 }
''')
 # Need run even if screen disabled or faults so a changed load is noticed.
 edit('  state.nowEpochSeconds=epoch;','  state.nowEpochSeconds=epoch;\n  batLogTick(epoch);')
 edit('void action(uint8_t mask){', 'void action(uint8_t mask){\n  if(mask&&batteryLog.active())batteryLog.stop(batlog::End::User,sleep.epoch());')
 edit('const bool idle=nav.state().page==mite::Page::Home', 'const bool idle=!batteryLog.preventSleep()&&nav.state().page==mite::Page::Home')
 path.write_text(s)
