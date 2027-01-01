#pragma once
#include <Arduino.h>
#include <FS.h>
#include <vfs_api.h>
#include <esp_vfs_fat.h>
#include <driver/gpio.h>
#include <driver/sdmmc_host.h>
#include <sdmmc_cmd.h>
// This board's slot/pins and active-low card supply were independently used
// for the successful on-device ADC CSV readback. VFS and audio acceptance are
// separate: never use this evidence to unlock the speaker automatically.
namespace watchy_music {
class Card {
 std::shared_ptr<::VFSImpl> impl_=std::make_shared<::VFSImpl>();
 fs::FS fs_{impl_};sdmmc_card_t* card_=nullptr;bool power_=false,failed_=false,unsafe_=false;
 bool releasePower(){if(!power_)return true;power_=false;const bool ok=gpio_set_direction(GPIO_NUM_40,GPIO_MODE_INPUT)==ESP_OK;if(!ok)unsafe_=true;return ok;}
 public:
 bool failed()const{return failed_;}
 bool unsafe()const{return unsafe_;}
 bool begin(){
  if(card_||failed_)return false;
  // The rate/slot and GPIO40 sequence match the prior proven board wiring;
  // no format or internal Flash fallback. All callers require explicit input.
  power_=true;
  if(gpio_set_level(GPIO_NUM_40,0)!=ESP_OK||gpio_set_direction(GPIO_NUM_40,GPIO_MODE_OUTPUT)!=ESP_OK){failed_=!releasePower();return false;}
  delay(1000);
  sdmmc_host_t host=SDMMC_HOST_DEFAULT();host.command_timeout_ms=450;host.slot=SDMMC_HOST_SLOT_1;
  host.flags=SDMMC_HOST_FLAG_1BIT|SDMMC_HOST_FLAG_DEINIT_ARG;host.deinit_p=sdmmc_host_deinit_slot;
  host.max_freq_khz=SDMMC_FREQ_DEFAULT;
  sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();slot.width=1;slot.clk=GPIO_NUM_4;slot.cmd=GPIO_NUM_3;slot.d0=GPIO_NUM_5;slot.cd=SDMMC_SLOT_NO_CD;slot.wp=SDMMC_SLOT_NO_WP;
  esp_vfs_fat_sdmmc_mount_config_t cfg{};cfg.format_if_mount_failed=false;cfg.max_files=4;cfg.allocation_unit_size=0;
  const auto e=esp_vfs_fat_sdmmc_mount("/sdcard",&host,&slot,&cfg,&card_);
  if(e!=ESP_OK||!card_){card_=nullptr;(void)releasePower();failed_=true;return false;} // ambiguous SDK failure: no re-init until explicit reboot
  impl_->mountpoint("/sdcard");return true;
 }
 bool end(){
  bool ok=true;if(card_){impl_->mountpoint(nullptr);ok=esp_vfs_fat_sdcard_unmount("/sdcard",card_)==ESP_OK;card_=nullptr;}
  ok=releasePower()&&ok;if(!ok){failed_=true;unsafe_=true;}return ok;
 }
 File open(const char*name,const char* mode=FILE_READ){return card_?fs_.open(name,mode):File();}
 bool exists(const char*name){return card_&&fs_.exists(name);}
 bool mkdir(const char*name){return card_&&fs_.mkdir(name);}
};
}
