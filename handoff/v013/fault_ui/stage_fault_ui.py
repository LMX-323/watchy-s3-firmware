"""Staged UI diagnostics. Apply after ordinary daily v013 stage. No hardware I/O."""
from pathlib import Path
import shutil

def edit(path,a,b):
    text=path.read_text(encoding='utf-8-sig')
    if text.count(a)!=1:raise ValueError(f'{path.name} anchor count {text.count(a)}: {a[:80]}')
    path.write_text(text.replace(a,b,1),encoding='utf-8')

def install(root):
    root=Path(root);target=root/'Zhiyu';ui=root/'dep_src/ui';here=Path(__file__).parent
    shutil.copy2(here/'fault_policy.hpp',ui/'fault_policy.hpp')
    def p(file,a,b):edit(target/file,a,b)
    def q(file,a,b):edit(ui/file,a,b)
    # Volatile UI reason only. Do not change journal layout or replay policy.
    obs='battery_observation.hpp'
    p(obs,'#include <initializer_list>','#include <initializer_list>\n#include "ui/fault_policy.hpp"')
    p(obs,'struct Observation { bool known=false,chargeKnown=false,charging=false,calibrated=false; uint8_t bars=0; int cellMv=0; };',
      'using Reason=watchy::faultui::Battery;\nstruct Observation { bool known=false,chargeKnown=false,charging=false,calibrated=false; uint8_t bars=0; int cellMv=0; Reason reason=Reason::Waiting; };\ninline Observation unknown(Reason reason){Observation o;o.reason=reason;return o;}')
    p(obs,'if(!q.good||usb||out.charging||((c.chargeActive==0||c.chargeActive==1)&&!out.chargeKnown))return out;', '''if(usb){out.reason=Reason::UsbGuard;return out;}
  if(out.charging){out.reason=Reason::Charging;return out;}
  if((c.chargeActive==0||c.chargeActive==1)&&!out.chargeKnown){out.reason=Reason::ChargeUnstable;return out;}
  if(!q.good){out.reason=q.high>AdcMaxMv?Reason::AdcOverRange:q.low<AdcMinMv?Reason::AdcUnderRange:q.high-q.low>MaxSpreadMv?Reason::AdcSpread:Reason::Invalid;return out;}''')
    p(obs,'if(q.median<c.adcLow||q.median>c.adcHigh)return out;','if(q.median<c.adcLow||q.median>c.adcHigh){out.reason=Reason::CalibrationRange;return out;}')
    p(obs,'out.calibrated=true;','out.calibrated=true;out.reason=Reason::Calibrated;')
    p(obs,'if(c.adcLow||c.adcHigh||c.cellLow||c.cellHigh)return out;','if(c.adcLow||c.adcHigh||c.cellLow||c.cellHigh){out.reason=Reason::CalibrationIncomplete;return out;}')
    p(obs,'if(out.cellMv<2500||out.cellMv>4450){out.cellMv=0;return out;}','if(out.cellMv<2500||out.cellMv>4450){out.cellMv=0;out.reason=Reason::CalibrationRange;return out;}\n    out.reason=Reason::Estimated;')
    p(obs,'Observation o;\n  if(!usb&&validJournal','Observation o;o.reason=usb?Reason::UsbGuard:Reason::Waiting;\n  if(!usb&&validJournal')
    p(obs,'o.known=true;o.bars=uint8_t(j.bars);o.calibrated=c.valid();','o.known=true;o.bars=uint8_t(j.bars);o.calibrated=c.valid();o.reason=Reason::Cached;')
    p('battery_runtime.hpp','if(!validJournal(j,calibration(),trustedReset,epoch))return Observation{};', 'if(!validJournal(j,calibration(),trustedReset,epoch))return unknown(usb?Reason::UsbGuard:Reason::Waiting);')
    p('battery_runtime.hpp','if(!active_)return Observation{};','if(!active_)return unknown(Reason::Disabled);')
    p('battery_runtime.hpp','invalidateCache();out=Observation{};','invalidateCache();out=unknown(Reason::UsbGuard);')
    p('settings_list.hpp','#include "display_preferences.hpp"','#include "display_preferences.hpp"\n#include "ui/fault_policy.hpp"')
    p('settings_list.hpp','bool batteryKnown=false;unsigned batteryBars=0;','bool batteryKnown=false;unsigned batteryBars=0;watchy::faultui::Battery batteryReason=watchy::faultui::Battery::Waiting;')
    p('settings_list.hpp','r.add("电量",d.batteryKnown?b:"状态未知");','r.add("电量",d.batteryKnown?b:"状态未知");\n   r.add("状态",watchy::faultui::batteryStatus(d.batteryReason,d.batteryKnown,d.batteryBars));\n   r.add("建议",watchy::faultui::batteryHint(d.batteryReason,d.batteryKnown,d.batteryBars));')
    # HealthView transient field used by fault renderer. Host and alternate
    # views default to None, remain compatible with aggregate initialization.
    q('mite_inspired/mite_ui.hpp','uint8_t spo2Pct=0;','uint8_t spo2Pct=0;\n    uint8_t diagnosticFault=0; // volatile UI classification, never health data')
    q('mite_theme_zh/adapter.cpp','#include "adapter.hpp"','#include "adapter.hpp"\n#include "ui/fault_policy.hpp"')
    q('mite_theme_zh/adapter.cpp','h.phase==HealthPhase::Fault?"测量失败":','h.phase==HealthPhase::Fault?watchy::faultui::healthStatus(watchy::faultui::Health(h.diagnosticFault)):')
    q('mite_theme_zh/adapter.cpp',' if(h.backgroundVerified){\n',' if(h.phase==HealthPhase::Fault){\n  center(h.stopRequired?"检查硬件状态":watchy::faultui::healthHint(watchy::faultui::Health(h.diagnosticFault)),100,155,sm);\n  center("非医疗 仅参考",100,171,sm);return;\n }\n if(h.backgroundVerified){\n')
    q('mite_theme_zh/adapter.cpp','center("无自动写入",100,166,sm);','center(watchy::faultui::storageHint(watchy::faultui::Storage(uint8_t(s.mount)),s.checkAllowed),100,166,sm);')
    q('mite_theme_zh/adapter.cpp','s.stepRunning?"计步中":s.backgroundFace?', 's.stepRunning?"计步中":s.phase==StepsPhase::Fault?"计步失败":s.backgroundFace?')
    q('mite_theme_zh/adapter.cpp','s.partialOnly?"实验步数":"步",100,150,body);','s.partialOnly?"实验步数":"步",100,150,body);\n if(s.stopRequired)center("检查硬件状态",100,168,sm);else if(s.phase==StepsPhase::Fault)center("检查后重试",100,168,sm);')
    q('mite_theme_zh/adapter.cpp','else if(a.phase==AudioPhase::Stopping){center("停止中",100,94,head);center("等待停止确认",100,143,sm);}','else if(a.phase==AudioPhase::Stopping){center(a.reason==AudioReason::RecoveryRequired?"停止未确认":"停止中",100,94,head);center(a.reason==AudioReason::RecoveryRequired?"检查硬件状态":"等待停止确认",100,143,sm);}')
    q('mite_theme_zh/adapter.cpp','else if(a.phase==AudioPhase::Fault){center("音频异常",100,94,head);center("检查硬件状态",100,143,sm);}', 'else if(a.phase==AudioPhase::Fault){center("音频异常",100,94,head);center(a.reason==AudioReason::IoError?"TF读写失败":a.reason==AudioReason::NoSpace?"空间不足":a.reason==AudioReason::BadFormat?"格式异常":a.reason==AudioReason::Timeout?"操作超时":a.reason==AudioReason::LowBattery?"电量不足":"检查硬件状态",100,143,sm);}')
    # Ensure the reason follows each actual publication and is reset on cached
    # results. Never replace a failed manual measurement with old PPG cache.
    ino='Zhiyu.ino'
    p(ino,'battery::Runtime batteryRuntime;','battery::Runtime batteryRuntime;\nbattery::Reason batteryReason=battery::Reason::Waiting;')
    p(ino,'d.batteryBars=state.batteryBars;','d.batteryBars=state.batteryBars;d.batteryReason=batteryReason;')
    p(ino,'return a.phase!=b.phase||a.signal!=b.signal||a.progressPct/25!=b.progressPct/25||','return a.phase!=b.phase||a.diagnosticFault!=b.diagnosticFault||a.signal!=b.signal||a.progressPct/25!=b.progressPct/25||')
    p(ino,'auto v=healthRuntime.view();\n  const auto page=', '''auto v=healthRuntime.view();
  static_assert(unsigned(ppg::Failure::None)==0&&unsigned(ppg::Failure::Unavailable)==1&&unsigned(ppg::Failure::LowBattery)==2&&unsigned(ppg::Failure::Motion)==3&&unsigned(ppg::Failure::Driver)==4&&unsigned(ppg::Failure::Contact)==5&&unsigned(ppg::Failure::Signal)==6&&unsigned(ppg::Failure::Timing)==7&&unsigned(ppg::Failure::Timeout)==8&&unsigned(ppg::Failure::Cancelled)==9&&unsigned(ppg::Failure::StopUnverified)==10,"PPG failure ABI");
  v.diagnosticFault=v.phase==mite::HealthPhase::Fault?uint8_t(healthRuntime.failure()):0;
  const auto page=''')
    p(ino,'page==mite::Page::Health&&ppgSchedule.interval()&&!v.sampleFresh){','page==mite::Page::Health&&ppgSchedule.interval()&&!v.sampleFresh&&v.phase!=mite::HealthPhase::Fault){')
    p(ino,'''  if(state.batteryBarsKnown==o.known&&state.batteryBars==o.bars&&state.chargingKnown==o.chargeKnown&&state.charging==o.charging)return;
  state.batteryBarsKnown=o.known;state.batteryBars=o.bars;state.chargingKnown=o.chargeKnown;state.charging=o.charging;
  if(nav.state().page==mite::Page::Home || (nav.state().page==mite::Page::Settings&&settingsList.page()==SettingsPage::Battery))dirty=true;''','''  const bool iconChanged=state.batteryBarsKnown!=o.known||state.batteryBars!=o.bars||state.chargingKnown!=o.chargeKnown||state.charging!=o.charging;
  const bool reasonChanged=batteryReason!=o.reason;batteryReason=o.reason;
  if(!iconChanged&&!reasonChanged)return;
  state.batteryBarsKnown=o.known;state.batteryBars=o.bars;state.chargingKnown=o.chargeKnown;state.charging=o.charging;
  if((iconChanged&&nav.state().page==mite::Page::Home)||(nav.state().page==mite::Page::Settings&&settingsList.page()==SettingsPage::Battery))dirty=true;''')
    p(ino,'else if(!strcmp(b,"BAT ON")){\n    if(!batteryIdle()||!batteryRuntime.start())','else if(!strcmp(b,"BAT ON")){\n    const bool stopped=!batteryRuntime.active();\n    if(!batteryIdle()||!batteryRuntime.start())')
    p(ino,'else {saveBatteryJournal();Serial.println("BAT ON: rough voltage bars, not measured SOC; retained in verified RTC");}', 'else {if(stopped)applyBattery(battery::unknown(battery::Reason::Waiting));saveBatteryJournal();Serial.println("BAT ON: rough voltage bars, not measured SOC; retained in verified RTC");}')
    p(ino,'applyBattery(battery::Observation{});Serial.println("BAT OFF");','applyBattery(battery::unknown(battery::Reason::Disabled));Serial.println("BAT OFF");')
    p(ino,'''if(!usbClear&&(state.batteryBarsKnown||state.chargingKnown||(batteryRuntime.journal().flags&2u))){batteryRuntime.invalidateCache();saveBatteryJournal();applyBattery(battery::Observation{});}''','''if(!usbClear&&(state.batteryBarsKnown||state.chargingKnown||(batteryRuntime.journal().flags&2u))){batteryRuntime.invalidateCache();saveBatteryJournal();applyBattery(battery::unknown(batteryRuntime.active()?battery::Reason::UsbGuard:battery::Reason::Disabled));}
    else if(!usbClear&&batteryRuntime.active()&&batteryReason!=battery::Reason::UsbGuard)applyBattery(battery::unknown(battery::Reason::UsbGuard));
    else if(usbClear&&batteryRuntime.active()&&batteryReason==battery::Reason::UsbGuard)applyBattery(battery::unknown(battery::Reason::Waiting));''')
    p(ino,'if(batteryRuntime.clockInvalid(epoch)){batteryRuntime.invalidateTime();saveBatteryJournal();applyBattery(battery::Observation{});}','if(batteryRuntime.clockInvalid(epoch)){batteryRuntime.invalidateTime();saveBatteryJournal();applyBattery(battery::unknown(battery::Reason::ClockInvalid));}')
    return ''
