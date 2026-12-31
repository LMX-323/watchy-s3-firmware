"""Passive power-state diagnostics and calibration review, after all feature overlays.
No new GPIO, tasks, timers, wake, radio ownership or persistent flash storage.
"""
from pathlib import Path

def patch_entry(path:Path):
    s=path.read_text()
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('power entry drift: '+a[:100])
        s=s.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "power_ledger.hpp"')
    edit('RTC_NOINIT_ATTR battery::Journal rtcBattery;','RTC_NOINIT_ATTR battery::Journal rtcBattery;\nRTC_NOINIT_ATTR power::Journal rtcPowerLedger;\npower::Ledger powerLedger;')
    edit('void status(){','''uint16_t powerMask(){
 uint16_t m=0;
 if(sleep.usbConnected())m|=power::Usb;
 if(panel.busy())m|=power::Panel;
 if(holdActive())m|=power::Maintenance;
#ifdef WATCHY_BLE_RUNTIME
 if(bleOwner.awakeRequired())m|=power::BleOwner;
 if(state.bleConnected)m|=power::BleReady;
#endif
#ifdef WATCHY_WIFI_RUNTIME
 if(wifiOwner.awakeRequired())m|=power::WifiOwner;
#endif
#ifdef WATCHY_STEPS_RUNTIME
 if(stepRuntime.running())m|=power::StepActive;
 if(stepRuntime.awakeRequired())m|=power::SensorOwner;
#endif
#ifdef WATCHY_HEALTH_RUNTIME
 if(healthRuntime.active())m|=power::PpgActive;
 if(healthRuntime.awakeRequired())m|=power::SensorOwner;
#endif
#ifdef WATCHY_WEATHER_RUNTIME
 if(weatherBusy())m|=power::Weather;
#endif
 return m;
}
void powerObserve(){powerLedger.observe(millis(),powerMask());}
void restorePower(){
 powerLedger.begin(millis(),powerMask(),rtcPowerLedger,sleep.restored(),sleep.sleepSequence(),sleep.restoredSleepWindowMs());
 rtcPowerLedger.magic=0; // only the next confirmed deep-entry sequence can retain the record
}
void powerBeforeSleep(uint32_t seq){
 // Bounded RAM/RTC bookkeeping only; no I/O, no serial, no power operation.
 const auto j=powerLedger.checkpoint(millis(),seq);rtcPowerLedger.magic=0;
 rtcPowerLedger.totals=j.totals;rtcPowerLedger.sequence=j.sequence;rtcPowerLedger.checksum=j.checksum;rtcPowerLedger.complement=j.complement;rtcPowerLedger.magic=j.magic;
}
void powerStatus(){
 powerObserve();const auto t=powerLedger.status(millis());
 Serial.printf("POWER awake_window_ms=%llu deep_window_ms=%llu verified_deep_wakes=%lu awake_unclassified_ms=%llu usb_host_ms=%llu panel_busy_ms=%llu ble_owner_ms=%llu ble_ready_ms=%llu wifi_owner_ms=%llu step_running_ms=%llu ppg_running_ms=%llu sensor_owner_ms=%llu weather_worker_ms=%llu maintenance_ms=%llu mask=0x%03x current_measurement_available=0 categories_overlap=1\\n",
   (unsigned long long)t.awake,(unsigned long long)t.deepWindow,(unsigned long)t.deepWakes,(unsigned long long)t.idle,
   (unsigned long long)t.byFlag[0],(unsigned long long)t.byFlag[1],(unsigned long long)t.byFlag[2],(unsigned long long)t.byFlag[3],(unsigned long long)t.byFlag[4],(unsigned long long)t.byFlag[5],(unsigned long long)t.byFlag[6],(unsigned long long)t.byFlag[7],(unsigned long long)t.byFlag[8],(unsigned long long)t.byFlag[9],unsigned(powerMask()));
}
void status(){''')
    edit('  sleep.status();','  sleep.status();\n  if(sleep.usbConnected())powerStatus();')
    edit('void commandLine(const char* b){','''void commandLine(const char* b){
  if(!strcmp(b,"PWR STATUS")){powerStatus();return;}
  if(!strcmp(b,"PWR RESET")){powerLedger.reset(millis(),powerMask());rtcPowerLedger.magic=0;powerStatus();return;}
  if(!strcmp(b,"BAT CAL INFO")){battery::Runtime::calInfo();return;}
  if(!strncmp(b,"BAT CAL CHECK ",14)){
    if(!battery::Runtime::calCheck(b+14))Serial.println("BAT CAL CHECK rejected: ADC_LOW CELL_LOW ADC_HIGH CELL_HIGH ADC_CHECK CELL_CHECK CHARGE_LEVEL(-1/0/1)");
    return;
  }''')
    edit('void tick(){','void tick(){\n  powerObserve();')
    # Compose after BLE idle-poll and display transport optimization overlays.
    # Observe before their actual common idle delay; never add a delay ourselves.
    for tail in ('  if(!sleep.keysAwaiting()&&bleOwner.idlePoll()','  delay(panel.fastProfile()&&panel.streaming()','  delay(5); // while awake; actual timer/EXT1 wakes are handled by SleepRuntime'):
        if tail in s:
            edit(tail,'  powerObserve();\n'+tail)
            break
    else:raise SystemExit('power entry drift: existing loop idle delay')
    edit('sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch);','sleep.trySleep(panel.readyForSleep(),idle,displayedEpoch,powerBeforeSleep);')
    edit('  lab::sleep.begin();','  lab::sleep.begin();\n  lab::restorePower();')
    path.write_text(s)
