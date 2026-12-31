#pragma once
#include <Arduino.h>
#include <cassert>
using gpio_num_t=int;constexpr int GPIO_NUM_3=3,GPIO_NUM_4=4,GPIO_NUM_5=5,GPIO_NUM_40=40,GPIO_MODE_INPUT=1,GPIO_MODE_OUTPUT=2;
inline int gpio_set_level(int p,int v){assert(p==40&&v==0);++fake.powerWrites;if(fake.powerError)return fake.powerError;fake.powerLow=true;return 0;}
inline int gpio_set_direction(int p,int mode){assert(p==40);++fake.powerWrites;fake.powerOutput=mode==GPIO_MODE_OUTPUT;assert(!fake.powerOutput||fake.powerLow);return 0;}
inline int gpio_reset_pin(int p){assert(p==3||p==4||p==5);++fake.resets;return 0;}
