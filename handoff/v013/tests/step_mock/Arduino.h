#pragma once
#include <stdint.h>
#include <stdlib.h>
extern uint32_t mockMs;
inline uint32_t millis(){return mockMs;}
inline void delay(unsigned){ /* register settlement, simulated */ }
