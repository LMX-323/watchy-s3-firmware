#include "battery_observation.hpp"
#include "settings_list.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace lab::battery;
using namespace watchy::faultui;
int main(){
 Calibration c{}; Quality q{};q.low=q.median=q.high=3134;q.good=false;
 auto o=interpret(q,c,1,false);assert(!o.known&&o.bars==0&&o.reason==Battery::AdcOverRange);
 assert(!strcmp(batteryStatus(o.reason,o.known,o.bars),"ADC 超范围"));assert(!strcmp(batteryHint(o.reason,o.known,o.bars),"检查校准"));
 o=interpret(q,c,1,true);assert(!o.known&&o.reason==Battery::UsbGuard);
 q.low=100;q.median=200;q.high=300;q.good=false;o=interpret(q,c,0,false);assert(!o.known&&o.reason==Battery::AdcUnderRange);
 q.low=2300;q.high=2400;q.median=2350;o=interpret(q,c,0,false);assert(!o.known&&o.reason==Battery::AdcSpread);
 q.low=q.high=q.median=2500;q.good=true;o=interpret(q,c,0,false);assert(o.known&&o.reason==Battery::Estimated);
 q.low=q.high=q.median=2400;o=interpret(q,c,0,false);assert(o.known&&o.bars==0&&o.reason==Battery::Estimated);assert(!strcmp(batteryStatus(o.reason,o.known,o.bars),"估算较低"));
 c.adcLow=2000;c.adcHigh=3000;c.cellLow=3200;c.cellHigh=4450;c.chargeActive=0;
 assert(c.valid());q.low=q.median=q.high=2000;o=interpret(q,c,1,false);assert(o.known&&o.bars==0&&o.reason==Battery::Calibrated);
 assert(!strcmp(batteryHint(o.reason,o.known,o.bars),"建议充电"));
 auto j=record(c,true,MinEpoch,o);auto cache=cached(j,c,true,MinEpoch+20,false);assert(cache.known&&cache.reason==Battery::Cached);
 assert(!cached(j,c,true,MinEpoch+61,false).known);assert(cached(j,c,true,MinEpoch+20,true).reason==Battery::UsbGuard);
 o=interpret(q,c,0,false);assert(!o.known&&o.charging&&o.reason==Battery::Charging);
 o=interpret(q,c,-1,false);assert(!o.known&&o.reason==Battery::ChargeUnstable);
 q.median=q.low=q.high=1900;o=interpret(q,c,1,false);assert(!o.known&&o.reason==Battery::CalibrationRange);
 c.adcHigh=0;o=interpret(q,c,1,false);assert(!o.known&&o.reason==Battery::CalibrationIncomplete);
 assert(!strcmp(healthStatus(Health::Timeout),"测量超时"));assert(!strcmp(healthStatus(Health::SafetyStop),"安全停止"));assert(!strcmp(healthStatus(Health::Shutdown),"停止未确认"));
 assert(!strcmp(storageHint(Storage::Unknown,false),"未启用检测"));assert(!strcmp(storageHint(Storage::Absent,true),"请检查TF卡"));
 lab::SettingsData d;d.caps.battery=true;d.batteryKnown=false;d.batteryReason=Battery::AdcOverRange;
 auto rows=lab::settingsRows(lab::SettingsPage::Battery,d);assert(rows.count==3&&!strcmp(rows.row[0].value,"状态未知")&&!strcmp(rows.row[1].value,"ADC 超范围"));
 d.batteryKnown=true;d.batteryBars=0;d.batteryReason=Battery::Estimated;rows=lab::settingsRows(lab::SettingsPage::Battery,d);assert(!strcmp(rows.row[0].value,"0/3")&&!strcmp(rows.row[2].value,"建议充电"));
 std::cout<<"fault ui regression passed\n";
}
