#pragma once
#include <stdint.h>
#include <cassert>
#define INPUT 0
#define ADC_11db 3
extern unsigned pinReads,adcReads,pinModes,adcConfigs;
extern int mockCharge;
extern unsigned mockAdc, mockRawAdc, rawAdcReads;
inline void pinMode(int pin,int mode){assert(pin==46&&mode==INPUT);++pinModes;}
inline int digitalRead(int pin){assert(pin==46);++pinReads;return mockCharge;}
inline void analogReadResolution(int bits){assert(bits==12);++adcConfigs;}
inline void analogSetPinAttenuation(int pin,int mode){assert(pin==9&&mode==ADC_11db);++adcConfigs;}
inline unsigned analogReadMilliVolts(int pin){assert(pin==9);++adcReads;return mockAdc;}
inline unsigned analogRead(int pin){assert(pin==9);++rawAdcReads;return mockRawAdc;}
struct MockSerial { template<class... T> void printf(const char *,T...){} };
extern MockSerial Serial;
