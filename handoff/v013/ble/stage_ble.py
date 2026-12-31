"""Optional real BLE target overlay. All source files are copied from pinned v0.11.
Call after stage_v013 has copied selected sources; no environment/flash writes.
"""
from pathlib import Path
import shutil
def install(base,work,target,shortcuts=False):
    bridge=base/'bridge'
    # Retain original archive, copy dependencies into temporary sketch/src.
    for d in [bridge/'ancs_pairing',bridge/'ancs_transport',bridge]:
        for sub,glob in [('include','*.hpp'),('src','*.cpp')]:
            for p in (d/sub).glob(glob):
                shutil.copy2(p,target/'src'/p.name)
    h=target/'src/nimble_pairing.hpp'
    t=h.read_text();a='    bool takeAlert()'
    if t.count(a)!=1:raise SystemExit('pairing header drift')
    h.write_text(t.replace(a,'    bool safeToStop() const {return !advOwned_&&!ancs_.draining()&&policy_.connection()==noConnection;}\n'+a))
    from ble.stage_privacy import patch_transport
    patch_transport(target/'src')
    if shortcuts:
        from weather.stage_shortcuts import patch_transport as patch_shortcut_transport
        patch_shortcut_transport(target/'src')
    # Includes visible to the sketch .ino. Arduino also adds src for .cpp files.
    return '-I'+str(target/'src')+' -DWATCHY_BLE_RUNTIME=1'+(' -I'+str(target)+' -DWATCHY_SHORTCUT_SYNC=1' if shortcuts else '')

def patch_entry(path):
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('BLE source drift: '+a[:100])
        text=text.replace(a,b)
    edit('#include "maintenance_view.hpp"','#include "maintenance_view.hpp"\n#ifdef WATCHY_BLE_RUNTIME\n#include "ble_runtime.hpp"\n#include "ble_view.hpp"\n#endif')
    edit('SleepRuntime sleep;','''SleepRuntime sleep;
#ifdef WATCHY_BLE_RUNTIME
BleRuntime bleOwner;
bool blePreview=false;
uint32_t submittedBleToken=0,visibleBleToken=0;
#endif''')
    edit('if(mask==2 && settingsPage){settingsPage=0;dirty=true;return;}','''if(mask==2 && settingsPage){
#ifdef WATCHY_BLE_RUNTIME
      if(settingsPage==3&&bleOwner.view().challenge)bleOwner.stop();
#endif
      settingsPage=0;dirty=true;return;}''')
    edit('else if(mask==8)settingsPage=2;','''else if(mask==8)settingsPage=2;
#ifdef WATCHY_BLE_RUNTIME
      else if(mask==1)settingsPage=3;
#endif''')
    edit('    if(settingsPage==2){','''#ifdef WATCHY_BLE_RUNTIME
    if(settingsPage==3){
      const auto& v=bleOwner.view();
      if(v.challenge){
        if(mask==4&&visibleBleToken==v.token&&!dirty&&completedRevision==drawnRevision&&!panel.busy())bleOwner.answer(v.token,true);
        else if(mask==8)bleOwner.answer(v.token,false);
      }else if(mask==4){
        if(bleOwner.requested())bleOwner.stop();
        else if(!bleOwner.awakeRequired())bleOwner.start();
      }else if(mask==8)bleOwner.stop(true);
      else if(mask==1)blePreview=bleOwner.setPreview(!blePreview,state);
      dirty=forceFull=true;return;
    }
#endif
    if(settingsPage==2){''')
    edit('  action(sleep.pollKeys());','''#ifdef WATCHY_BLE_RUNTIME
  if(bleOwner.tick(state)){dirty=forceFull=true;nav.reconcile(state,peripherals);}
  blePreview=bleOwner.previewEnabled();
  if((renderFault||panel.fault())&&bleOwner.requested())bleOwner.stop();
#endif
  action(sleep.pollKeys());''')
    edit('        completedRevision=drawnRevision;displayedEpoch=submittedEpoch;','''        completedRevision=drawnRevision;displayedEpoch=submittedEpoch;
#ifdef WATCHY_BLE_RUNTIME
        visibleBleToken=submittedBleToken;
#endif''')
    edit('      mite::Options options;options.utcOffsetSeconds=8*3600;','''      mite::Options options;options.utcOffsetSeconds=8*3600;
#ifdef WATCHY_BLE_RUNTIME
      options.showNotificationText=blePreview;

#endif''')
    edit('      else r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);','''#ifdef WATCHY_BLE_RUNTIME
      else {
        mite_stockface::Observations obs{};
        obs.ble=mite_stockface::RadioObservation(bleOwner.observationKnown(),bleOwner.radioOn(),bleOwner.observationKnown(),state.bleConnected);
        r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options,
          bleOwner.view().challenge?mite_zh::PairingObservation::Pairing:mite_zh::PairingObservation::Unknown,obs);
      }
#else
      else r=mite_zh::render(state,false,peripherals,nav,frame,mite2::Gate::Interactive,options);
#endif''')
    edit('        if(settingsPage!=1)r=renderDisplayMenu(settingsPage==2,prefs,frame);','''#ifdef WATCHY_BLE_RUNTIME
        if(settingsPage==3||settingsPage==0)r=renderBlePage(bleOwner.view(),blePreview,settingsPage==0,frame);
        else
#endif
        if(settingsPage!=1)r=renderDisplayMenu(settingsPage==2,prefs,frame);''')
    edit('++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();','''++drawnRevision;submittedEpoch=epoch;forceFull=false;dirty=false;wasBusy=panel.busy();
#ifdef WATCHY_BLE_RUNTIME
        submittedBleToken=(!patternMode&&nav.state().page==mite::Page::Settings&&settingsPage==3&&bleOwner.view().challenge)?bleOwner.view().token:0;
        if(!wasBusy)visibleBleToken=submittedBleToken;
#endif''')
    edit('const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive();','''const bool idle=nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()
#ifdef WATCHY_BLE_RUNTIME
      &&!bleOwner.awakeRequired()
#endif
      ;''')
    # Relax the ordinary active loop only on an authenticated idle ANCS link,
    # never during USB, display work, key handling in menus or sensor tasks.
    edit('  delay(5); // while awake; actual timer/EXT1 wakes are handled by SleepRuntime', '''  if(!sleep.keysAwaiting()&&bleOwner.idlePoll()&&enabled&&!renderFault&&!panel.fault()&&!panel.busy()&&!dirty&&!pendingPartial&&
      nav.state().page==mite::Page::Home&&!patternMode&&!holdActive()&&!sleep.usbConnected()
#ifdef WATCHY_STEPS_RUNTIME
      // Feature overlays introduce their globals before the tick definition.
      &&!stepRuntime.awakeRequired()
#endif
#ifdef WATCHY_HEALTH_RUNTIME
      &&!healthRuntime.awakeRequired()
#endif
    )delay(20);
  else delay(5); // while awake; actual timer/EXT1 wakes are handled by SleepRuntime''')
    path.write_text(text)
