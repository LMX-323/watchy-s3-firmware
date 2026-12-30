"""Apply transport privacy to the pinned v011 source copies, not the archive."""
from pathlib import Path

def patch_transport(src: Path):
    def edit(name, replacements):
        p=src/name
        s=p.read_text()
        for old,new in replacements:
            if s.count(old)!=1: raise SystemExit('ANCS privacy source drift: '+name+': '+old[:80])
            s=s.replace(old,new)
        p.write_text(s)
    edit('watchy_bridge.hpp',[
        ('    bool ready() const { return ready_; }','    bool ready() const { return ready_; }\n    void setPreview(bool enabled);'),
        ('bool cancelled=false;};','bool cancelled=false,bodySuppressed=false;};'),
        ('bool ready_=false, poisoned_=false, alert_=false;','bool ready_=false, poisoned_=false, alert_=false,preview_=false;'),
        ('    void forgetActive();','    void forgetActive();\n    void scrubPendingBody();')
    ])
    edit('watchy_bridge.cpp',[
        ('ready_=false;poisoned_=false;alert_=false;count_', 'ready_=false;poisoned_=false;alert_=false;preview_=false;count_'),
        ('bool Ancs::wasSeen(uint32_t uid) const {', '''void Ancs::scrubPendingBody(){
    // Preserve the frame/attribute headers for a serialized in-flight response,
    // but discard any received title/message bytes immediately.
    if(state_!=State::WaitingBody||used_<8)return;
    const std::size_t titleLen=le16(response_+6);
    if(titleLen>24)return; // normal parser fails closed on this invalid frame
    const std::size_t titleEnd=8+titleLen;
    for(std::size_t i=8;i<used_&&i<titleEnd;++i)response_[i]=0;
    if(used_<titleEnd+3)return;
    for(std::size_t i=titleEnd+3;i<used_;++i)response_[i]=0;
}
void Ancs::setPreview(bool enabled){
    preview_=enabled&&ready_;
    if(preview_)return;
    bool changed=false;
    for(auto& n:notes_){if(n.text[0])changed=true;std::memset(n.text,0,sizeof n.text);}
    if(changed)++changeSerial_;
    if(state_==State::NeedBody)forgetActive();
    else if(state_==State::WaitingBody){active_.bodySuppressed=true;scrubPendingBody();}
}
bool Ancs::wasSeen(uint32_t uid) const {'''),
        ('    if(state_==State::NeedBody)return makeRequest(nowMs,true,req);','    if(state_==State::NeedBody){\n        if(!preview_||active_.bodySuppressed)forgetActive();\n        else return makeRequest(nowMs,true,req);\n    }'),
        ('    auto* r=response_;','    if(state_==State::WaitingBody&&active_.bodySuppressed)scrubPendingBody();\n    auto* r=response_;'),
        ('        state_=State::NeedBody;std::memset(response_,0,sizeof response_);used_=0;return Result::Accepted;','''        // For a known UID from the same verified app, retain the previous
        // visible preview until the refreshed body is complete. Publishing
        // an empty placeholder on every Modified causes two false redraws
        // even when the title/message is byte-identical.
        const int existing=find(active_.event.uid);
        remember(active_.event.uid);
        if(!preview_||existing<0||notes_[existing].app!=active_.app)publish("");
        if(!preview_){forgetActive();return Result::Accepted;}
        state_=State::NeedBody;std::memset(response_,0,sizeof response_);used_=0;return Result::Accepted;'''),
        ('    if(!cancelled){\n        char text','    if(!cancelled&&preview_&&!active_.bodySuppressed){\n        char text')
    ])
    edit('watchy_bridge.hpp',[
        ('    uint32_t dropped() const {return dropped_;}', '    uint32_t dropped() const {return dropped_;}\n    bool truncated() const {return truncated_;}'),
        ('bool ready_=false, poisoned_=false, alert_=false,preview_=false;', 'bool ready_=false, poisoned_=false, alert_=false,preview_=false,truncated_=false;')
    ])
    edit('watchy_bridge.cpp',[
        ('preview_=false;count_', 'preview_=false;truncated_=false;count_'),
        ('if(count_==maxNotes)--count_;', 'if(count_==maxNotes){--count_;truncated_=true;}')
    ])
    edit('watchy_bridge.hpp',[
        ('textBytes = 96,', 'textBytes = 224,'),
        ('uint8_t response_[128]{};', 'uint8_t response_[224]{};')
    ])
    edit('watchy_bridge.cpp',[
        ('if(titleLen>24)return;', 'if(titleLen>48)return;'),
        ('// Title 24 bytes, Message 64 bytes. Keep this small enough for 128-byte response buffer.', '// Title 48 bytes, Message 160 bytes, bounded 224-byte response buffer.'),
        ('req.bytes[6]=24;', 'req.bytes[6]=48;'),
        ('req.bytes[9]=64;', 'req.bytes[9]=160;'),
        ('app?sizeof response_-8:24', 'app?sizeof response_-8:48'),
        ('if(l2>64)return fail();', 'if(l2>160)return fail();')
    ])
    edit('nimble_ancs.cpp',[('uint8_t bytes[128]{};','uint8_t bytes[256]{};')])
    edit('ancs_transport.hpp', [('    bool takeAlert()','    void setPreview(bool enabled){bridge_.setPreview(enabled&&state_==State::Ready);}\n    bool takeAlert()')])
    edit('nimble_ancs.hpp',[('    bool takeAlert()','    void setPreview(bool enabled){session_.setPreview(enabled);}\n    bool takeAlert()')])
    edit('nimble_pairing.hpp',[('    bool takeAlert()','    void setPreview(bool enabled){ancs_.setPreview(enabled&&notifications()!=nullptr);}\n    bool takeAlert()')])
