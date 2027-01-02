"""Optional USB file-maintenance overlay on integrated daily firmware."""
from pathlib import Path
import re, shutil

def patch(path, old, new):
    text = path.read_text(encoding='utf-8-sig')
    if text.count(old)!=1: raise ValueError(f'TF anchor {old!r}: {text.count(old)} in {path}')
    path.write_text(text.replace(old,new,1),encoding='utf-8')

def install(work):
    target=Path(work)/'Zhiyu'
    shutil.copy2(Path(__file__).with_name('tf_core.hpp'),target/'tf_core.hpp')
    lease=target/'audio_bus.hpp'; text=lease.read_text(encoding='utf-8-sig')
    text,n=re.subn(r'(enum class Owner:uint8_t\s*\{[^}]+)\}',r'\1,TfManager}',text,count=1)
    if n!=1: raise ValueError('TF owner anchor')
    lease.write_text(text,encoding='utf-8')
    ino=target/'Zhiyu.ino'
    p=lambda old,new:patch(ino,old,new)
    p('#include "music_view.hpp"','#include "music_view.hpp"\n#include "music_card.hpp"\n#include "tf_core.hpp"\n#include <esp_random.h>')
    p('watchy_audio::Lease watchyAudioLease;', '''watchy_audio::Lease watchyAudioLease;
watchy_tf::Core tfCore;
watchy_music::Card tfCard;
uint32_t tfUsbSince=0;
bool tfUsbWas=false;
''')
    # Arduino-ESP32 HWCDC RX defaults to 256 bytes and discards overflow.
    # Reserve a complete maximum TF command before starting USB CDC.
    p('  Serial.begin(115200);','  Serial.setRxBufferSize(2048);\n  Serial.begin(115200);')
    p('void input(){','''// Explicitly opened local USB maintenance, never initialized at boot.
bool tfOpenAllowed(){
 const auto t=millis();
 return sleep.usbConnected()&&tfUsbWas&&uint32_t(t-tfUsbSince)>=2000u&&
  nav.state().page==mite::Page::Home&&!facePicker.busy()&&
  watchyAudioLease.owner()==watchy_audio::Owner::None&&!recorder.inhibitsSleep()&&
  !musicRuntime.active()&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired()&&
  !stepRuntime.unsafe()&&enabled&&!renderFault&&!panel.fault()&&!panel.busy()&&!dirty&&!pendingPartial&&
  !patternMode&&drawnRevision&&completedRevision==drawnRevision&&
  !timingOwner.running()&&!timingOwner.watching()&&!timingOwner.armed()&&
  timingOwner.event()==timing::Event::None&&!bleOwner.awakeRequired()&&!wifiOwner.awakeRequired();
}
void tfClose(){
 if(!tfCore.active())return;
 tfCore.end();
 if(!tfCard.end())sleep.inhibit("TF-unmount-unverified");
 else watchyAudioLease.release(watchy_audio::Owner::TfManager);
 sleep.activity();dirty=true;
}
void tfObserve(){
 const bool now=sleep.usbConnected();const auto ms=millis();
 if(now&&!tfUsbWas)tfUsbSince=ms;
 tfUsbWas=now;
 if(tfCore.active()&&(!now||tfCore.expired(ms)))tfClose();
}
bool tfCommand(char* buf){
 if(strncmp(buf,"TF ",3))return tfCore.active(); // ignore unrelated commands during exclusive session
 if(!strcmp(buf,"TF OPEN")){
   if(tfCore.active()){Serial.println("TF OPEN OK");return true;}
   if(!tfOpenAllowed()||!watchyAudioLease.acquire(watchy_audio::Owner::TfManager)){Serial.println("TF ERR BUSY/USB");return true;}
   if(!tfCard.begin()){
     if(tfCard.unsafe()){sleep.inhibit("TF-mount-unverified");}
     else watchyAudioLease.release(watchy_audio::Owner::TfManager);
     Serial.println("TF ERR MOUNT");return true;
   }
   if(!sleep.usbConnected()){tfCore.begin(millis(),esp_random());tfClose();return true;}
   tfCore.begin(millis(),esp_random());Serial.println("TF OPEN OK");return true;
 }
 if(!strcmp(buf,"TF CLOSE")){
   tfClose();Serial.println(tfCard.unsafe()?"TF ERR UNMOUNT":"TF CLOSE OK");return true;
 }
 if(!sleep.usbConnected()){tfClose();return true;}
 tfCore.command(buf+3,millis(),[](const char* line){Serial.println(line);});
 return true;
}
void input(){''')
    p('static char buf[201];static unsigned n=0;static bool overflow=false;','static char buf[1100];static unsigned n=0;static bool overflow=false;')
    p('for(unsigned k=0;k<64&&Serial.available();++k){\n    int c=Serial.read();lastByte=millis();','for(unsigned k=0;k<(tfCore.active()?1024u:64u)&&Serial.available();++k){\n    int c=Serial.read();lastByte=millis();')
    p('      if(musicNameCommand(buf)){sleep.activity();}','      if(tfCommand(buf)){sleep.activity();}\n      else if(n>200){} // keep legacy WLAN input bound\n      else if(musicNameCommand(buf)){sleep.activity();}')
    p('  input();','''  tfObserve();
  input();
  if(tfCore.active()){
    // Avoid UI refresh/flash, motion/PPG, music or recorder callbacks
    // while the card lease is held. Any physical key cancels.
    if(!sleep.usbConnected()||sleep.pollKeys()){tfClose();}
    else {delay(1);return;}
  }''')
