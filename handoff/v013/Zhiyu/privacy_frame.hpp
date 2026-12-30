#pragma once
#include <stdint.h>
#include <stddef.h>
namespace lab {
struct PrivateFrame { bool note=false;uint32_t uid=0,passkey=0; };
// Track only whether an acknowledged/in-flight frame exposed private content,
// never copy notification bytes. Ask for one safety erase if the exposed UID
// ceases to have content, preview/link is revoked, or a passkey ceases to match.
class PrivateFrameGuard {
  PrivateFrame visible_{},submitted_{};
  bool pending_=false,eraseInFlight_=false;
  template<class Note> static bool unsafe(const PrivateFrame& f,bool preview,bool connected,
                                          const Note* notes,size_t count,uint32_t challenge){
    if(f.passkey && f.passkey!=challenge)return true;
    if(!f.note)return false;
    if(!preview||!connected)return true;
    if(count>4)count=4;
    for(size_t n=0;n<count;++n)if(notes[n].uid==f.uid&&notes[n].text[0])return false;
    return true;
  }
public:
  bool erasePending()const{return pending_;}
  // A valid passkey can still be optically exposed after the target leaves
  // its pairing page. The Settings family otherwise allows that transition
  // to be partial, so mark the target as the one full erase transaction.
  bool requestPasskeyDeparture(bool targetShowsPasskey){
    if(pending_||targetShowsPasskey||(!visible_.passkey&&!submitted_.passkey))return false;
    pending_=true;return true;
  }
  template<class Note> bool requestErase(bool preview,bool connected,const Note* notes,size_t count,uint32_t challenge){
    if(pending_)return false;
    if(!unsafe(visible_,preview,connected,notes,count,challenge)&&
       !unsafe(submitted_,preview,connected,notes,count,challenge))return false;
    pending_=true;return true;
  }
  void submit(PrivateFrame f){submitted_=f;eraseInFlight_=pending_;}
  void acknowledge(){visible_=submitted_;if(eraseInFlight_){pending_=false;eraseInFlight_=false;}}
};
}
