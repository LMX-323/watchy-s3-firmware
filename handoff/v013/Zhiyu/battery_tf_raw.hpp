#pragma once
#include "battery_tf_probe.hpp"
#include <Arduino.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
#include <esp_heap_caps.h>
namespace lab { namespace batprobe {
class RawSD {
 sdmmc_host_t host_=SDMMC_HOST_DEFAULT();sdmmc_card_t card_{};bool hostReady_=false;uint8_t*buf_=nullptr;
 public:
 uint32_t time(){return millis();}
 int begin(){host_.slot=SDMMC_HOST_SLOT_1;host_.flags=SDMMC_HOST_FLAG_1BIT;host_.max_freq_khz=SDMMC_FREQ_PROBING;const auto e=sdmmc_host_init();if(e!=ESP_OK)return e;hostReady_=true;
   sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();slot.width=1;slot.clk=GPIO_NUM_4;slot.cmd=GPIO_NUM_3;slot.d0=GPIO_NUM_5;
   // No internal pullup forcing and no GPIO40 or other power controls.
   const auto s=sdmmc_host_init_slot(host_.slot,&slot);if(s!=ESP_OK)return s;buf_=static_cast<uint8_t*>(heap_caps_malloc(512,MALLOC_CAP_DMA));return buf_?ESP_OK:ESP_ERR_NO_MEM;}
 int identify(uint64_t&bytes,const char*&type){auto e=sdmmc_card_init(&host_,&card_);if(e)return e;if(card_.csd.capacity<=0||card_.csd.sector_size!=512)return ESP_ERR_NOT_SUPPORTED;
   bytes=uint64_t(card_.csd.capacity)*uint64_t(card_.csd.sector_size);type=card_.is_mmc?"MMC":(card_.ocr&(1UL<<30))?"SDHC/SDXC":"SDSC";return ESP_OK;}
 int read(uint32_t lba,uint8_t*p){if(!buf_)return ESP_ERR_INVALID_STATE;auto e=sdmmc_read_sectors(&card_,buf_,lba,1);if(!e)memcpy(p,buf_,512);return e;}
 int end(){if(buf_){heap_caps_free(buf_);buf_=nullptr;}if(hostReady_){hostReady_=false;return sdmmc_host_deinit();}return ESP_OK;}
};
}}
