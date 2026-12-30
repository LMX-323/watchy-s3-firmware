"""Optional integrated weather overlay; source and staging entry independent."""
from pathlib import Path
def install(src: Path):
    def edit(p,a,b):
        s=p.read_text()
        if s.count(a)!=1:raise SystemExit('weather view drift: '+a[:90])
        p.write_text(s.replace(a,b))
    p=src/'ui/mite_theme_stockface/radio_observation.hpp'
    edit(p,' int8_t chipTemperatureC=0;', ' int8_t chipTemperatureC=0;\n uint8_t weatherSky=0;int8_t weatherC=0;')
    edit(p,'(uint64_t(chipTemperatureKnown?static_cast<uint8_t>(chipTemperatureC):0)<<8);','(uint64_t(chipTemperatureKnown?static_cast<uint8_t>(chipTemperatureC):0)<<8) |\n     (uint64_t(weatherSky)<<16)|(uint64_t(weatherSky?static_cast<uint8_t>(weatherC):0)<<24);')
    p=src/'ui/mite_theme_stockface/home.cpp'
    edit(p,' const bool known=o.chipTemperatureKnown&&o.chipTemperatureC>=-40&&o.chipTemperatureC<=125;\n char text[8]="--";if(known)std::snprintf(text,sizeof text,"%d",int(o.chipTemperatureC));',
         ' const bool ambient=o.weatherSky>=1&&o.weatherSky<=3&&o.weatherC>=-90&&o.weatherC<=60;\n const bool known=ambient||(o.chipTemperatureKnown&&o.chipTemperatureSynthetic&&o.chipTemperatureC>=-40&&o.chipTemperatureC<=125);\n char text[8]="--";if(known)std::snprintf(text,sizeof text,"%d",ambient?int(o.weatherC):int(o.chipTemperatureC));')
    edit(p,' mDisplay.drawBitmap(142,147,chip,WEATHER_ICON_WIDTH,WEATHER_ICON_HEIGHT,FOREGROUND_COLOR);',
         ' if(ambient)mDisplay.drawBitmap(142,147,o.weatherSky==1?sunny:o.weatherSky==2?cloudy:rain,WEATHER_ICON_WIDTH,WEATHER_ICON_HEIGHT,FOREGROUND_COLOR);\n else if(o.chipTemperatureKnown&&o.chipTemperatureSynthetic)mDisplay.drawBitmap(142,147,chip,WEATHER_ICON_WIDTH,WEATHER_ICON_HEIGHT,FOREGROUND_COLOR);')
    return ' -DWATCHY_WEATHER_RUNTIME=1'
