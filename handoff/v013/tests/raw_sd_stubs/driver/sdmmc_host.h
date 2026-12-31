#pragma once
#include <Arduino.h>
#include <driver/gpio.h>
constexpr int SDMMC_HOST_SLOT_1=1,SDMMC_HOST_FLAG_1BIT=1,SDMMC_HOST_FLAG_DEINIT_ARG=8,SDMMC_FREQ_PROBING=400,SDMMC_SLOT_NO_CD=-1,SDMMC_SLOT_NO_WP=-1;
struct sdmmc_host_t{int slot=0,flags=0,max_freq_khz=0;int(*deinit_p)(int)=nullptr;};
#define SDMMC_HOST_DEFAULT() sdmmc_host_t{}
struct sdmmc_slot_config_t{int width=0,clk=0,cmd=0,d0=0,cd=0,wp=0;};
#define SDMMC_SLOT_CONFIG_DEFAULT() sdmmc_slot_config_t{}
inline int sdmmc_host_init(){return fake.hostError;}
inline int sdmmc_host_init_slot(int s,const sdmmc_slot_config_t*c){assert(s==1&&c->width==1&&c->clk==4&&c->cmd==3&&c->d0==5&&c->cd==-1&&c->wp==-1);return fake.slotError;}
inline int sdmmc_host_deinit_slot(int s){assert(s==1);++fake.slots;return fake.deinitError;}
// Faithful model of the reported uninitialized-slot bug; production must not call.
inline int sdmmc_host_deinit(){++fake.global;fake.keyInput=false;return 0;}
