"""Apply last, after settings and all optional runtime overlays; no network."""
from pathlib import Path

def patch_entry(path: Path):
    text=path.read_text()
    def edit(a,b):
        nonlocal text
        if text.count(a)!=1:raise SystemExit('refresh source drift: '+a[:100])
        text=text.replace(a,b)
    old='      else if(panel.request(frame.data,forceFull,edges)){'
    # Identity uses the *rendered* navigation page (physical operation safety can
    # override navigation). Focus/grid index/selected note are deliberately not IDs.
    marker='void tick(){'
    settings='uint8_t(settingsList.page())' if 'SettingsList settingsList;' in text else 'settingsPage'
    edit(marker,'''D67View refreshView(){
  if(patternMode)return {D67ViewScope::Pattern,0,0};
  const auto page=mite::displayPage(nav.state(),peripherals);
  uint8_t subpage=0;
#ifdef WATCHY_DISPLAY_SETTINGS
  if(page==mite::Page::Settings)subpage='''+settings+''';
#endif
  return {page==mite::Page::Home?D67ViewScope::Home:D67ViewScope::App,
          uint8_t(page),subpage,page==mite::Page::Settings?D67ViewFamily::Settings:D67ViewFamily::None};
}
'''+marker)
    edit(old,'      else if(panel.request(frame.data,forceFull,edges,refreshView())){')
    # No ordinary HOME serial request full when already on home unless rendering mode changes.
    edit('''  watch_round::enabled()=prefs.round;
  grayEnabled=prefs.grayActive()||grayTest;
  partialRequested=prefs.partial;
  pendingPartial=true;forceFull=dirty=true;''','''  const bool nextGray=prefs.grayActive()||grayTest;
  const bool modeChanged=watch_round::enabled()!=prefs.round||grayEnabled!=nextGray||partialRequested!=prefs.partial;
  watch_round::enabled()=prefs.round;
  grayEnabled=nextGray;
  partialRequested=prefs.partial;
  pendingPartial=true;
  dirty=true;
  if(modeChanged)forceFull=true;''')
    if 'dirty=forceFull=true;sleep.activity();' in text:
        edit('dirty=forceFull=true;sleep.activity();','dirty=true;sleep.activity();')
    if 'if(wifiOwner.tick())dirty=forceFull=true;' in text:
        edit('if(wifiOwner.tick())dirty=forceFull=true;','if(wifiOwner.tick())dirty=true;')
    if 'if(bleOwner.tick(state)){dirty=forceFull=true;nav.reconcile(state,peripherals);}' in text:
        edit('#include "ble_view.hpp"','#include "ble_view.hpp"\n#include "privacy_frame.hpp"\n#include "ui/inbox.hpp"')
        edit('uint32_t submittedBleToken=0,visibleBleToken=0;',
             'uint32_t submittedBleToken=0,visibleBleToken=0;\nPrivateFrameGuard privateFrames;')
        edit('  if(bleOwner.tick(state)){dirty=forceFull=true;nav.reconcile(state,peripherals);}\n  blePreview=bleOwner.previewEnabled();', '''  const bool wasPreview=blePreview;
  if(bleOwner.tick(state)){dirty=true;nav.reconcile(state,peripherals);}
  blePreview=bleOwner.previewEnabled();
  if(wasPreview!=blePreview)dirty=true;
  const auto& privateView=bleOwner.view();
  if(privateFrames.requestErase(blePreview,state.bleDesired&&state.bleConnected,
       state.notifications,state.notificationCount,privateView.challenge?privateView.token:0)){
    // One safety erase for acknowledged/in-flight private content no longer authorized.
    // Ordinary notifications/status and same-page navigation remain partial.
    settingsConfirm.cancel();dirty=forceFull=true;
  }''')
        edit('        visibleBleToken=submittedBleToken;',
             '        visibleBleToken=submittedBleToken;privateFrames.acknowledge();')
        edit('        if(!wasBusy)visibleBleToken=submittedBleToken;', '''        PrivateFrame privateFrame{};
        privateFrame.passkey=submittedBleToken;
        const auto selected=nav.state().selectedNote;
        if(!patternMode&&refreshView().scope==D67ViewScope::App&&
           refreshView().page==uint8_t(mite::Page::Notifications)&&blePreview&&
           state.bleDesired&&state.bleConnected&&selected<watchy::inbox::count(state)){
          const auto& n=nav.state();
          const auto first=n.noteDetail?selected:watchy::inbox::first(selected,watchy::inbox::count(state));
          const unsigned end=n.noteDetail?unsigned(selected)+1:unsigned(first)+watchy::inbox::Rows;
          for(unsigned i=first;i<end&&i<watchy::inbox::count(state);++i)if(state.notifications[i].text[0]){
            if(!privateFrame.note){privateFrame.note=true;privateFrame.uid=state.notifications[i].uid;}
            else if(privateFrame.extraCount<3)privateFrame.extra[privateFrame.extraCount++]=state.notifications[i].uid;
          }
        }
        privateFrames.submit(privateFrame);
        if(!wasBusy){visibleBleToken=submittedBleToken;privateFrames.acknowledge();}''')
    if 'case I::BleToggle:' in text:
        edit('        forceFull=true;break;\n      case I::BleConfirm:', '        break;\n      case I::BleConfirm:')
        edit('case I::BleForget:bleOwner.stop(true);forceFull=true;break;', 'case I::BleForget:bleOwner.stop(true);break;')
        edit('        forceFull=true;break;}\n      case I::BleCancel:', '        break;}\n      case I::BleCancel:')
        edit('        forceFull=true;break;\n      case I::BleForget:', '        break;\n      case I::BleForget:')
        # Preview API synchronously scrubs State. Actual exposed frame detection
        # above decides the exceptional erase; Settings ACK already clears old notes.
    edit('partial_since_full=%u\\n','partial_since_full=%u scope=%u view=%u subpage=%u family=%u\\n')
    edit('unsigned(t.partialSinceFull));','unsigned(t.partialSinceFull),unsigned(t.view.scope),unsigned(t.view.page),unsigned(t.view.subpage),unsigned(t.view.family));')
    edit('if(!wasBusy){completedRevision=drawnRevision;displayedEpoch=submittedEpoch;}',
         'if(!wasBusy){completedRevision=drawnRevision;displayedEpoch=submittedEpoch;const auto& v=panel.displayedView();Serial.printf("D67 ACK unchanged scope=%u view=%u subpage=%u family=%u\\n",unsigned(v.scope),unsigned(v.page),unsigned(v.subpage),unsigned(v.family));}')
    if '#include "privacy_frame.hpp"\n#include "ui/inbox.hpp"' in text:
        edit('    if(mask==1&&settingsConfirm.request', '    if(mask==1&&privateFrames.erasePending()){settingsConfirm.cancel();return;}\n    if(mask==1&&settingsConfirm.request')
        edit('    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){', '''    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){
#ifdef WATCHY_BLE_RUNTIME
      // Pairing may be canceled by an action late in this same tick. Clear a
      // formerly visible/in-flight passkey as part of the *target* refresh,
      // not a second full frame on the next tick.
      if(privateFrames.requestPasskeyDeparture(!patternMode&&
           mite::displayPage(nav.state(),peripherals)==mite::Page::Settings&&
           settingsList.page()==SettingsPage::Bluetooth&&bleOwner.view().challenge)){
        settingsConfirm.cancel();forceFull=true;
      }
#endif''')
    # Consume only after panel ACK, all asynchronous status updates and mode
    # application. The actual action dispatcher rechecks stable frame and all
    # original security guards. A different logical view or chord cancels.
    edit('    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){', '''    if(settingsConfirm.pending()){
      if(renderFault||panel.fault()||patternMode||sleep.menuBackChord()||
#ifdef WATCHY_BLE_RUNTIME
         privateFrames.erasePending()||
#endif
         mite::displayPage(nav.state(),peripherals)!=mite::Page::Settings)settingsConfirm.cancel();
      else if(settingsConfirm.consume(settingsList,settingsData(),
           settingsKeyAllowed(1,dirty,panel.busy(),drawnRevision,completedRevision)&&!pendingPartial,millis()))
         action(1);
    }
    if(!renderFault&&!panel.fault()&&!panel.busy()&&dirty&&esp_timer_get_time()>=nextDraw){''')
    path.write_text(text)
