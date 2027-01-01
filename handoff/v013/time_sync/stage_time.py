"""Isolated daily BLE time overlay: native CTS, host task only, optional failures."""
from pathlib import Path
import shutil

def install(work):
    work=Path(work);d=work/'Zhiyu';src=d/'src'
    shutil.copyfile(Path(__file__).with_name('phone_time.hpp'),d/'phone_time.hpp')
    def patch(rel,a,b):
        path=d/rel;t=path.read_text(encoding='utf8')
        if t.count(a)!=1:raise ValueError(f'CTS staging drift {rel}: {t.count(a)} {a[:90]}')
        path.write_text(t.replace(a,b),encoding='utf8')
    h='src/nimble_ancs.hpp';cpp='src/nimble_ancs.cpp'
    patch(h,'#include "ancs_transport.hpp"','#include "ancs_transport.hpp"\n#include "phone_time.hpp"')
    patch(h,'    bool takeAlert(){return session_.takeAlert();}', '''    bool takeAlert(){return session_.takeAlert();}
    bool takePhoneTime(lab::PhoneTimeSample& out);
    bool phoneTimeBusy()const{return ctsInFlight_;}
    void setPhoneTimeAllowed(bool allowed){ctsAllowed_=allowed;}
    void retryPhoneTime();''')
    patch(h,'    Span* last_=nullptr;', '''    Span* last_=nullptr;
    // The optional CTS procedure owns the same ATT slot as ANCS. Each completed
    // step yields to the notification queue, and no extra host thread exists.
    enum class Cts:uint8_t{Idle,Service,Chars,ZoneBefore,Current,ZoneAfter};
    Cts cts_=Cts::Idle;
    bool ctsInFlight_=false,ctsDisabled_=false,ctsDue_=true,ctsAllowed_=false;
    uint8_t ctsFailures_=0,ctsZone_[2]{},ctsCurrent_[10]{};
    uint16_t ctsStart_=0,ctsEnd_=0,ctsTimeHandle_=0,ctsZoneHandle_=0;
    uint32_t ctsStarted_=0,ctsOpStarted_=0,ctsLast_=0,ctsInterval_=0,ctsTimeMs_=0;
    lab::PhoneTimeSample phoneTime_{};
    void ctsReset();
    void ctsFinish(bool success);
    void ctsPoll();
    bool ctsCallback(uint16_t conn);
    static int onCtsService(uint16_t,const ble_gatt_error*,const ble_gatt_svc*,void*);
    static int onCtsChr(uint16_t,const ble_gatt_error*,const ble_gatt_chr*,void*);
    static int onCtsRead(uint16_t,const ble_gatt_error*,ble_gatt_attr*,void*);''')
    patch(cpp,'const ble_uuid16_t kCccd=BLE_UUID16_INIT(0x2902);','''const ble_uuid16_t kCccd=BLE_UUID16_INIT(0x2902);
const ble_uuid16_t kCts=BLE_UUID16_INIT(0x1805);
const ble_uuid16_t kCurrentTime=BLE_UUID16_INIT(0x2a2b);
const ble_uuid16_t kLocalTime=BLE_UUID16_INIT(0x2a0f);''')
    patch(cpp,'    identity_=identity;if(!secure(conn)){identity_={};return false;}conn_=conn;', '''    identity_=identity;if(!secure(conn)){identity_={};return false;}conn_=conn;
    ctsReset();''')
    patch(cpp,'    identity_={};conn_=none;last_=nullptr;','    phoneTime_={};identity_={};conn_=none;last_=nullptr;')
    patch(cpp,'    if(e!=opEpoch_||conn_==none||closing_)return;', '    if(e!=opEpoch_||conn_==none||closing_)return;phoneTime_={};')
    patch(cpp,'    if(!operationPending_){conn_=none;closing_=false;identity_={};stage_=Discovery::None;last_=nullptr;}', '''    if(!operationPending_){conn_=none;closing_=false;identity_={};stage_=Discovery::None;last_=nullptr;ctsReset();}''')
    patch(cpp,'if(e.type==BLE_GAP_EVENT_DISCONNECT&&e.disconnect.conn.conn_handle==conn_){closing_=true;','if(e.type==BLE_GAP_EVENT_DISCONNECT&&e.disconnect.conn.conn_handle==conn_){phoneTime_={};closing_=true;')
    patch(cpp,'    if(!secure(conn_)){session_.securityLost(opEpoch_);return;}session_.poll(millis());','''    if(!secure(conn_)){phoneTime_={};session_.securityLost(opEpoch_);return;}
    if(ctsInFlight_){
      // An actual wedged ATT request cannot be detached safely. Disconnect and
      // use existing reconnect/drain policy; disable CTS for this BLE owner so
      // an incompatible handset cannot produce a repeated reconnect loop.
      if(uint32_t(millis()-ctsOpStarted_)>=8000u){ctsDisabled_=true;phoneTime_={};session_.failLink(opEpoch_);}
      return;
    }
    session_.poll(millis());
    if(ctsAllowed_&&!operationPending_&&!closing_&&session_.state()==State::Ready&&!session_.inbox().busy())ctsPoll();''')
    # Definitions stay in the already built nimble_ancs translation unit.
    code=Path(__file__).with_name('cts_impl.inc').read_text(encoding='utf8')
    patch(cpp,'void NimbleAncs::poll(){',code+'\nvoid NimbleAncs::poll(){')
    patch('src/nimble_pairing.hpp','    bool takeAlert(){return notifications()!=nullptr&&ancs_.takeAlert();}','''    bool takeAlert(){return notifications()!=nullptr&&ancs_.takeAlert();}
    bool takePhoneTime(lab::PhoneTimeSample& out){return notifications()!=nullptr&&ancs_.takePhoneTime(out);}
    bool phoneTimeBusy()const{return ancs_.phoneTimeBusy();}
    void setPhoneTimeAllowed(bool allowed){ancs_.setPhoneTimeAllowed(allowed);}
    void retryPhoneTime(){ancs_.retryPhoneTime();}''')
    b='ble_runtime.hpp'
    patch(b,'  static inline QueueHandle_t requests=nullptr,views=nullptr;', '''  struct PhoneTimeEnvelope{uint32_t link=0;lab::PhoneTimeSample sample{};};
  static inline QueueHandle_t requests=nullptr,views=nullptr,timeFrames=nullptr;
  static inline std::atomic<bool> phoneTimeAllowed{false},phoneTimeRetry{false};''')
    patch(b,'    publish();\n    // BLE callbacks continue','''    if(timeFrames&&pairing&&!hostLost.load()&&linkReady()){
        PhoneTimeEnvelope t{};t.link=notificationLink.current();
        if(pairing->takePhoneTime(t.sample)&&notificationLink.fresh(t.link))xQueueOverwrite(timeFrames,&t);
      }
    publish();
    // BLE callbacks continue''')
    patch(b,'      pairing->poll();','      pairing->setPhoneTimeAllowed(phoneTimeAllowed.load());\n      if(phoneTimeRetry.exchange(false))pairing->retryPhoneTime();\n      pairing->poll();')
    patch(b,'    hostIdle=inbox&&!inbox->busy();','    hostIdle=inbox&&!inbox->busy()&&!pairing->phoneTimeBusy();')
    patch(b,'    if(!requests||!views)return false;', '''    if(!timeFrames)timeFrames=xQueueCreate(1,sizeof(PhoneTimeEnvelope));
    if(!requests||!views||!timeFrames)return false;
    xQueueReset(timeFrames);phoneTimeAllowed=false;phoneTimeRetry=false;''')
    patch(b,'  bool observationKnown()const{return !unsafe&&(!started||sync.load());}', '''  void setPhoneTimeAllowed(bool allowed){phoneTimeAllowed=allowed;}
  void requestPhoneTimeRetry(){phoneTimeRetry=true;}
  bool takePhoneTime(lab::PhoneTimeSample& sample){
    if(!timeFrames)return false;
    PhoneTimeEnvelope t{};if(xQueueReceive(timeFrames,&t,0)!=pdTRUE)return false;
    if(!wanted||unsafe||!view_.ready||!notificationLink.fresh(t.link)||t.link!=view_.linkGeneration)return false;
    sample=t.sample;return true;
  }
  bool observationKnown()const{return !unsafe&&(!started||sync.load());}''')
    patch(b,'    invalidatePreview();wanted=false;view_.enabled=false;','    if(timeFrames)xQueueReset(timeFrames);invalidatePreview();wanted=false;view_.enabled=false;')
    # Call from UI owner only. Stable RTC and display refresh are already centralized.
    patch('sleep_runtime.hpp','  bool setEpoch(uint64_t e) {','  bool setEpoch(uint64_t e,const char* source="explicit") {')
    patch('sleep_runtime.hpp','syncEpoch_=e; source_="explicit";','syncEpoch_=e; source_=source;')
    patch('Zhiyu.ino','  const uint64_t epoch=sleep.epoch();','''  // The phone is the already approved, strongly bonded ANCS peer. Do not
  // step wall time during a safety overlay, running timer or armed alarm.
  lab::PhoneTimeSample phoneSample{};
  const bool phoneClockAllowed=enabled&&!renderFault&&!panel.fault()&&!patternMode&&!panel.busy()&&
        nav.state().page==mite::Page::Home&&!sleep.menuBackChord()&&!facePicker.busy()&&
        watchyAudioLease.owner()==watchy_audio::Owner::None&&!recorder.inhibitsSleep()&&
        !timingOwner.running()&&!timingOwner.watching()&&!timingOwner.armed()&&
        timingOwner.event()==timing::Event::None&&!healthRuntime.awakeRequired()&&!stepRuntime.awakeRequired();
  bleOwner.setPhoneTimeAllowed(phoneClockAllowed);
  if(phoneClockAllowed&&bleOwner.takePhoneTime(phoneSample)){
    uint64_t corrected=0;
    const auto correction=lab::phoneCorrection(phoneSample,millis(),sleep.epoch(),phoneClockAllowed,corrected);
    if(correction==lab::PhoneCorrection::Set&&sleep.setEpoch(corrected,"iphone-cts")){
      dirty=true;Serial.println("BLE CTS clock synchronized");
    }else if(correction==lab::PhoneCorrection::AlreadyClose)Serial.println("BLE CTS clock already close");
    else {if(uint32_t(millis()-phoneSample.ms)>5000u)bleOwner.requestPhoneTimeRetry();Serial.println("BLE CTS correction deferred or rejected");}
  }
  const uint64_t epoch=sleep.epoch();''')