def patch_entry(path: Path):
    s=path.read_text()
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit('weather entry drift: '+a[:90])
        s=s.replace(a,b)
    edit('#include "battery_runtime.hpp"','#include "battery_runtime.hpp"\n#include "weather_cache.hpp"')
    edit('SleepRuntime sleep;','''SleepRuntime sleep;
RTC_NOINIT_ATTR WeatherJournal rtcWeather;
WeatherCache weatherCache;
#ifdef WATCHY_SHORTCUT_SYNC
ShortcutStore shortcutStore;
RTC_NOINIT_ATTR WeatherConsentJournal rtcWeatherConsent;
bool restoredWeatherAllowed=true;
void saveWeatherConsent(bool on){const auto j=encodeWeatherConsent(on);rtcWeatherConsent.magic=0;rtcWeatherConsent.flags=j.flags;rtcWeatherConsent.complement=j.complement;rtcWeatherConsent.magic=j.magic;}
uint32_t shortcutUiEpoch=0,shortcutUiGeneration=0;bool shortcutUiReady=false,shortcutUiWeatherReady=false,shortcutUiPrivateReady=false;
#endif
// Kept only for historical power/status ABI; there is no HTTP owner.
constexpr bool weatherBusy(){return false;}
void saveWeather(){
 const auto &j=weatherCache.journal();rtcWeather.magic=0;rtcWeather.stamp=j.stamp;
 rtcWeather.sky=j.sky;rtcWeather.celsius=j.celsius;rtcWeather.crc=j.crc;rtcWeather.magic=j.magic;
}
void restoreWeather(){
 const auto reset=esp_reset_reason();
 const bool retained=(reset==ESP_RST_DEEPSLEEP&&sleep.restored())||
 ((reset==ESP_RST_SW||reset==ESP_RST_INT_WDT||reset==ESP_RST_TASK_WDT||reset==ESP_RST_WDT)&&sleep.timeValid());
 const bool trusted=retained&&sleep.timeValid();
 weatherCache.restore(rtcWeather,trusted,sleep.epoch());
#ifdef WATCHY_SHORTCUT_SYNC
 restoredWeatherAllowed=decodeWeatherConsent(rtcWeatherConsent,trusted);
 saveWeatherConsent(restoredWeatherAllowed);if(!restoredWeatherAllowed)weatherCache.clear();
#endif
 saveWeather();
}''')
    edit('void commandLine(const char* b){','''void commandLine(const char* b){
  if(!strncmp(b,"WEATHER ",8)){
    Serial.println("WEATHER REJECTED: iPhone ANCS source only");return;
  }''')
    edit('  sleep.status();','''  sleep.status();
  {const auto w=weatherCache.get(sleep.epoch());Serial.printf("weather_known=%u weather_sky=%u weather_celsius=%d weather_busy=%u\\n",unsigned(weatherCache.valid(sleep.epoch())),unsigned(w.sky),int(w.celsius),unsigned(weatherBusy()));}''')
    # At most the existing minute/Home redraw; no update ever starts a display transaction.
    edit('  state.nowEpochSeconds=epoch;','''  state.nowEpochSeconds=epoch;
  if(weatherCache.journal().magic&&!weatherCache.valid(epoch)){weatherCache.invalidate(epoch);saveWeather();}
''')
    # BLE owner has resolved trust, pending generation and disconnect before
    # consuming any shortcut payload. No dirty/forceFull or timer here.
    if '  if(bleOwner.tick(state)){dirty=true;nav.reconcile(state,peripherals);}' in s:
        edit('  if(bleOwner.tick(state)){dirty=true;nav.reconcile(state,peripherals);}', '''  if(bleOwner.tick(state)){dirty=true;nav.reconcile(state,peripherals);}
#ifdef WATCHY_SHORTCUT_SYNC
  const auto link=bleOwner.shortcutEpoch();
  const auto generation=bleOwner.shortcutGeneration();
  const bool shortcutReady=bleOwner.shortcutReady();
  if(link!=shortcutUiEpoch){shortcutStore.clear();shortcutUiEpoch=link;}
  const bool weatherReady=bleOwner.weatherReady(),privateReady=bleOwner.privateReady();
  if(shortcutUiWeatherReady&&!weatherReady)shortcutStore.clearWeather();
  if(shortcutUiPrivateReady&&!privateReady)shortcutStore.clearPrivate();
  shortcutUiWeatherReady=weatherReady;shortcutUiPrivateReady=privateReady;
  shortcutUiGeneration=generation;shortcutUiReady=shortcutReady;
  if(sleep.timeValid()&&bleOwner.shortcutPending()){
    lab::ShortcutPacket weatherPacket;
    if(bleOwner.takeShortcut(weatherPacket)&&shortcutStore.put(weatherPacket,epoch,weatherCache)&&
       weatherPacket.kind==ShortcutKind::Weather)saveWeather();
  }
#endif''')
    # Insert observation in both optional variants, plus default non-radio render.
    marker='        mite_stockface::Observations obs{};'
    if marker in s:
        s=s.replace(marker,marker+'\n        {const auto w=weatherCache.get(epoch);obs.weatherSky=weatherCache.valid(epoch)?(w.sky?w.sky:4):0;obs.weatherC=w.celsius;\n        }')
    old='      else r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);'
    if old in s:
        edit(old,'''      else {
        mite_stockface::Observations obs{};
        {const auto w=weatherCache.get(epoch);obs.weatherSky=weatherCache.valid(epoch)?(w.sky?w.sky:4):0;obs.weatherC=w.celsius;
        }
        r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options,mite_zh::PairingObservation::Unknown,obs);
      }''')
    edit('  lab::restoreBattery();','  lab::restoreBattery();\n  lab::restoreWeather();\n#ifdef WATCHY_SHORTCUT_SYNC\n  lab::bleOwner.setWeather(lab::restoredWeatherAllowed);\n#endif')
    edit('const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()', 'const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()&&!weatherBusy()')
    # Avoid overlapping BLE and re-provision while a canceled HTTP worker unwinds.
    if ')bleOwner.start();' in s:edit(')bleOwner.start();', '&&!weatherBusy())bleOwner.start();')
    if 'wifiOwner.beginProvision();' in s:edit('wifiOwner.beginProvision();','if(!weatherBusy())wifiOwner.beginProvision();')
    if 'bool healthAllowed(){' in s:edit('bool healthAllowed(){\n  return enabled','bool healthAllowed(){\n  return !weatherBusy()&&enabled')
    if 'bool stepSafe(){return ' in s:edit('bool stepSafe(){return ','bool stepSafe(){return !weatherBusy()&&')
    if 'bool batteryIdle(){\n  return ' in s:edit('bool batteryIdle(){\n  return ','bool batteryIdle(){\n  return !weatherBusy()&&')
    # Keep compatibility guard for status ABI; the obsolete TLS worker is not built.
    old='else if(!strcmp(b,"RESTART")){'
    edit(old,old+'\n    if(weatherBusy()){Serial.println("RESTART rejected: weather owner active");return;}')
    path.write_text(s)
