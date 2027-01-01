"""Static checks against actual stage_v013 output for Settings family and safe confirm."""
from pathlib import Path
import sys
s=(Path(sys.argv[1])/'Zhiyu/Zhiyu.ino').read_text()
def once(x):
    assert s.count(x)==1,x
    return s.index(x)
assert once('uint8_t(page),subpage,page==mite::Page::Settings?D67ViewFamily::Settings:D67ViewFamily::None')
assert once('if(page==mite::Page::Settings)subpage=uint8_t(settingsList.page());')
assert once('if(mask!=1)settingsConfirm.cancel();')<once('settingsConfirm.request(settingsList,data,ready,millis())')
assert once('if(mask==1&&privateFrames.erasePending()){settingsConfirm.cancel();return;}')<once('settingsConfirm.request(settingsList,data,ready,millis())')
assert 'visibleBleToken==bv.token&&!dirty&&completedRevision==drawnRevision&&!panel.busy()' in s
key_dispatch='pickerKey(physicalMask);' if 'pickerKey(physicalMask);' in s else 'action(physicalMask);'
if key_dispatch.startswith('pickerKey'):
    assert 'if(e==FacePicker::Event::Pass)action(key);' in s and 'case E::Tap:action(2);' in s
assert once('if(privateFrames.requestErase(')<once(key_dispatch)
assert 'settingsConfirm.cancel();dirty=forceFull=true;' in s[s.index('if(privateFrames.requestErase('):s.index(key_dispatch)]
assert once('panel.tick();')<once('settingsConfirm.consume(settingsList,settingsData(),')<once('if(privateFrames.requestPasskeyDeparture(')<once('panel.request(frame.data,forceFull,edges,refreshView())')
assert 'privateFrames.erasePending()||' in s
assert 'settingsConfirm.cancel();forceFull=true;' in s
assert once('settingsConfirm.cancel();settingsList.reset();')
assert once('D67 ACK unchanged scope=%u view=%u subpage=%u family=%u')
print('PASS exact staged Settings identity/family, coalesced async ACK dispatch, privacy cancellation and original visible BLE token gate.')
