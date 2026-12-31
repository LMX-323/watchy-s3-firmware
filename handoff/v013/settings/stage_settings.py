"""Apply after optional radio staging; retain the original .ino and PR2 anchors."""
from pathlib import Path

def patch_entry(path: Path):
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('settings source drift: '+a[:100])
        text=text.replace(a,b)
    edit('#include "maintenance_view.hpp"','#include "maintenance_view.hpp"\n#include "settings_view.hpp"')
    edit('uint8_t settingsPage=0;','SettingsList settingsList;\nSettingsConfirmQueue settingsConfirm;')
    edit('state.charging=o.charging;\n  if(nav.state().page==mite::Page::Home)dirty=true;','state.charging=o.charging;\n  if(nav.state().page==mite::Page::Home || (nav.state().page==mite::Page::Settings&&settingsList.page()==SettingsPage::Battery))dirty=true;')
    edit('void status(){', '''SettingsData settingsData(){
  SettingsData d;d.pref=prefs;
  const auto v=maintenance();
  d.usb=v.usb;d.timeValid=v.valid;d.sleepKnown=v.prefKnown;d.sleepEnabled=v.pref;
  d.held=v.held;d.rtc=!strcmp(v.source,"rtc-warm")||!strcmp(v.source,"rtc-deep");d.wake=v.wake;
#ifdef WATCHY_BLE_RUNTIME
  d.caps.bluetooth=true;
  const auto& bv=bleOwner.view();
  d.bleEnabled=bv.enabled;d.bleReady=bv.ready;d.bleFault=bv.fault;d.bleChallenge=bv.challenge;
  d.blePreview=bleOwner.previewPreferred();d.bleNumber=bv.number;
#ifdef WATCHY_SHORTCUT_SYNC
  d.caps.shortcuts=true;d.weatherSyncEnabled=bleOwner.weatherPreferred();d.privateSyncEnabled=bleOwner.privatePreferred();
#endif
#endif
#ifdef WATCHY_WIFI_RUNTIME
  d.caps.wifi=true;d.wifiOn=wifiOwner.radioOn();d.wifiConnected=wifiOwner.connected();
  d.wifiKnown=wifiOwner.observationKnown();d.wifiAwake=wifiOwner.awakeRequired();
  d.wifiProvision=wifiOwner.phase()==WifiPhase::Provision;d.wifiError=wifiOwner.phase()==WifiPhase::Error;
#endif
  d.caps.battery=true;d.batteryKnown=state.batteryBarsKnown;d.batteryBars=state.batteryBars;
  return d;
}
void status(){''')
    begin='  #ifdef WATCHY_DISPLAY_SETTINGS\n  if(nav.state().page==mite::Page::Settings){'
    end='  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);'
    if text.count(begin)!=1 or text.count(end)!=1:raise SystemExit('settings action boundary drift')
    a=text.index(begin);b=text.index(end,a)
    text=text[:a]+'''  if(nav.state().page==mite::Page::Settings){
    const auto data=settingsData();
    if(mask!=1)settingsConfirm.cancel();
    const bool ready=settingsKeyAllowed(1,dirty,panel.busy(),drawnRevision,completedRevision)&&!pendingPartial;
    if(mask==1&&settingsConfirm.request(settingsList,data,ready,millis())!=SettingsConfirmQueue::Result::Execute)return;
    const auto intent=settingsList.press(mask,data);
    using I=SettingsIntent;
    if(intent!=I::Exit){
      switch(intent){
      case I::SleepToggle:
        if(sleep.preferenceKnown()&&sleep.preferenceEnabled())sleep.setEnabled(false);
        else if(enabled&&!panel.fault()&&!renderFault)sleep.setEnabled(true);
        break;
      case I::Hold:hold60();break;
      case I::FaceToggle:prefs.round=!prefs.round;saveDisplay();break;
      case I::GrayToggle:prefs.gray=!prefs.gray;saveDisplay();break;
      case I::PartialToggle:prefs.partial=!prefs.partial;saveDisplay();break;
#ifdef WATCHY_BLE_RUNTIME
      case I::BleToggle:
        if(bleOwner.requested())bleOwner.stop();
        else if(!bleOwner.awakeRequired()
#ifdef WATCHY_WIFI_RUNTIME
          &&!wifiOwner.awakeRequired()
#endif
        )bleOwner.start();
        forceFull=true;break;
      case I::BleConfirm:{
        const auto& bv=bleOwner.view();
        // Only accept the physically selected challenge that actually reached the visible frame.
        if(bv.challenge&&visibleBleToken==bv.token&&!dirty&&completedRevision==drawnRevision&&!panel.busy())
          bleOwner.answer(bv.token,true);
        forceFull=true;break;}
      case I::BleCancel:
        if(bleOwner.view().challenge){
          if(settingsList.page()==SettingsPage::Root)bleOwner.stop();
          else bleOwner.answer(bleOwner.view().token,false);
        }
        forceFull=true;break;
      case I::BleForget:bleOwner.stop(true);forceFull=true;break;
      case I::BlePreview:blePreview=bleOwner.setPreview(!bleOwner.previewPreferred(),state);break;
#ifdef WATCHY_SHORTCUT_SYNC
      case I::WeatherSyncToggle:{
        const bool enable=!bleOwner.weatherPreferred();bleOwner.setWeather(enable);saveWeatherConsent(enable);
        if(!enable){shortcutStore.clearWeather();weatherCache.clear();saveWeather();}
        break;}
      case I::PrivateSyncToggle:{
        const bool enable=!bleOwner.privatePreferred();bleOwner.setPrivate(enable);
        if(!enable)shortcutStore.clearPrivate();
        break;}
#endif
#endif
#ifdef WATCHY_WIFI_RUNTIME
      case I::WifiToggle:
        if(wifiOwner.awakeRequired()||wifiOwner.radioOn())wifiOwner.stop();
        else
#ifdef WATCHY_BLE_RUNTIME
        if(!bleOwner.awakeRequired())
#endif
          wifiOwner.beginProvision();
        break;
#endif
      default:break;
      }
      dirty=true;return;
    }
  }
'''+text[b:]
    edit('    settingsPage=0;','    settingsConfirm.cancel();settingsList.reset();')
    begin='      else if(nav.state().page==mite::Page::Settings){'
    end='        r=renderMaintenance(maintenance(),frame);\n      }'
    if text.count(begin)!=1 or text.count(end)!=1:raise SystemExit('settings render boundary drift')
    a=text.index(begin);b=text.index(end,a)+len(end)
    text=text[:a]+'''      else if(nav.state().page==mite::Page::Settings)
        r=renderSettingsList(settingsList,settingsData(),frame);'''+text[b:]
    if 'submittedBleToken=' in text:
        edit('settingsPage==3&&bleOwner.view().challenge','settingsList.page()==SettingsPage::Bluetooth&&bleOwner.view().challenge')
    if 'settingsPage' in text:raise SystemExit('unconverted settings state')
    path.write_text(text)
