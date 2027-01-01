"""Stage the isolated media hub after the recorder stage. Default hardware lock."""
from pathlib import Path
import shutil

def patch(path,old,new):
    body=path.read_text(encoding='utf-8-sig')
    if body.count(old)!=1: raise ValueError(f'music anchor {old!r}: {body.count(old)}')
    path.write_text(body.replace(old,new,1),encoding='utf-8')

def install(target:Path):
    target=Path(target); here=Path(__file__).parent
    for name in ('music_core.hpp','music_runtime.hpp','music_view.hpp','music_card.hpp','m3u_compat.hpp'):
        shutil.copy2(here/name,target/name)
    for name in ('mp3_stream.hpp','dr_mp3.h'):
        shutil.copy2(here/'mp3'/name,target/name)
    shutil.copy2(here/'mp3'/'dr_mp3_impl.cpp',target/'src'/'dr_mp3_impl.cpp')
    return ' -DWATCHY_MUSIC_RUNTIME=1'

def patch_entry(path:Path):
    path=Path(path)
    def p(a,b):patch(path,a,b)
    # Replace only the Storage slot in the actual Chinese upstream app grid.
    dep=path.parent.parent/'dep_src'
    grid=dep/'mite_dep/src/UI/AppPage.cpp'
    patch(grid,'extension_storage, app_icon_gear','app_icon_music, app_icon_gear')
    patch(grid,'"TF\u5361"','"\u97f3\u4e50"')
    patch(dep/'ui/mite_inspired/mite_renderer.cpp','"TF \u5361","\u6b65\u6570"','"\u97f3\u4e50","\u6b65\u6570"')
    p('#include "sensor_i2c.hpp"','#include "sensor_i2c.hpp"') if False else None
    p('#include "settings_view.hpp"','#include "settings_view.hpp"\n#ifdef WATCHY_MUSIC_RUNTIME\n#include "music_runtime.hpp"\n#include "music_view.hpp"\n#endif')
    # Recorder stage must already define shared global watchyAudioLease in lab.
    # Insert after recorder global, which itself follows SensorI2c availability.
    p('watchy_audio::Lease watchyAudioLease;', 'watchy_audio::Lease watchyAudioLease;\n#ifdef WATCHY_MUSIC_RUNTIME\nwatchy_music::Runtime musicRuntime(sensorBus,watchyAudioLease);\n#endif')
    p('void action(uint8_t mask){','''#ifdef WATCHY_MUSIC_RUNTIME
bool musicBrowseAllowed(){return enabled&&!renderFault&&!panel.fault()&&!patternMode&&!weatherBusy()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!stepRuntime.unsafe()&&(sleep.usbConnected()||(state.batteryBarsKnown&&state.batteryBars>0))
#ifdef WATCHY_WIFI_RUNTIME
 &&!wifiOwner.awakeRequired()
#endif
 ;}
bool musicAllowed(){return enabled&&!renderFault&&!panel.fault()&&!patternMode&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&!stepRuntime.unsafe()&&!stepSchedule.enabled()&&!ppgSchedule.interval()&&(sleep.usbConnected()||(state.batteryBarsKnown&&state.batteryBars>0))
#ifdef WATCHY_BLE_RUNTIME
 &&!bleOwner.awakeRequired()
#endif
#ifdef WATCHY_WIFI_RUNTIME
 &&!wifiOwner.awakeRequired()
#endif
 ;}
inline int musicHex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
bool musicNameCommand(const char* b){
 if(strncmp(b,"MUSIC NAME ",11))return false;
 const char* p=b+11;const size_t n=strlen(p);char name[watchy_music::kName]{};bool ok=false;
 if(n>=5&&n<=97&&p[0]>='0'&&p[0]<='9'&&p[1]>='0'&&p[1]<='9'&&p[2]==' '&&((n-3)&1)==0){
  ok=true;for(size_t i=3;i<n;i+=2){const int a=musicHex(p[i]),z=musicHex(p[i+1]);if(a<0||z<0||(a==0&&z==0)){ok=false;break;}name[(i-3)/2]=char(a*16+z);}
  if(ok)ok=musicRuntime.renameUsb(unsigned((p[0]-'0')*10+p[1]-'0'),name,
      sleep.usbConnected()&&nav.state().page==mite::Page::Home&&musicAllowed()&&!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision);
 }
 Serial.println(ok?"MUSIC NAME OK":"MUSIC NAME REJECTED");return true;
}
#endif
void action(uint8_t mask){''')
    p('Serial.printf("key dispatch mask=%u\\n",unsigned(mask));','''Serial.printf("key dispatch mask=%u\\n",unsigned(mask));
#ifdef WATCHY_MUSIC_RUNTIME
  if(nav.state().page==mite::Page::Storage){if(mask==1&&!musicRuntime.playing()&&(dirty||panel.busy()||pendingPartial||!drawnRevision||completedRevision!=drawnRevision))return;if(musicRuntime.key(mask,musicBrowseAllowed(),musicAllowed())){dirty=true;return;}}
#endif''')
    p('  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);','''  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
#ifdef WATCHY_MUSIC_RUNTIME
  if(pageBeforeTiming!=mite::Page::Storage&&nav.state().page==mite::Page::Storage){musicRuntime.prepareEnter();dirty=true;}
#endif''')
    p('      if(wifiOwner.consumeLine(buf,sleep.usbConnected())){dirty=true;sleep.activity();}','''#ifdef WATCHY_MUSIC_RUNTIME
      if(musicNameCommand(buf)){sleep.activity();}
      else
#endif
      if(wifiOwner.consumeLine(buf,sleep.usbConnected())){dirty=true;sleep.activity();}''')
    p('  action(physicalMask);','''  action(physicalMask);
#ifdef WATCHY_MUSIC_RUNTIME
  if(nav.state().page!=mite::Page::Storage&&musicRuntime.active())musicRuntime.reset();
  if(musicRuntime.poll(musicBrowseAllowed(),musicAllowed(),!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision))dirty=true;
#endif''')
    p('      else if(nav.state().page==mite::Page::Settings)\n        r=renderSettingsList','''#ifdef WATCHY_MUSIC_RUNTIME
      else if(nav.state().page==mite::Page::Storage)r=renderMusic(musicRuntime,frame);
#endif
      else if(nav.state().page==mite::Page::Settings)
        r=renderSettingsList''')
    p('if(!recorder.inhibitsSleep()&&watchyAudioLease.owner()==watchy_audio::Owner::None&&sleep.wantsSleep(idle,displayedEpoch)){','''if(!recorder.inhibitsSleep()&&watchyAudioLease.owner()==watchy_audio::Owner::None&&sleep.wantsSleep(idle,displayedEpoch)
#ifdef WATCHY_MUSIC_RUNTIME
        &&!musicRuntime.active()
#endif
      ){''')
