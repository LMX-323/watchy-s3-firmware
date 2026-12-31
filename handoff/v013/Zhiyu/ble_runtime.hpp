#pragma once
#include <Arduino.h>
#include <atomic>
#include <new>
#include "portable/firmware_core.hpp"
#include "nimble_pairing.hpp"
#include "ble_reconnect.hpp"
extern "C" {
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nimble/nimble_npl.h"
#include "host/ble_store.h"
#include "host/ble_hs.h"
#include "host/ble_hs_id.h"
#include "host/util/util.h"
}
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <cstring>
namespace lab {
using watchy_pairing::NimblePairing; using watchy_pairing::Mode; using watchy_pairing::noConnection; using PairingState=watchy_pairing::State;
// Bounded, volatile secure connection key store. No SDK NVS store initializer.
// Only one approved peer; two transient entries tolerate failed enrollment without eviction.
class BleRamStore {
  struct Slot{int type;union ble_store_value value;};
  static inline Slot slots[12]{};
  static bool same(const ble_addr_t&a,const ble_addr_t&b){return a.type==b.type&&!memcmp(a.val,b.val,6);}
  static bool any(const ble_addr_t&a){const ble_addr_t zero{};return same(a,zero);}
  static unsigned index(int t,const union ble_store_key&k){
    switch(t){
      case BLE_STORE_OBJ_TYPE_OUR_SEC:case BLE_STORE_OBJ_TYPE_PEER_SEC:return k.sec.idx;
      case BLE_STORE_OBJ_TYPE_LOCAL_IRK:return k.local_irk.idx;
      case BLE_STORE_OBJ_TYPE_PEER_ADDR:return k.rpa_rec.idx;
      case BLE_STORE_OBJ_TYPE_CCCD:return k.cccd.idx;
      case BLE_STORE_OBJ_TYPE_CSFC:return k.csfc.idx;
      default:return 0;
    }
  }
  static bool match(const Slot&p,int t,const union ble_store_key&k){
    if(p.type!=t)return false;
    switch(t){
      case BLE_STORE_OBJ_TYPE_OUR_SEC:case BLE_STORE_OBJ_TYPE_PEER_SEC:return any(k.sec.peer_addr)||same(k.sec.peer_addr,p.value.sec.peer_addr);
      case BLE_STORE_OBJ_TYPE_LOCAL_IRK:return any(k.local_irk.addr)||same(k.local_irk.addr,p.value.local_irk.addr);
      case BLE_STORE_OBJ_TYPE_PEER_ADDR:return any(k.rpa_rec.peer_rpa_addr)||same(k.rpa_rec.peer_rpa_addr,p.value.rpa_rec.peer_rpa_addr);
      case BLE_STORE_OBJ_TYPE_CCCD:return (any(k.cccd.peer_addr)||same(k.cccd.peer_addr,p.value.cccd.peer_addr))&&(!k.cccd.chr_val_handle||k.cccd.chr_val_handle==p.value.cccd.chr_val_handle);
      case BLE_STORE_OBJ_TYPE_CSFC:return any(k.csfc.peer_addr)||same(k.csfc.peer_addr,p.value.csfc.peer_addr);
      default:return false;
    }
  }
  static bool keyFor(int t,const union ble_store_value&v,union ble_store_key&k){
    switch(t){
      case BLE_STORE_OBJ_TYPE_OUR_SEC:case BLE_STORE_OBJ_TYPE_PEER_SEC:k.sec.peer_addr=v.sec.peer_addr;return true;
      case BLE_STORE_OBJ_TYPE_LOCAL_IRK:k.local_irk.addr=v.local_irk.addr;return true;
      case BLE_STORE_OBJ_TYPE_PEER_ADDR:k.rpa_rec.peer_rpa_addr=v.rpa_rec.peer_rpa_addr;return true;
      case BLE_STORE_OBJ_TYPE_CCCD:k.cccd.peer_addr=v.cccd.peer_addr;k.cccd.chr_val_handle=v.cccd.chr_val_handle;return true;
      case BLE_STORE_OBJ_TYPE_CSFC:k.csfc.peer_addr=v.csfc.peer_addr;return true;
      default:return false;
    }
  }
  static void wipe(Slot& p){volatile unsigned char*b=reinterpret_cast<volatile unsigned char*>(&p);for(size_t z=0;z<sizeof(Slot);++z)b[z]=0;}
  static int read(int t,const union ble_store_key*k,union ble_store_value*v){
    unsigned i=0;for(auto&p:slots)if(match(p,t,*k)&&i++==index(t,*k)){*v=p.value;return 0;}
    return BLE_HS_ENOENT;
  }
  static int write(int t,const union ble_store_value*v){
    union ble_store_key k{};if(!keyFor(t,*v,k))return BLE_HS_ESTORE_CAP;
    for(auto&p:slots)if(match(p,t,k)){p.value=*v;return 0;}
    for(auto&p:slots)if(!p.type){p.value=*v;p.type=t;return 0;}
    return BLE_HS_ESTORE_CAP;
  }
  static int del(int t,const union ble_store_key*k){
    unsigned i=0;for(auto&p:slots)if(match(p,t,*k)&&i++==index(t,*k)){wipe(p);return 0;}
    return BLE_HS_ENOENT;
  }
public:
  static void clear(){for(auto&p:slots)wipe(p);}
  static void configure(){ble_hs_cfg.store_read_cb=read;ble_hs_cfg.store_write_cb=write;ble_hs_cfg.store_delete_cb=del;}
};

struct BleView {
  bool enabled=false,ready=false,challenge=false,trusted=false,fault=false;
  uint32_t token=0,number=0,serial=0,previewGeneration=0,linkGeneration=0;
  uint8_t phase=0,count=0,reconnectAttempts=0,reconnectReason=0;bool overflow=false;
  watchy::Notification notes[watchy::NotificationCapacity]{};
};
#ifdef WATCHY_SHORTCUT_SYNC
static_assert(sizeof(watchy_bridge::Ancs)<=4096,"ANCS + isolated shortcut packet/response budget");
struct ShortcutEnvelope{uint32_t generation=0,link=0;lab::ShortcutPacket data{};};
#else
static_assert(sizeof(watchy_bridge::Ancs)<=2700,"expanded 8-entry ANCS memory budget");
#endif
static_assert(sizeof(watchy_bridge::Note)<=248,"notification record budget");
static_assert(sizeof(watchy_bridge::TaskInbox)<256,"existing agent inbox budget");
static_assert(sizeof(BleView)<=2304,"BLE snapshot queue/stack budget");
class BleRuntime {
  enum class CommandKind:uint8_t {Start,Cancel,Accept,Reject,Forget};
  struct Command {CommandKind kind;uint32_t token;};
  static inline NimblePairing* pairing=nullptr;
  alignas(NimblePairing) static inline uint8_t memory[sizeof(NimblePairing)]{};
  static inline struct ble_npl_callout ticker{};
  static inline QueueHandle_t requests=nullptr,views=nullptr;
  static inline std::atomic<bool> ran=false,sync=false,hostLost=false,quiescent=false,hostIdle=false;
  bool started=false,unsafe=false,wanted=false;
  uint32_t startedAt=0;
  BleView view_{};
  static inline bool hostWanted=false,beginPending=false;
  static inline uint32_t serial=0,appliedPreview=0;
  // UI owns the requested generation; host owns transport and publishes the applied generation.
  // Every toggle invalidates the preceding content, including an off/on within one host tick.
  static inline BleStopLatch stopRequest{}; // out-of-band, cannot be dropped by a full command queue
  static inline std::atomic<uint32_t> previewRequest{1}; // user permits local preview by default, only after authentication
  static inline bool hostReady=false;
  static inline BleLinkEpoch notificationLink{};
  static inline BleReconnect reconnect{};
  static inline uint32_t lastBoxSerial=0;
  static inline bool havePublished=false;
  static inline BleView hostScratch{};
#ifdef WATCHY_SHORTCUT_SYNC
  static inline QueueHandle_t shortcutFrames=nullptr;
  static inline std::atomic<uint32_t> shortcutRequest{lab::ShortcutWeatherPermission},shortcutLink{0};
  static inline uint32_t appliedShortcut=0;
  static inline bool hostShortcutReady=false;
  static inline ShortcutEnvelope shortcutScratch{};
  // Host task only. New session/consent invalidates any in-flight request and
  // pending queue; link counter lets UI erase data even if it missed a down view.
  static void shortcutGate(){
    const auto request=shortcutRequest.load();
    const bool ready=pairing&&!hostLost.load()&&hostWanted&&!stopRequest.pending()&&pairing->notifications()!=nullptr;
    if(request==appliedShortcut&&ready==hostShortcutReady)return;
    if(pairing)pairing->setShortcut(0);
    if(ready!=hostShortcutReady)shortcutLink.fetch_add(1u);
    hostShortcutReady=ready;appliedShortcut=request;
    xQueueReset(shortcutFrames);shortcutScratch={};
    if(ready&&(request&lab::ShortcutAllPermissions))pairing->setShortcut(uint8_t(request&lab::ShortcutAllPermissions));
  }
#endif
  static void clearText(BleView& v){for(auto& n:v.notes)memset(n.text,0,sizeof n.text);}
  static void clearStateText(watchy::State& state){for(auto& n:state.notifications)memset(n.text,0,sizeof n.text);}
  void invalidatePreview(){previewRequest.fetch_add(2u);clearText(view_);}
  static bool linkReady(){return pairing&&!hostLost.load()&&hostWanted&&!stopRequest.pending()&&pairing->notifications()!=nullptr;}
  static void previewGate(){
    const uint32_t requestedPreview=previewRequest.load();
    const bool ready=linkReady();
    notificationLink.observe(ready);
    if(requestedPreview!=appliedPreview||hostReady!=ready){
      pairing->setPreview(false);
      appliedPreview=requestedPreview;hostReady=ready;
      if(ready&&(requestedPreview&1u))pairing->setPreview(true);
    }
  }
  static uint8_t phase(PairingState s){return static_cast<uint8_t>(s);}
  static void publish(){
    const auto* box=linkReady()?
      &pairing->notifications()->inbox():nullptr;
    const bool fault=!pairing||hostLost.load();
    const auto p=fault?PairingState::Off:pairing->policy().state();
    const bool trusted=!fault&&pairing->policy().trusted().valid();
    const auto ch=fault?watchy_pairing::Challenge{}:pairing->policy().challenge();
    const uint32_t boxSerial=box?box->changeSerial():0;
    const auto& old=hostScratch;
    // The host only copies notification payloads when an actual observation
    // changes, replacing the previous 10Hz full-cache queue overwrite.
    if(havePublished&&old.enabled==hostWanted&&old.fault==fault&&old.ready==(box!=nullptr)&&
       old.phase==phase(p)&&old.reconnectAttempts==reconnect.attempts()&&old.reconnectReason==uint8_t(reconnect.reason())&&old.trusted==trusted&&old.challenge==ch.visible&&old.token==ch.token&&
       old.number==ch.number&&old.previewGeneration==appliedPreview&&old.linkGeneration==notificationLink.current()&&lastBoxSerial==boxSerial)return;
    auto& v=hostScratch;std::memset(static_cast<void*>(&v),0,sizeof v);v.enabled=hostWanted;v.serial=++serial;v.previewGeneration=appliedPreview;
    v.linkGeneration=notificationLink.current();v.reconnectAttempts=reconnect.attempts();v.reconnectReason=uint8_t(reconnect.reason());v.fault=fault;v.phase=phase(p);v.trusted=trusted;v.challenge=ch.visible;v.token=ch.token;v.number=ch.number;
    if(box){
      v.ready=true;v.overflow=box->truncated()&&box->count()>=watchy::NotificationCapacity;
      for(size_t i=0;i<watchy::NotificationCapacity&&i<box->count();++i){watchy_bridge::Note n{};if(!box->get(i,n))continue;
        auto& o=v.notes[v.count++];o.uid=n.uid;o.timestamp=n.unixSeconds;
        o.app=n.app==watchy_bridge::App::WeChat?watchy::NotificationApp::WeChat:
          n.app==watchy_bridge::App::QQ?watchy::NotificationApp::QQ:watchy::NotificationApp::ChatGPT;
        if((appliedPreview&1u)&&previewRequest.load()==appliedPreview)memcpy(o.text,n.text,sizeof o.text);
      }
    }
    lastBoxSerial=boxSerial;havePublished=true;xQueueOverwrite(views,&v);
  }
  static void resetCb(int){
    hostIdle=false;hostLost=true;sync=false;hostWanted=false;beginPending=false;reconnect.reset();notificationLink.invalidate();
    // Callback executes on the host task. No GAP calls after reset; scrub
    // transport and volatile security slots while the controller is untrusted.
    if(pairing)pairing->hostReset();
#ifdef WATCHY_SHORTCUT_SYNC
    hostShortcutReady=false;shortcutLink.fetch_add(1u);
    xQueueReset(shortcutFrames);shortcutScratch={};
#endif
    BleRamStore::clear();publish();
  }
  static void onSync(){
    if(hostLost.load())return;
    if(ble_hs_util_ensure_addr(0)!=0){hostLost=true;publish();return;}
    sync=true;
  }
  static void onTick(struct ble_npl_event*){
    if(!hostLost.load()&&sync.load()){
      const uint8_t requestedStop=stopRequest.take();
      if(requestedStop){
        hostWanted=false;beginPending=false;reconnect.reset();
        if(requestedStop&2u)pairing->revoke(true);else pairing->cancel();
      }
      Command c;while(xQueueReceive(requests,&c,0)==pdTRUE){
        if(requestedStop||stopRequest.pending())continue; // stale accept/start cannot overtake stop
        switch(c.kind){
          case CommandKind::Start:hostWanted=true;beginPending=true;reconnect.reset();break;
          case CommandKind::Cancel:hostWanted=false;beginPending=false;reconnect.reset();pairing->cancel();break;
          case CommandKind::Forget:hostWanted=false;beginPending=false;reconnect.reset();pairing->revoke(true);break;
          case CommandKind::Accept:pairing->answerLocal(c.token,true,true);break;
          case CommandKind::Reject:pairing->answerLocal(c.token,false,true);break;
        }
      }
      previewGate();
#ifdef WATCHY_SHORTCUT_SYNC
      shortcutGate();
#endif
      pairing->poll();
      previewGate(); // catch ANCS failure or Ready reached during this poll
#ifdef WATCHY_SHORTCUT_SYNC
      shortcutGate();
      if(hostShortcutReady&&(appliedShortcut&lab::ShortcutAllPermissions)&&!stopRequest.pending()&&
        shortcutRequest.load()==appliedShortcut&&pairing->takeShortcut(shortcutScratch.data)){
        shortcutScratch.generation=appliedShortcut;shortcutScratch.link=shortcutLink.load();
        if(lab::shortcutKindAllowed(uint8_t(appliedShortcut&lab::ShortcutAllPermissions),shortcutScratch.data.kind))
          (void)xQueueSend(shortcutFrames,&shortcutScratch,0); // bounded drop, no retry/wake
        shortcutScratch={};
      }
#endif
      if(beginPending&&!stopRequest.pending()&&(pairing->policy().state()==PairingState::Off||pairing->policy().state()==PairingState::Cooldown)){
        bool known=pairing->policy().trusted().valid();
        // Initial attempt is physically authorized once, not an automatic
        // enrollment loop if advertising or pairing fails.
        beginPending=false;
        if(!pairing->begin(known?Mode::Reconnect:Mode::Enroll,true))hostWanted=false;
      }
      const auto s=pairing->policy().state();
      if(!beginPending&&hostWanted&&!stopRequest.pending()){
        const bool settled=s==PairingState::Off&&pairing->safeToStop()&&!ble_gap_adv_active();
        auto action=reconnect.observe(millis(),true,pairing->policy().trusted().valid(),pairing->notifications()!=nullptr,settled);
        if(action==BleReconnect::Action::Attempt){
          // A trusted RAM bond only. GAP still requires strong encryption,
          // exact identity, and Reject on any attempted re-pair challenge.
          (void)pairing->begin(Mode::Reconnect,true);
        }else if(action==BleReconnect::Action::Stop)hostWanted=false;
      }
      quiescent=!hostWanted&&!beginPending&&!ble_gap_adv_active()&&pairing->safeToStop();
    }
    publish();
    // BLE callbacks continue on the NimBLE task; reduce idle CPU polling
    // only when ANCS is authenticated Ready and has no queued/in-flight work.
    const auto* inbox=(pairing&&!hostLost.load()&&hostWanted&&pairing->notifications())?
      &pairing->notifications()->inbox():nullptr;
    hostIdle=inbox&&!inbox->busy();
    const uint32_t delayMs=hostIdle.load()?250u:100u;
    ble_npl_callout_reset(&ticker,ble_npl_time_ms_to_ticks32(delayMs));
  }
  static void hostTask(void*){
    ble_npl_callout_init(&ticker,nimble_port_get_dflt_eventq(),onTick,nullptr);
    ble_npl_callout_reset(&ticker,ble_npl_time_ms_to_ticks32(100));
    nimble_port_run();
    ble_npl_callout_stop(&ticker);
    ran=false;
    nimble_port_freertos_deinit();
  }
  bool post(CommandKind k,uint32_t t=0){Command c{k,t};return requests&&xQueueSend(requests,&c,0)==pdTRUE;}
public:
  const BleView& view()const{return view_;}
  bool awakeRequired()const{return started||unsafe;}
  bool requested()const{return wanted;}
  bool idlePoll()const{return started&&wanted&&!unsafe&&view_.ready&&notificationLink.fresh(view_.linkGeneration)&&hostIdle.load();}
  bool previewPreferred()const{return (previewRequest.load()&1u)!=0;}
  bool previewEnabled()const{return previewPreferred()&&wanted&&view_.ready&&notificationLink.fresh(view_.linkGeneration)&&!unsafe;}
  bool setPreview(bool enabled,watchy::State& state){
    const uint32_t old=previewRequest.load();
    previewRequest.store(((old+2u)&~1u)|(enabled?1u:0u));
    clearText(view_);clearStateText(state);
    return previewEnabled();
  }
#ifdef WATCHY_SHORTCUT_SYNC
  uint8_t shortcutPermissions()const{return uint8_t(shortcutRequest.load()&lab::ShortcutAllPermissions);}
  bool weatherPreferred()const{return (shortcutPermissions()&lab::ShortcutWeatherPermission)!=0;}
  bool privatePreferred()const{return (shortcutPermissions()&lab::ShortcutPrivatePermission)!=0;}
  bool shortcutReady()const{return shortcutPermissions()&&wanted&&view_.ready&&notificationLink.fresh(view_.linkGeneration)&&!unsafe;}
  bool weatherReady()const{return weatherPreferred()&&shortcutReady();}
  bool privateReady()const{return privatePreferred()&&shortcutReady();}
  uint32_t shortcutEpoch()const{return shortcutLink.load();}
  uint32_t shortcutGeneration()const{return shortcutRequest.load();}
  void setShortcutPermission(uint8_t flag,bool enabled){
    // Application/physical Settings task is the only writer.
    if(flag!=lab::ShortcutWeatherPermission&&flag!=lab::ShortcutPrivatePermission)return;
    const auto old=shortcutRequest.load();
    if(bool(old&flag)==enabled)return;
    shortcutRequest.store(lab::shortcutNextPermission(old,flag,enabled));
    if(shortcutFrames)xQueueReset(shortcutFrames);
  }
  void setWeather(bool enabled){setShortcutPermission(lab::ShortcutWeatherPermission,enabled);}
  void setPrivate(bool enabled){setShortcutPermission(lab::ShortcutPrivatePermission,enabled);}
  bool shortcutPending()const{return shortcutFrames&&shortcutReady()&&uxQueueMessagesWaiting(shortcutFrames);}
  bool takeShortcut(lab::ShortcutPacket& data){
    if(!shortcutFrames||!shortcutReady()||!uxQueueMessagesWaiting(shortcutFrames))return false;
    ShortcutEnvelope v;
    if(xQueueReceive(shortcutFrames,&v,0)!=pdTRUE)return false;
    if(v.generation!=shortcutRequest.load()||v.link!=shortcutLink.load()||!shortcutReady()||!lab::shortcutKindAllowed(shortcutPermissions(),v.data.kind))return false;
    data=v.data;return true;
  }
#endif
  bool observationKnown()const{return !unsafe&&(!started||sync.load());}
  bool radioOn()const{return started&&sync.load()&&!unsafe;}
  bool start(){
    if(unsafe||started)return false;
    if(!requests)requests=xQueueCreate(8,sizeof(Command));if(!views)views=xQueueCreate(1,sizeof(BleView));
    if(!requests||!views)return false;
#ifdef WATCHY_SHORTCUT_SYNC
    if(!shortcutFrames)shortcutFrames=xQueueCreate(4,sizeof(ShortcutEnvelope));
    if(!shortcutFrames)return false;
    xQueueReset(shortcutFrames);shortcutRequest.fetch_add(4u);shortcutLink.fetch_add(1u);
    appliedShortcut=shortcutRequest.load();hostShortcutReady=false;shortcutScratch={};
#endif
    xQueueReset(requests);xQueueReset(views);stopRequest.clear();view_={};hostScratch={};havePublished=false;lastBoxSerial=0;reconnect.reset();invalidatePreview();appliedPreview=previewRequest.load();hostReady=false;notificationLink.invalidate();hostLost=false;sync=false;quiescent=false;hostIdle=false;
    // If initialization fails, never assume the controller is stopped; remain awake until reboot.
    if(nimble_port_init()!=ESP_OK){unsafe=true;view_.fault=true;return false;}
    started=true;BleRamStore::clear();pairing=new(memory) NimblePairing();
    BleRamStore::configure();ble_hs_cfg.reset_cb=resetCb;ble_hs_cfg.sync_cb=onSync;
    if(!pairing->configureAfterInit(true)){unsafe=true;view_.fault=true;return false;}
    hostWanted=true;beginPending=true;wanted=true;startedAt=millis();ran=true;
    nimble_port_freertos_init(hostTask);
    return true;
  }
  bool answer(uint32_t t,bool yes){return wanted&&view_.challenge&&t==view_.token&&post(yes?CommandKind::Accept:CommandKind::Reject,t);}
  void stop(bool forget=false){
    invalidatePreview();wanted=false;view_.enabled=false;view_.ready=false;view_.challenge=false;view_.count=0;
    memset(view_.notes,0,sizeof(view_.notes));
#ifdef WATCHY_SHORTCUT_SYNC
    // Explicit stop/forget ends this RAM trust owner. Private consent must
    // not transfer to a later newly enrolled phone. Preserve the user's
    // current weather choice; same-owner automatic reconnect never calls stop.
    shortcutRequest.store(lab::shortcutNextPermission(shortcutRequest.load(),lab::ShortcutPrivatePermission,false));
    if(shortcutFrames)xQueueReset(shortcutFrames);
#endif
    if(started)stopRequest.request(forget);
  }
  bool tick(watchy::State& state){
    bool changed=false;
    if(started&&!sync.load()&&uint32_t(millis()-startedAt)>45000u){unsafe=true;wanted=false;view_.fault=true;
#ifdef WATCHY_SHORTCUT_SYNC
      setPrivate(false);
#endif
    }
    if(started&&uxQueueMessagesWaiting(views)){
      BleView v;
      if(xQueueReceive(views,&v,0)==pdTRUE){
      // Only the app task ever accesses the UI State.
      if(!wanted){v.enabled=v.ready=v.challenge=false;v.count=0;memset(v.notes,0,sizeof(v.notes));}
      if(!notificationLink.fresh(v.linkGeneration)){v.ready=v.challenge=v.overflow=false;v.count=0;memset(v.notes,0,sizeof(v.notes));}
      if((!v.ready||v.fault||v.linkGeneration!=view_.linkGeneration)&&view_.ready)invalidatePreview();
      if(!previewPreferred()||!v.ready||v.previewGeneration!=previewRequest.load())clearText(v);
      changed=view_.enabled!=v.enabled||view_.ready!=v.ready||view_.challenge!=v.challenge||view_.token!=v.token||
        view_.number!=v.number||view_.phase!=v.phase||view_.count!=v.count||view_.overflow!=v.overflow||view_.fault!=v.fault||view_.linkGeneration!=v.linkGeneration||
        memcmp(view_.notes,v.notes,sizeof(v.notes));
      // Report only bounded policy status on the application task, never on the
      // NimBLE callback task, and never include identities or payloads.
      if(v.reconnectReason&&v.reconnectReason!=view_.reconnectReason)
        Serial.printf("BLE automatic stop reason=%u attempts=%u\n",unsigned(v.reconnectReason),unsigned(v.reconnectAttempts));
      view_=v;
      if(!view_.enabled)wanted=false;
      if(view_.fault){wanted=false;unsafe=true;
#ifdef WATCHY_SHORTCUT_SYNC
        setPrivate(false);
#endif
      }
      }
    }
    if(started&&!unsafe&&!wanted&&quiescent.load()){
      // Stop only after finite advertisement ended and GAP connection drained; no BLE
      // APIs on UI task except official host/controller lifecycle calls.
      if(nimble_port_stop()==0){for(unsigned i=0;i<1000&&ran.load();++i)delay(1);
        if(ran.load()){unsafe=true;return changed;}
        if(nimble_port_deinit()==ESP_OK){started=false;pairing->~NimblePairing();pairing=nullptr;BleRamStore::clear();view_={};changed=true;
#ifdef WATCHY_SHORTCUT_SYNC
          // Automatic retry exhaustion also destroys the RAM owner, unlike
          // a transient same-bond reconnect. Never retain private consent.
          setPrivate(false);
#endif
        }
        else unsafe=true;
      }else unsafe=true;
    }
    // The queue can still hold an old Ready snapshot while the host is already
    // disconnected. Never retain old payload/cache when its transport epoch changed.
    if(view_.ready&&!notificationLink.fresh(view_.linkGeneration)){
      invalidatePreview();view_.ready=view_.overflow=false;view_.count=0;
      memset(view_.notes,0,sizeof(view_.notes));changed=true;
    }
    bool connected=wanted&&view_.ready&&notificationLink.fresh(view_.linkGeneration)&&!unsafe;

    if(state.bleConnected!=connected||state.bleDesired!=wanted||state.notificationCount!=(connected?view_.count:0)||state.notificationOverflow!=(connected&&view_.overflow))changed=true;
    state.bleConnected=connected;state.bleDesired=wanted;state.notificationCount=connected?view_.count:0;state.notificationOverflow=connected&&view_.overflow;
    if(changed){
      memset(state.notifications,0,sizeof(state.notifications));
      if(connected)memcpy(state.notifications,view_.notes,sizeof(state.notifications));
    }
    return changed;
  }
};
}
