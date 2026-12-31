#pragma once
#include <Arduino.h>
constexpr int MALLOC_CAP_DMA=1;
inline void*heap_caps_malloc(size_t n,int){return fake.allocFail?nullptr:malloc(n);}
inline void heap_caps_free(void*p){free(p);}
