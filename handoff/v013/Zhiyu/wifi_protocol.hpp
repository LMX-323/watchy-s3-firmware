#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace lab {
enum class WifiPhase:uint8_t {Off,Provision,Connecting,Connected,Error};
inline void wifiWipe(void* p,size_t n){volatile uint8_t*b=static_cast<volatile uint8_t*>(p);while(n--)*b++=0;}
struct WifiCredential {
 uint8_t ssid[32]{},psk[64]{}; size_t ssidLen=0,pskLen=0;
 ~WifiCredential(){wifiWipe(this,sizeof(*this));}
 WifiCredential()=default;WifiCredential(const WifiCredential&)=delete;WifiCredential&operator=(const WifiCredential&)=delete;
};
inline bool wifiPrefix(const char*p){return p&&strncmp(p,"WIFI SET ",9)==0;}
inline int wifiNibble(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
inline bool wifiUnhex(const char*start,size_t n,uint8_t*out,size_t capacity,bool ascii){
 if(!n||(n&1)||n/2>capacity)return false;
 for(size_t i=0;i<n;i+=2){int a=wifiNibble(start[i]),b=wifiNibble(start[i+1]);if(a<0||b<0)return false;
  uint8_t c=uint8_t((a<<4)|b);if(!c||(ascii&&(c<0x20||c>0x7e)))return false;out[i/2]=c;}
 return true;
}
inline bool wifiParse(const char*line,WifiCredential& out){
 wifiWipe(out.ssid,sizeof out.ssid);wifiWipe(out.psk,sizeof out.psk);out.ssidLen=out.pskLen=0;
 if(!wifiPrefix(line))return false;
 const size_t n=strnlen(line,202);if(n>200||n<28)return false;
 const char*a=line+9,*b=strchr(a,' ');if(!b)return false;
 const size_t na=size_t(b-a),nb=n-size_t(b-line)-1;
 if(na<2||na>64||nb<16||nb>126||
    !wifiUnhex(a,na,out.ssid,sizeof out.ssid,false)||
    !wifiUnhex(b+1,nb,out.psk,sizeof out.psk-1,true)){
   wifiWipe(out.ssid,sizeof out.ssid);wifiWipe(out.psk,sizeof out.psk);return false;
 }
 out.ssidLen=na/2;out.pskLen=nb/2;return true;
}
inline bool wifiElapsed(uint32_t now,uint32_t then,uint32_t delay){return uint32_t(now-then)>=delay;}
}
