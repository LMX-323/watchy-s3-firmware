void NimbleAncs::ctsReset(){
    cts_=Cts::Idle;ctsInFlight_=false;ctsDue_=true;ctsFailures_=0;
    ctsStart_=ctsEnd_=ctsTimeHandle_=ctsZoneHandle_=0;ctsStarted_=ctsOpStarted_=ctsLast_=ctsInterval_=ctsTimeMs_=0;
    std::memset(ctsZone_,0,sizeof ctsZone_);std::memset(ctsCurrent_,0,sizeof ctsCurrent_);phoneTime_={};
    // ctsDisabled_ is intentionally sticky for a wedged ATT link until the
    // existing owner is stopped and restarted by the user, not a reconnect.
}
void NimbleAncs::retryPhoneTime(){if(cts_==Cts::Idle&&ctsInterval_>15000u){ctsInterval_=15000u;ctsLast_=millis();}}
void NimbleAncs::ctsFinish(bool success){
    operationPending_=ctsInFlight_=false;cts_=Cts::Idle;ctsDue_=false;ctsLast_=millis();
    if(success){ctsFailures_=0;ctsInterval_=1800000u;}
    else{phoneTime_={};if(ctsFailures_<2)++ctsFailures_;ctsInterval_=ctsFailures_==1?60000u:900000u;}
    std::memset(ctsZone_,0,sizeof ctsZone_);std::memset(ctsCurrent_,0,sizeof ctsCurrent_);
}
bool NimbleAncs::takePhoneTime(lab::PhoneTimeSample& out){
    if(!phoneTime_.utc)return false;
    const auto s=phoneTime_;phoneTime_={};
    if(closing_||!secure(conn_)||session_.state()!=State::Ready||uint32_t(millis()-s.ms)>5000u)return false;
    out=s;return true;
}
void NimbleAncs::ctsPoll(){
    if(ctsDisabled_||operationPending_||closing_||!secure(conn_)||session_.state()!=State::Ready)return;
    const uint32_t now=millis();
    if(cts_==Cts::Idle){
      if(!ctsDue_&&uint32_t(now-ctsLast_)<ctsInterval_)return;
      cts_=Cts::Service;ctsStarted_=now;ctsStart_=ctsEnd_=ctsTimeHandle_=ctsZoneHandle_=0;
    }
    if(uint32_t(now-ctsStarted_)>10000u){ctsFinish(false);return;}
    ctsInFlight_=operationPending_=true;ctsOpStarted_=now;int result=-1;
    switch(cts_){
      case Cts::Service:result=ble_gattc_disc_svc_by_uuid(conn_,&kCts.u,onCtsService,this);break;
      case Cts::Chars:result=ble_gattc_disc_all_chrs(conn_,ctsStart_,ctsEnd_,onCtsChr,this);break;
      case Cts::ZoneBefore:case Cts::ZoneAfter:result=ble_gattc_read(conn_,ctsZoneHandle_,onCtsRead,this);break;
      case Cts::Current:result=ble_gattc_read(conn_,ctsTimeHandle_,onCtsRead,this);break;
      default:break;
    }
    if(result!=0)ctsFinish(false); // optional missing/busy characteristic is not an ANCS fault
}
bool NimbleAncs::ctsCallback(uint16_t conn){
    if(hostLost_)return false;
    if(!ble_hs_synced()){hostLost();return false;}
    if(conn!=conn_||!operationPending_||!ctsInFlight_)return false;
    if(!closing_&&secure(conn)&&session_.state()==State::Ready)return true;
    ctsFinish(false);releaseConnectionIfSafe();return false;
}
int NimbleAncs::onCtsService(uint16_t conn,const ble_gatt_error* err,const ble_gatt_svc* svc,void* arg){
    auto& a=*static_cast<NimbleAncs*>(arg);if(!a.ctsCallback(conn))return BLE_HS_EAPP;
    if(a.cts_!=Cts::Service){a.ctsFinish(false);return BLE_HS_EAPP;}
    if(err&&err->status==BLE_HS_EDONE){
      if(!a.ctsStart_){a.ctsFinish(false);return 0;}
      a.ctsInFlight_=a.operationPending_=false;a.cts_=Cts::Chars;return 0;
    }
    if(!err||err->status||!svc||a.ctsStart_||!svc->start_handle||svc->end_handle<=svc->start_handle||!same(&svc->uuid.u,&kCts.u)){
      a.ctsFinish(false);return BLE_HS_EAPP;
    }
    a.ctsStart_=svc->start_handle;a.ctsEnd_=svc->end_handle;return 0;
}
int NimbleAncs::onCtsChr(uint16_t conn,const ble_gatt_error* err,const ble_gatt_chr* ch,void* arg){
    auto& a=*static_cast<NimbleAncs*>(arg);if(!a.ctsCallback(conn))return BLE_HS_EAPP;
    if(a.cts_!=Cts::Chars){a.ctsFinish(false);return BLE_HS_EAPP;}
    if(err&&err->status==BLE_HS_EDONE){
      if(!a.ctsTimeHandle_||!a.ctsZoneHandle_||a.ctsTimeHandle_==a.ctsZoneHandle_){a.ctsFinish(false);return 0;}
      a.ctsInFlight_=a.operationPending_=false;a.cts_=Cts::ZoneBefore;return 0;
    }
    if(!err||err->status||!ch||ch->def_handle<a.ctsStart_||ch->val_handle<=ch->def_handle||ch->val_handle>a.ctsEnd_){
      a.ctsFinish(false);return BLE_HS_EAPP;
    }
    uint16_t* target=same(&ch->uuid.u,&kCurrentTime.u)?&a.ctsTimeHandle_:same(&ch->uuid.u,&kLocalTime.u)?&a.ctsZoneHandle_:nullptr;
    if(target){
      if(*target||!(ch->properties&BLE_GATT_CHR_PROP_READ)){a.ctsFinish(false);return BLE_HS_EAPP;}
      *target=ch->val_handle;
    }
    return 0;
}
int NimbleAncs::onCtsRead(uint16_t conn,const ble_gatt_error* err,ble_gatt_attr* attr,void* arg){
    auto& a=*static_cast<NimbleAncs*>(arg);if(!a.ctsCallback(conn))return BLE_HS_EAPP;
    uint8_t b[10]{};const bool current=a.cts_==Cts::Current;
    const bool zone=a.cts_==Cts::ZoneBefore||a.cts_==Cts::ZoneAfter;
    const unsigned n=current?10u:2u;
    if((!current&&!zone)||!err||err->status||!attr||attr->handle!=(current?a.ctsTimeHandle_:a.ctsZoneHandle_)||!attr->om||
       OS_MBUF_PKTLEN(attr->om)!=n||os_mbuf_copydata(attr->om,0,int(n),b)!=0){a.ctsFinish(false);return 0;}
    a.operationPending_=a.ctsInFlight_=false;
    if(a.cts_==Cts::ZoneBefore){int offset=0;if(!lab::ctsOffset(b,n,offset)){a.ctsFinish(false);return 0;}
      std::memcpy(a.ctsZone_,b,2);a.cts_=Cts::Current;return 0;}
    if(current){std::memcpy(a.ctsCurrent_,b,10);a.ctsTimeMs_=millis();a.cts_=Cts::ZoneAfter;return 0;}
    // Read offset on both sides of Current Time. Unknown, changed or invalid
    // zone/DST and stale samples are rejected; never guess +08:00 for a phone.
    int offset=0;uint64_t utc=0;
    const bool good=!std::memcmp(a.ctsZone_,b,2)&&lab::ctsOffset(b,n,offset)&&
         lab::ctsUtc(a.ctsCurrent_,10,offset,utc)&&uint32_t(millis()-a.ctsTimeMs_)<=3500u;
    if(good)a.phoneTime_={utc,a.ctsTimeMs_};
    a.ctsFinish(good);return 0;
}
