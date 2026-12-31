#pragma once
#include "battery_tf_probe.hpp"
#include <Arduino.h>
#include <initializer_list>
#include <driver/gpio.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
#include <esp_heap_caps.h>
#ifndef WATCHY_BAT_SD_ENABLE40_LOW
#define WATCHY_BAT_SD_ENABLE40_LOW 0
#endif
namespace lab { namespace batprobe {
class RawSD {
 sdmmc_host_t host_=SDMMC_HOST_DEFAULT();sdmmc_card_t card_{};
 bool hostReady_=false,slotReady_=false,powerTouched_=false;uint8_t*buf_=nullptr;
 // A partial SDK initialization has no safe general teardown on 5.5.1.
 // Keep the driver quarantined until a deliberate reset, not automatic retry.
 static bool& poisoned(){static bool state=false;return state;}
 static int isolateBus(){int result=ESP_OK;for(gpio_num_t pin:{GPIO_NUM_4,GPIO_NUM_3,GPIO_NUM_5}){const auto e=gpio_reset_pin(pin);if(e!=ESP_OK&&result==ESP_OK)result=e;}return result;}
 int powerOn(){
#if WATCHY_BAT_SD_ENABLE40_LOW == 1
   // Only explicit probe-only build with observed seller wiring; set latch
   // low BEFORE enabling output, avoiding unintended high pulse. No other pins.
   powerTouched_=true;auto e=gpio_set_level(GPIO_NUM_40,0);if(e!=ESP_OK)return e;
   e=gpio_set_direction(GPIO_NUM_40,GPIO_MODE_OUTPUT);if(e!=ESP_OK)return e;delay(1000);
#endif
   return ESP_OK;
 }
 int powerRelease(){if(!powerTouched_)return ESP_OK;powerTouched_=false;return gpio_set_direction(GPIO_NUM_40,GPIO_MODE_INPUT);}
 public:
 uint32_t time(){return millis();}
 int begin(){if(poisoned())return ESP_ERR_INVALID_STATE;
   const auto power=powerOn();if(power!=ESP_OK)return power;
   host_.slot=SDMMC_HOST_SLOT_1;host_.flags=SDMMC_HOST_FLAG_1BIT|SDMMC_HOST_FLAG_DEINIT_ARG;host_.deinit_p=sdmmc_host_deinit_slot;host_.max_freq_khz=SDMMC_FREQ_PROBING;
   const auto e=sdmmc_host_init();if(e!=ESP_OK){poisoned()=true;return e;}hostReady_=true;
   sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();slot.width=1;slot.clk=GPIO_NUM_4;slot.cmd=GPIO_NUM_3;slot.d0=GPIO_NUM_5;slot.cd=SDMMC_SLOT_NO_CD;slot.wp=SDMMC_SLOT_NO_WP;
   // No card-detect/write-protect or internal pullup forcing.
   const auto s=sdmmc_host_init_slot(host_.slot,&slot);if(s!=ESP_OK){poisoned()=true;return s;}slotReady_=true;
   buf_=static_cast<uint8_t*>(heap_caps_malloc(512,MALLOC_CAP_DMA));return buf_?ESP_OK:ESP_ERR_NO_MEM;}
 int identify(uint64_t&bytes,const char*&type){auto e=sdmmc_card_init(&host_,&card_);if(e)return e;if(card_.csd.capacity<=0||card_.csd.sector_size!=512)return ESP_ERR_NOT_SUPPORTED;
   bytes=uint64_t(card_.csd.capacity)*uint64_t(card_.csd.sector_size);type=card_.is_mmc?"MMC":(card_.ocr&(1UL<<30))?"SDHC/SDXC":"SDSC";return ESP_OK;}
 int read(uint32_t lba,uint8_t*p){if(!buf_)return ESP_ERR_INVALID_STATE;auto e=sdmmc_read_sectors(&card_,buf_,lba,1);if(!e)memcpy(p,buf_,512);return e;}
 int end(){int result=ESP_OK;if(buf_){heap_caps_free(buf_);buf_=nullptr;}
   if(slotReady_){slotReady_=false;hostReady_=false;
     // IDF 5.5.1 global deinit resets even uninitialized slot0 GPIO0.
     // The registered slot1-only API also releases host when last slot exits.
     result=sdmmc_host_deinit_slot(SDMMC_HOST_SLOT_1);if(result!=ESP_OK){poisoned()=true;(void)isolateBus();}
   }else if(hostReady_){hostReady_=false;poisoned()=true;
     // SDK can fail before slot GPIO context is populated. Never call even
     // slot deinit on that ambiguous context. Disconnect only our known bus.
     result=isolateBus();if(result==ESP_OK)result=ESP_ERR_INVALID_STATE;
   }
   const auto power=powerRelease();if(power!=ESP_OK){poisoned()=true;if(result==ESP_OK)result=power;}
   return result;
 }
};
}}
