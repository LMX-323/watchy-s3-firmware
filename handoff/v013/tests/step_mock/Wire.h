#pragma once
#include <stddef.h>
#include <stdint.h>
struct MockWire { bool begin(int,int,unsigned){return true;}void setTimeOut(unsigned){}void beginTransmission(uint8_t){}size_t write(uint8_t){return 1;}size_t write(const uint8_t*,size_t n){return n;}int endTransmission(bool){return 0;}size_t requestFrom(uint8_t,size_t n,bool){return n;}int available(){return 0;}int read(){return 0;}};
extern MockWire Wire;
