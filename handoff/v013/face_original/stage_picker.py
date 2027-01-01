"""Long physical left-upper (BACK/GPIO6) face preview, transactional selection and ACK-timed toast."""
from pathlib import Path
import shutil
def install(root):
    d=Path(root)/'Zhiyu';here=Path(__file__).parent
    for q in ('face_picker.hpp','face_picker_view.hpp'):shutil.copy2(here/q,d/q)
    p=d/'Zhiyu.ino'
    s=p.read_text(encoding='utf8')
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise ValueError(f'face picker anchor {s.count(a)} {a[:90]}')
        s=s.replace(a,b,1)
    edit('#include "settings_view.hpp"','#include "settings_view.hpp"\n#include "face_picker.hpp"\n#include "face_picker_view.hpp"')
    edit('DisplayPreferences prefs;','DisplayPreferences prefs;\nFacePicker facePicker;')
    # All navigation routes through the existing action guard; only Home's
    # left-upper BACK short tap is deferred until release to arbitrate a long hold.
    diagnostic="healthRuntime.capture().sleepBlocked()" in s
    edit('void commandLine(const char* b){','''bool pickerAllowed(){
 return enabled&&!renderFault&&!panel.fault()&&!patternMode&&nav.state().page==mite::Page::Home&&
  !timingAlertVisible()&&!recorder.inhibitsSleep()&&!sleep.menuBackChord()&&!grayTest\n  PLACEHOLDER;
}
void pickerEvent(FacePicker::Event e){
 using E=FacePicker::Event;
 switch(e){
 case E::Enter:facePicker.remember(prefs);healthInteraction=true;healthLastInteraction=millis();stopHealthBackground();dirty=true;sleep.activity();break;
 case E::Previous:FacePicker::previous(prefs);applyDisplay();sleep.activity();break;
 case E::Next:prefs.cycleFace();applyDisplay();sleep.activity();break;
 case E::Apply:saveDisplay();dirty=true;sleep.activity();break;
 case E::Cancel:prefs=facePicker.saved();applyDisplay();sleep.activity();break;
 case E::Dismiss:case E::EntryDismiss:dirty=true;sleep.activity();break;
 case E::Tap:action(2);break;
 default:break;
 }
}
void pickerKey(uint8_t key){
 uint8_t raw=0;
 if(!digitalRead(7))raw|=1;if(!digitalRead(6))raw|=2;if(!digitalRead(0))raw|=4;if(!digitalRead(45))raw|=8;
 const bool ready=enabled&&!renderFault&&!panel.fault()&&!dirty&&!pendingPartial&&!panel.busy()&&drawnRevision&&drawnRevision==completedRevision;
 const auto e=facePicker.route(key,raw,pickerAllowed(),ready,millis());
 if(e==FacePicker::Event::Pass)action(key);else pickerEvent(e);
}
void commandLine(const char* b){
  // Never let a USB mutation persist an uncommitted preview preference.
  if(facePicker.busy()&&strcmp(b,"STATUS")&&strcmp(b,"PWR STATUS"))pickerEvent(facePicker.cancel());'''.replace('PLACEHOLDER','&&!healthRuntime.capture().sleepBlocked()' if diagnostic else ''))
    edit('  action(physicalMask);','  pickerKey(physicalMask);')
    edit('return healthAllowed()&&ppgSchedule.batteryAllowed','return !facePicker.busy()&&healthAllowed()&&ppgSchedule.batteryAllowed')
    edit('      if(coverage.clipped)++r.clippedPixels;','      if(facePicker.toast()&&pickerAllowed()&&r.rendered)facePickerToast(frame,r,facePicker.entryToast());\n      if(coverage.clipped)++r.clippedPixels;')
    a='const bool idle=nav.state().page==mite::Page::Home&&!patternMode'
    if a not in s:a='const bool idle=!healthRuntime.capture().sleepBlocked()&&nav.state().page==mite::Page::Home&&!patternMode'
    edit(a,a.replace('const bool idle=','const bool idle=!facePicker.busy()&&'))
    edit('if(!sleep.keysAwaiting()&&bleOwner.idlePoll()','if(!facePicker.busy()&&!sleep.keysAwaiting()&&bleOwner.idlePoll()')
    p.write_text(s,encoding='utf8')
