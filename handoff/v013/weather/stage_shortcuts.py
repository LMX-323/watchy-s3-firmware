"""Independent exact-source ANCS shortcut overlay, only BLE+weather build."""
from pathlib import Path

def patch_transport(src):
 def edit(name,old,new):
  p=src/name;s=p.read_text()
  if s.count(old)!=1:raise SystemExit('Shortcut bridge drift: '+name+': '+old[:90])
  p.write_text(s.replace(old,new))
 h='watchy_bridge.hpp';c='watchy_bridge.cpp'
 edit(h,'#include <cstddef>','#include <cstddef>\n#include "shortcut_parser.hpp"')
 edit(h,'    void setPreview(bool enabled);','''    void setPreview(bool enabled);
    void setShortcut(uint8_t permissions);
    bool takeShortcut(lab::ShortcutPacket& out);''')
 edit(h,'uint8_t flags; bool modified;','uint8_t flags; bool modified,shortcutFresh;')
 edit(h,'bool cancelled=false,bodySuppressed=false;','bool cancelled=false,bodySuppressed=false,shortcutSuppressed=false;lab::ShortcutKind shortcutKind=lab::ShortcutKind::None;uint16_t shortcutSize=0;')
 edit(h,'Idle, WaitingId, NeedBody, WaitingBody','Idle, WaitingId, NeedBody, WaitingBody, NeedShortcutHeader, WaitingShortcutHeader, NeedShortcutBody, WaitingShortcutBody')
 edit(h,'    std::size_t used_=0;','''    std::size_t used_=0;
    uint8_t shortcutPermissions_=0;bool shortcutPending_=false;
    uint8_t shortcutResponse_[lab::shortcutBodyMax+8]{};
    lab::ShortcutPacket shortcutPacket_{};
    bool shortcutRequest(uint32_t nowMs,bool body,Request& req);
    Result shortcutData(const uint8_t*,std::size_t);
    bool shortcutWaiting()const {return state_==State::WaitingShortcutHeader||state_==State::WaitingShortcutBody;}
    bool shortcutNeed()const {return state_==State::NeedShortcutHeader||state_==State::NeedShortcutBody;}
    void scrubShortcut();''')
 edit(c,'preview_=false;truncated_=false;count_', 'preview_=false;truncated_=false;shortcutPermissions_=0;shortcutPending_=false;shortcutPacket_={};count_')
 edit(c,'void Ancs::forgetActive(){active_={};state_=State::Idle;used_=0;std::memset(response_,0,sizeof response_);}', '''void Ancs::forgetActive(){active_={};state_=State::Idle;used_=0;std::memset(response_,0,sizeof response_);std::memset(shortcutResponse_,0,sizeof shortcutResponse_);}
void Ancs::scrubShortcut(){
 if(state_==State::WaitingShortcutBody&&used_>8)std::memset(shortcutResponse_+8,0,used_-8);
 // Header contains only title + decimal size; preserve framing but never request body on suppressed UID.
}
void Ancs::setShortcut(uint8_t permissions){
 const uint8_t next=ready_?(permissions&lab::ShortcutAllPermissions):0;
 if(next==shortcutPermissions_)return;
 // Any gate change invalidates the previous request/queued generation.
 // This includes permission grants: an old private response cannot be
 // resurrected by off/on or a different authorization.
 shortcutPermissions_=next;
 shortcutPending_=false;shortcutPacket_={};
 for(auto& q:queue_)q.shortcutFresh=false;
 if(state_!=State::Idle)active_.shortcutSuppressed=true;
 if(shortcutNeed())forgetActive();
 else if(shortcutWaiting())scrubShortcut();
}
bool Ancs::takeShortcut(lab::ShortcutPacket& out){
 if(!ready_||!shortcutPending_||!lab::shortcutKindAllowed(shortcutPermissions_,shortcutPacket_.kind))return false;
 out=shortcutPacket_;shortcutPacket_={};shortcutPending_=false;return true;
}
bool Ancs::shortcutRequest(uint32_t nowMs,bool body,Request& req){
 req={};req.bytes[0]=0;put32(req.bytes+1,active_.event.uid);
 if(body){
    req.bytes[5]=3;req.bytes[6]=uint8_t(active_.shortcutSize);req.bytes[7]=uint8_t(active_.shortcutSize>>8);
    req.size=8;state_=State::WaitingShortcutBody;
 }else{
    req.bytes[5]=1;req.bytes[6]=48;req.bytes[7]=0;req.bytes[8]=4; // exact title then MessageSize
    req.size=9;state_=State::WaitingShortcutHeader;
 }
 std::memset(shortcutResponse_,0,sizeof shortcutResponse_);used_=0;startedMs_=nowMs;return true;
}
Result Ancs::shortcutData(const uint8_t* b,std::size_t n){
 if(!b||!n||n>sizeof shortcutResponse_-used_)return fail();
 std::memcpy(shortcutResponse_+used_,b,n);used_+=n;
 if(active_.cancelled||active_.shortcutSuppressed||!shortcutPermissions_||(state_==State::WaitingShortcutBody&&!lab::shortcutKindAllowed(shortcutPermissions_,active_.shortcutKind)))scrubShortcut();
 const auto*r=shortcutResponse_;
 if(r[0]!=0)return fail();
 if(used_<5)return Result::NoChange;
 if(le32(r+1)!=active_.event.uid)return fail();
 if(used_<8)return Result::NoChange;
 bool body=state_==State::WaitingShortcutBody;
 if(r[5]!=(body?3:1))return fail();
 const std::size_t len=le16(r+6),end=8+len;
 if(len>(body?lab::shortcutBodyMax:48))return fail();
 if(used_<end)return Result::NoChange;
 if(body){
    if(used_!=end)return fail();
    // MessageSize must match complete attribute bytes. A truncating phone,
    // malformed JSON or revoked opt-in yields no update, not old data.
    if(!active_.cancelled&&!active_.shortcutSuppressed&&lab::shortcutKindAllowed(shortcutPermissions_,active_.shortcutKind)&&
      len==active_.shortcutSize&&!shortcutPending_&&
      lab::parseShortcut(active_.shortcutKind,r+8,len,active_.event.time,shortcutPacket_))
      shortcutPending_=true;
    if(!active_.cancelled)remember(active_.event.uid,true);
    forgetActive();return Result::NoChange;
 }
 if(used_<end+3)return Result::NoChange;
 if(r[end]!=4)return fail();
 auto sizeLen=le16(r+end+1);
 if(sizeLen>10)return fail();
 if(used_<end+3+sizeLen)return Result::NoChange;
 if(used_!=end+3+sizeLen)return fail();
 unsigned size=0;bool valid=sizeLen!=0;
 for(unsigned i=0;i<sizeLen;i++){auto ch=r[end+3+i];if(ch<'0'||ch>'9'||size>lab::shortcutBodyMax){valid=false;break;}size=size*10+unsigned(ch-'0');}
 const auto kind=lab::shortcutTitle(r+8,len);
 if(!valid||size==0||size>lab::shortcutBodyMax||kind==lab::ShortcutKind::None||
    active_.cancelled||active_.shortcutSuppressed||!lab::shortcutKindAllowed(shortcutPermissions_,kind)){
    if(!active_.cancelled)remember(active_.event.uid,true);
    forgetActive();return Result::NoChange;
 }
 active_.shortcutKind=kind;active_.shortcutSize=uint16_t(size);
 state_=State::NeedShortcutBody;used_=0;std::memset(shortcutResponse_,0,sizeof shortcutResponse_);return Result::NoChange;
}''')
 edit(c,'if(state_==State::WaitingId||state_==State::WaitingBody)poison();','if(state_==State::WaitingId||state_==State::WaitingBody||shortcutWaiting())poison();')
 edit(c,'(state_==State::WaitingId||state_==State::WaitingBody)&&uint32_t','(state_==State::WaitingId||state_==State::WaitingBody||shortcutWaiting())&&uint32_t')
 # Both source-event branches use identical original cancellation logic.
 p=src/c;s=p.read_text();a='if(state_==State::NeedBody)forgetActive();else active_.cancelled=true;'
 if s.count(a)!=2:raise SystemExit('Shortcut source cancel drift')
 p.write_text(s.replace(a,'if(state_==State::NeedBody||shortcutNeed())forgetActive();else {active_.cancelled=true;scrubShortcut();}'))
 edit(c,'e.modified=evt==1;','e.modified=evt==1;e.shortcutFresh=evt==0&&shortcutPermissions_!=0;')
 edit(c,'    if(state_!=State::Idle||queued_==0)return false;','''    if(shortcutNeed()){
      if(!shortcutPermissions_||active_.shortcutSuppressed||(state_==State::NeedShortcutBody&&!lab::shortcutKindAllowed(shortcutPermissions_,active_.shortcutKind)))forgetActive();
      else return shortcutRequest(nowMs,state_==State::NeedShortcutBody,req);
    }
    if(state_!=State::Idle||queued_==0)return false;''')
 edit(c,'    active_.event=queue_[0];','    active_={};active_.event=queue_[0];')
 edit(c,'    if(state_!=State::WaitingId&&state_!=State::WaitingBody)return fail();','    if(shortcutWaiting())return shortcutData(bytes,len);\n    if(state_!=State::WaitingId&&state_!=State::WaitingBody)return fail();')
 edit(c,'        active_.app=allowedApp(r+8,l1);','''        if(shortcutPermissions_&&active_.event.shortcutFresh&&!active_.shortcutSuppressed&&lab::shortcutApp(r+8,l1)&&
           lab::WeatherCache::timed(active_.event.time,active_.event.time)){
            state_=State::NeedShortcutHeader;std::memset(response_,0,sizeof response_);used_=0;return Result::NoChange;
        }
        active_.app=allowedApp(r+8,l1);''')
 edit('ancs_transport.hpp','    bool takeAlert()','''    void setShortcut(uint8_t permissions){bridge_.setShortcut(state_==State::Ready?permissions:0);}
    bool takeShortcut(lab::ShortcutPacket& out){return state_==State::Ready&&bridge_.takeShortcut(out);}
    bool takeAlert()''')
 edit('ancs_transport.cpp','if((r.size!=6&&r.size!=11)||r.bytes[0]!=0){fault();return;}','''const bool id=r.size==6&&r.bytes[5]==0,ordinary=r.size==11&&r.bytes[5]==1&&r.bytes[8]==3;
        const bool header=r.size==9&&r.bytes[5]==1&&r.bytes[6]==48&&r.bytes[7]==0&&r.bytes[8]==4;
        const unsigned limit=unsigned(r.bytes[6])+(unsigned(r.bytes[7])<<8);
        const bool shortcut=r.size==8&&r.bytes[5]==3&&limit>0&&limit<=lab::shortcutBodyMax;
        if((!id&&!ordinary&&!header&&!shortcut)||r.bytes[0]!=0){fault();return;}''')
 edit('nimble_ancs.hpp','    bool takeAlert()','''    void setShortcut(uint8_t permissions){session_.setShortcut(permissions);}
    bool takeShortcut(lab::ShortcutPacket& out){return session_.takeShortcut(out);}
    bool takeAlert()''')
 edit('nimble_pairing.hpp','    bool takeAlert()','''    void setShortcut(uint8_t permissions){ancs_.setShortcut(notifications()!=nullptr?permissions:0);}
    bool takeShortcut(lab::ShortcutPacket& out){return notifications()!=nullptr&&ancs_.takeShortcut(out);}
    bool takeAlert()''')
 # An ATT notification can be larger than the legacy 256B stack copy.
 # Only Data Source may use bounded streaming chunks. Preserve other handles'
 # length semantics and never allocate according to untrusted packet length.
 edit('nimble_ancs.cpp','''    if(!len||len>sizeof bytes||os_mbuf_copydata(om,0,int(len),bytes)!=0){fail();return;}
    session_.incoming(opEpoch_,h,e.notify_rx.indication!=0,bytes,len,millis(),utcNow());''','''    if(!len||len>lab::shortcutBodyMax+8||(h!=data_.value&&len>sizeof bytes)){fail();return;}
    for(std::size_t at=0;at<len;){
      const auto chunk=len-at>sizeof bytes?sizeof bytes:len-at;
      if(os_mbuf_copydata(om,int(at),int(chunk),bytes)!=0){fail();return;}
      session_.incoming(opEpoch_,h,e.notify_rx.indication!=0,bytes,chunk,millis(),utcNow());
      std::memset(bytes,0,sizeof bytes);at+=chunk;
      if(session_.state()==watchy_ancs::State::Fault)break;
    }''')

def patch_view(src):
    p=src/'ui/mite_theme_stockface/home.cpp';s=p.read_text()
    old='const bool ambient=o.weatherSky>=1&&o.weatherSky<=3&&o.weatherC>=-90&&o.weatherC<=60;'
    if s.count(old)!=1:raise SystemExit('Shortcut weather temperature-only drift')
    s=s.replace(old,'const bool ambient=o.weatherSky>=1&&o.weatherSky<=4&&o.weatherC>=-90&&o.weatherC<=60;')
    old='else if(ambient)mDisplay.drawBitmap(142,147,'
    if s.count(old)!=1:raise SystemExit('Shortcut weather icon drift')
    s=s.replace(old,'else if(ambient&&o.weatherSky<=3)mDisplay.drawBitmap(142,147,')
    p.write_text(s)
