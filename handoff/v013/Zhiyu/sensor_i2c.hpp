#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <cstdint>
#include <cstddef>
namespace lab {
// Sole synchronous UI-loop owner; no tasks, scans, resets, IRQ, guessed rails.
// All clients call serially on Arduino loop. No bus deinit/reconfigure on fault.
class SensorI2c{
  bool attempted_=false,ready_=false;
  static bool address(uint8_t a){return a==0x57||a==0x18||a==0x19;}
public:
  bool begin(){
    if(attempted_)return ready_;
    attempted_=true;
    ready_=Wire.begin(12,11,100000);
    if(ready_)Wire.setTimeOut(15);
    return ready_;
  }
  bool read(uint8_t a,uint8_t r,uint8_t* b,size_t n){
    if(!ready_||!address(a)||!b||!n||n>24)return false;
    Wire.beginTransmission(a);
    if(Wire.write(r)!=1u){(void)Wire.endTransmission(true);return false;}
    if(Wire.endTransmission(false)!=0)return false;
    const size_t got=Wire.requestFrom(a,n,true);
    if(got!=n){while(Wire.available()>0)(void)Wire.read();return false;}
    uint8_t tmp[24]{};
    for(size_t i=0;i<n;i++){const int v=Wire.read();if(v<0||v>255)return false;tmp[i]=uint8_t(v);}
    for(size_t i=0;i<n;i++)b[i]=tmp[i];
    return true;
  }
  bool write(uint8_t a,uint8_t r,const uint8_t* b,size_t n){
    if(!ready_||!address(a)||!b||!n||n>24)return false;
    Wire.beginTransmission(a);
    if(Wire.write(r)!=1u||Wire.write(b,n)!=n){(void)Wire.endTransmission(true);return false;}
    return Wire.endTransmission(true)==0;
  }
  bool write(uint8_t a,uint8_t r,uint8_t v){return write(a,r,&v,1);}
};
}
