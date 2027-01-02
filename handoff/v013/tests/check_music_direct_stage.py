from pathlib import Path
import sys
p=Path(sys.argv[1]);ino=(p/'Zhiyu/Zhiyu.ino').read_text(encoding='utf8');grid=(p/'dep_src/mite_dep/src/UI/AppPage.cpp').read_text(encoding='utf8');run=(p/'Zhiyu/music_runtime.hpp').read_text(encoding='utf8');card=(p/'Zhiyu/music_card.hpp').read_text(encoding='utf8')
assert 'app_icon_music, app_icon_gear' in grid and '\u97f3\u4e50' in grid and '"TF\u5361"' not in grid
assert 'musicRuntime.prepareEnter()' in ino and 'View::Hub' not in run
assert 'if(!WATCHY_MUSIC_HW_VERIFIED)' in run and 'if(!mounted_){enter(allow);return true;}' in run
assert 'host.deinit_p=sdmmc_host_deinit_slot' in card and 'cfg.format_if_mount_failed=false' in card
assert 'GPIO_NUM_40,GPIO_MODE_INPUT' in card and 'failed_=true' in card
assert 'musicRuntime.poll(musicBrowseAllowed(),musicAllowed(),!dirty' in ino
assert 'case E::Dismiss:case E::EntryDismiss:dirty=true' in ino
if 'batteryEstimateKnown' in ino:
    assert 'battery::storageBrowsePower(sleep.usbConnected(),state.batteryBarsKnown,state.batteryBars,state.batteryEstimateKnown,state.batteryEstimatePct,state.batteryEstimateSaturated)' in ino
    assert 'bool musicAllowed(){' in ino and '&&!ppgSchedule.interval()&&(sleep.usbConnected()||(state.batteryBarsKnown&&state.batteryBars>0))' in ino
assert 'state.batteryUsbHost=liveBatteryUsb' in ino and 'const bool liveBatteryUsb=sleep.usbConnected();' in ino
print('PASS direct Music grid/app, explicit navigation, independent audio gate, fixed slot cleanup, no formatting, popup dismissal')
