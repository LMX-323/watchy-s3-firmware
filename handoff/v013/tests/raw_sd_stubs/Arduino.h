#pragma once
#include <stdint.h>
#include <stdlib.h>
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_ERR_INVALID_STATE=0x103,ESP_ERR_NO_MEM=0x101,ESP_ERR_NOT_SUPPORTED=0x106;
struct RawFake{int hostError=0,slotError=0,cardError=0,readError=0,deinitError=0,powerError=0;bool allocFail=false,keyInput=true,keyPressed=false,powerOutput=false,powerLow=false;unsigned global=0,slots=0,powerWrites=0,resets=0;uint32_t ms=0;};
inline RawFake fake;
inline uint32_t millis(){return fake.ms;}inline void delay(unsigned ms){fake.ms+=ms;}
