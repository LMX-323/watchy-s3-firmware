#pragma once
#include <Arduino.h>
#include <atomic>
#include <new>
#include "portable/firmware_core.hpp"
#include "nimble_pairing.hpp"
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
  uint32_t token=0,number=0,serial=0,previewGeneration=0;
  uint8_t phase=0,count=0;bool overflow=false;
  watchy::Notification notes[watchy::NotificationCapacity]{};
};
class BleRuntime {
  enum class CommandKind:uint8_t {Start,Cancel,Accept,Reject,Forget};
  struct Command {CommandKind kind;uint32_t token;};
  static inline NimblePairing* pairing=nullptr;
  alignas(NimblePairing) static inline uint8_t memory[sizeof(NimblePairing)]{};
  static inline struct ble_npl_callout ticker{};
  static inline QueueHandle_t requests=nullptr,views=nullptr;
  static inline std::atomic<bool> ran=false,sync=false,hostLost=false,quiescent=false;
  bool started=false,unsafe=false,wanted=false;
  uint32_t startedAt=0;
  BleView view_{};
  static inline bool hostWanted=false,beginPending=false;
  static inline uint32_t serial=0,appliedPreview=0;
  // UI owns the requested generation; host owns transport and publishes the applied generation.
  // Every toggle invalidates the preceding content, including an off/on within one host tick.
  static inline std::atomic<uint32_t> previewRequest{1}; // user permits local preview by default, only after authentication
  static inline bool hostReady=false;
  static inline BleView hostScratch{};
  static void clearText(BleView& v){for(auto& n:v.notes)memset(n.text,0,sizeof n.text);}
  static void clearStateText(watchy::State& state){for(auto& n:state.notifications)memset(n.text,0,sizeof n.text);}
  void invalidatePreview(){previewRequest.fetch_add(2u);clearText(view_);}
  static uint8_t phase(PairingState s){return static_cast<uint8_t>(s);}
  static void publish(){
    auto& v=hostScratch;v={};v.enabled=hostWanted;v.serial=++serial;v.previewGeneration=appliedPreview;
    if(pairing&&!hostLost.load()){
      auto& p=pairing->policy();v.phase=phase(p.state());v.trusted=p.trusted().valid();
      auto ch=p.challenge();v.challenge=ch.visible;v.token=ch.token;v.number=ch.number;
      if(hostWanted){if(auto*s=pairing->notifications()){
        v.ready=true;auto& box=s->inbox();v.overflow=box.truncated()&&box.count()>=watchy::NotificationCapacity;
        for(size_t i=0;i<watchy::NotificationCapacity&&i<box.count();++i){watchy_bridge::Note n{};if(!box.get(i,n))continue;
          auto& o=v.notes[v.count++];o.uid=n.uid;o.timestamp=n.unixSeconds;
          o.app=n.app==watchy_bridge::App::WeChat?watchy::NotificationApp::WeChat:
            n.app==watchy_bridge::App::QQ?watchy::NotificationApp::QQ:watchy::NotificationApp::ChatGPT;
          if((appliedPreview&1u)&&previewRequest.load()==appliedPreview)memcpy(o.text,n.text,sizeof o.text);
        }
      }}
    }else v.fault=true;
    xQueueOverwrite(views,&v);
  }
  static void resetCb(int){hostLost=true;sync=false;hostWanted=false;beginPending=false;publish();}
  static void onSync(){
    if(hostLost.load())return;
    if(ble_hs_util_ensure_addr(0)!=0){hostLost=true;publish();return;}
    sync=true;
  }
  static void onTick(struct ble_npl_event*){
    if(!hostLost.load()&&sync.load()){
      Command c;while(xQueueReceive(requests,&c,0)==pdTRUE){
        switch(c.kind){
          case CommandKind::Start:hostWanted=true;beginPending=true;break;
          case CommandKind::Cancel:hostWanted=false;beginPending=false;pairing->cancel();break;
          case CommandKind::Forget:hostWanted=false;beginPending=false;pairing->revoke(true);break;
          case CommandKind::Accept:pairing->answerLocal(c.token,true,true);break;
          case CommandKind::Reject:pairing->answerLocal(c.token,false,true);break;
        }
      }
      const uint32_t requestedPreview=previewRequest.load();
      const bool ready=hostWanted&&pairing->notifications()!=nullptr;
      if(requestedPreview!=appliedPreview||hostReady!=ready){
        pairing->setPreview(false);
        appliedPreview=requestedPreview;hostReady=ready;
        if(ready&&(requestedPreview&1u))pairing->setPreview(true);
      }
      pairing->poll();
      if(beginPending&&(pairing->policy().state()==PairingState::Off||pairing->policy().state()==PairingState::Cooldown)){
        bool known=pairing->policy().trusted().valid();
        if(pairing->begin(known?Mode::Reconnect:Mode::Enroll,true))beginPending=false;
        else if(pairing->policy().state()==PairingState::Off){beginPending=false;hostWanted=false;}
      }
      const auto s=pairing->policy().state();
      if(!beginPending&&(s==PairingState::Off||s==PairingState::Cooldown))hostWanted=false;
      quiescent=!hostWanted&&!beginPending&&!ble_gap_adv_active()&&pairing->safeToStop();
    }
    publish();
    ble_npl_callout_reset(&ticker,ble_npl_time_ms_to_ticks32(100));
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
  bool previewPreferred()const{return (previewRequest.load()&1u)!=0;}
  bool previewEnabled()const{return previewPreferred()&&wanted&&view_.ready&&!unsafe;}
  bool setPreview(bool enabled,watchy::State& state){
    const uint32_t old=previewRequest.load();
    previewRequest.store(((old+2u)&~1u)|(enabled?1u:0u));
    clearText(view_);clearStateText(state);
    return previewEnabled();
  }
  bool observationKnown()const{return !unsafe&&(!started||sync.load());}
  bool radioOn()const{return started&&sync.load()&&!unsafe;}
  bool start(){
    if(unsafe||started)return false;
    if(!requests)requests=xQueueCreate(8,sizeof(Command));if(!views)views=xQueueCreate(1,sizeof(BleView));
    if(!requests||!views)return false;
    xQueueReset(requests);xQueueReset(views);view_={};invalidatePreview();appliedPreview=previewRequest.load();hostReady=false;hostLost=false;sync=false;quiescent=false;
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
    if(started&&!post(forget?CommandKind::Forget:CommandKind::Cancel))unsafe=true;
  }
  bool tick(watchy::State& state){
    BleView v{};bool changed=false;
    if(started&&!sync.load()&&uint32_t(millis()-startedAt)>45000u){unsafe=true;wanted=false;view_.fault=true;}
    if(started&&xQueueReceive(views,&v,0)==pdTRUE){
      // Only the app task ever accesses the UI State.
      if(!wanted){v.enabled=v.ready=v.challenge=false;v.count=0;memset(v.notes,0,sizeof(v.notes));}
      if((!v.ready||v.fault)&&view_.ready)invalidatePreview();
      if(!previewPreferred()||!v.ready||v.previewGeneration!=previewRequest.load())clearText(v);
      changed=view_.enabled!=v.enabled||view_.ready!=v.ready||view_.challenge!=v.challenge||view_.token!=v.token||
        view_.number!=v.number||view_.phase!=v.phase||view_.count!=v.count||view_.overflow!=v.overflow||view_.fault!=v.fault||
        memcmp(view_.notes,v.notes,sizeof(v.notes));
      view_=v;
      if(!view_.enabled)wanted=false;
      if(view_.fault){wanted=false;unsafe=true;}
    }
    if(started&&!unsafe&&!wanted&&quiescent.load()){
      // Stop only after finite advertisement ended and GAP connection drained; no BLE
      // APIs on UI task except official host/controller lifecycle calls.
      if(nimble_port_stop()==0){for(unsigned i=0;i<1000&&ran.load();++i)delay(1);
        if(ran.load()){unsafe=true;return changed;}
        if(nimble_port_deinit()==ESP_OK){started=false;pairing->~NimblePairing();pairing=nullptr;BleRamStore::clear();view_={};changed=true;}
        else unsafe=true;
      }else unsafe=true;
    }
    bool connected=wanted&&view_.ready&&!unsafe;

    if(state.bleConnected!=connected||state.bleDesired!=wanted||state.notificationCount!=(connected?view_.count:0)||state.notificationOverflow!=(connected&&view_.overflow))changed=true;
    state.bleConnected=connected;state.bleDesired=wanted;state.notificationCount=connected?view_.count:0;state.notificationOverflow=connected&&view_.overflow;
    memset(state.notifications,0,sizeof(state.notifications));
    if(connected)memcpy(state.notifications,view_.notes,sizeof(state.notifications));
    return changed;
  }
};
}
