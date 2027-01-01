from pathlib import Path
import sys
r=Path(sys.argv[1])/'Zhiyu';s=(r/'Zhiyu.ino').read_text(encoding='utf8');c=(r/'src/nimble_ancs.cpp').read_text(encoding='utf8');b=(r/'ble_runtime.hpp').read_text(encoding='utf8');sleep=(r/'sleep_runtime.hpp').read_text(encoding='utf8')
assert 'bleOwner.setPhoneTimeAllowed(phoneClockAllowed);' in s
assert 'if(phoneClockAllowed&&bleOwner.takePhoneTime(phoneSample))' in s
assert '!timingOwner.running()&&!timingOwner.watching()&&!timingOwner.armed()' in s
assert 'watchyAudioLease.owner()==watchy_audio::Owner::None&&!recorder.inhibitsSleep()' in s
assert 'sleep.setEpoch(corrected,"iphone-cts")' in s and 'source_=source;' in sleep
assert 'ble_gattc_disc_svc_by_uuid(conn_,&kCts.u' in c and 'ctsTimeHandle_,onCtsRead' in c and 'ctsZoneHandle_,onCtsRead' in c
assert 'ctsAllowed_&&!operationPending_&&!closing_&&session_.state()==State::Ready&&!session_.inbox().busy()' in c
assert '!memcmp' in c or '!std::memcmp(a.ctsZone_,b,2)' in c
assert 'ctsDisabled_=true;phoneTime_={};session_.failLink' in c
assert 'notificationLink.fresh(t.link)' in b and 't.link!=view_.linkGeneration' in b and 'xQueueReset(timeFrames)' in b
assert 'pairing->setPhoneTimeAllowed(phoneTimeAllowed.load());' in b
assert 'session_.state()!=State::Ready||uint32_t(millis()-s.ms)>5000u' in c
print('PASS production CTS single-owner/ANCS arbitration, trust and session generations, RTC and activity guards')
