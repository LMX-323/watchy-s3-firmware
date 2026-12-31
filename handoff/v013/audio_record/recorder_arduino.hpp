#pragma once
#include "recorder.hpp"
#include "sensor_i2c.hpp"
#include <Arduino.h>
#include <SD_MMC.h>
#include <driver/i2s.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>

// Compile-time gates default false. Board-specific RX routing, ES8311 clock/slot,
// GPIO40 supply and verified shutdown must be confirmed together.
#ifndef WATCHY_RECORDER_VERIFIED
#define WATCHY_RECORDER_VERIFIED 0
#endif
namespace watchy_audio {
class ArduinoRecordBackend {
  lab::SensorI2c& bus_;int fd_=-1;bool mounted_=false,driver_=false,touched_=false,pending_=false;
  static constexpr uint8_t codec=0x18;
  bool reg(uint8_t a,uint8_t v){return bus_.write(codec,a,v);}
  bool verify(uint8_t a,uint8_t v){uint8_t r=0;return bus_.read(codec,a,&r,1)&&r==v;}
public:
  explicit ArduinoRecordBackend(lab::SensorI2c& bus):bus_(bus){}
  bool pending()const{return pending_;}
  bool openNew(uint32_t bytes){
    pending_=false;
    if(!WATCHY_RECORDER_VERIFIED)return false;
    if(!SD_MMC.setPins(4,3,5)||!SD_MMC.begin("/sdcard",true,false))return false;
    mounted_=true;
    if(SD_MMC.totalBytes()<SD_MMC.usedBytes()||SD_MMC.totalBytes()-SD_MMC.usedBytes()<uint64_t(bytes)+65536)return false;
    // No scan, overwrite, format, deletion or unknown rail control. Abandoned incomplete
    // files remain exclusively named; valid WAV header only written at orderly shutdown.
    for(unsigned i=0;i<128;++i){
      char path[48];snprintf(path,sizeof(path),"/sdcard/REC%08lX.WAV",(unsigned long)(esp_random()+i));
      fd_=::open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
      if(fd_>=0){pending_=true;return true;}
      if(errno!=EEXIST)break;
    }
    return false;
  }
  int write(const uint8_t* p,size_t n){return fd_>=0?int(::write(fd_,p,n)):-1;}
  bool seek(uint32_t off){return fd_>=0&&::lseek(fd_,off,SEEK_SET)==off;}
  bool sync(){return fd_>=0&&::fsync(fd_)==0;}
  bool close(){if(fd_<0)return false;int f=fd_;fd_=-1;return ::close(f)==0;}
  bool commit(){if(!pending_)return false;pending_=false;return true;}
  bool unmount(){if(mounted_){SD_MMC.end();mounted_=false;}return true;}
  bool startMic(){
    if(!WATCHY_RECORDER_VERIFIED||!bus_.begin())return false;
    uint8_t ordinary=0;if(!bus_.read(codec,0x00,&ordinary,1))return false;
    // Vendor board specifies active HIGH PA; force OFF before clocks or ADC.
    pinMode(8,OUTPUT);digitalWrite(8,LOW);touched_=true;
    // Mono Philips input, fixed 16kHz, 256Fs MCLK. GPIO10 requires live verification.
    i2s_config_t c{};
    c.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_RX);c.sample_rate=16000;
    c.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;c.channel_format=I2S_CHANNEL_FMT_ONLY_LEFT;
    c.communication_format=I2S_COMM_FORMAT_STAND_I2S;c.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
    c.dma_buf_count=6;c.dma_buf_len=256;c.use_apll=false;c.fixed_mclk=0;c.mclk_multiple=I2S_MCLK_MULTIPLE_256;
    if(i2s_driver_install(I2S_NUM_0,&c,0,nullptr)!=ESP_OK)return false;
    driver_=true;i2s_pin_config_t pins{};
    pins.mck_io_num=37;pins.bck_io_num=18;pins.ws_io_num=1;
    pins.data_out_num=I2S_PIN_NO_CHANGE;pins.data_in_num=10;
    if(i2s_set_pin(I2S_NUM_0,&pins)!=ESP_OK)return false;
    // Independently encoded vendor-documented ES8311 register values. No vendor source copied.
    if(!reg(0x00,0x1F))return false;delay(20);
    if(!reg(0x00,0x00)||!reg(0x00,0x80))return false;delay(10);
    constexpr uint8_t settings[][2]={
      {0x01,0xBF},{0x02,0x03},{0x03,0x10},{0x04,0x10},{0x05,0x00},{0x06,0x04},
      {0x07,0x00},{0x08,0xFF},{0x09,0x30},{0x0A,0x30},{0x0B,0x00},{0x0C,0x10},
      {0x0D,0x01},{0x0D,0x03},{0x0D,0x07},{0x12,0x00},{0x13,0x00},{0x31,0x80},
      {0x0E,0x02},{0x1C,0x6A},{0x16,0x03},{0x17,0xC8},{0x15,0x40},{0x14,0x1A}};
    for(const auto& x:settings){if(!reg(x[0],x[1]))return false;if(x[0]==0x0D)delay(10);}
    return verify(0x14,0x1A)&&verify(0x15,0x40)&&verify(0x31,0x80);
  }
  Read read(uint8_t* p,size_t cap,size_t& n){
    n=0;if(!driver_)return Read::Error;
    const esp_err_t e=i2s_read(I2S_NUM_0,p,cap,&n,0);
    return e==ESP_OK?(n?Read::Data:Read::Again):e==ESP_ERR_TIMEOUT?Read::Again:Read::Error;
  }
  bool stopMic(){
    bool ok=true;
    if(touched_){
      digitalWrite(8,LOW);
      ok=reg(0x14,0x00)&&ok;ok=reg(0x15,0x00)&&ok;ok=reg(0x17,0x00)&&ok;
      ok=reg(0x31,0x80)&&ok;ok=reg(0x12,0x00)&&ok;ok=reg(0x13,0x00)&&ok;
      ok=verify(0x14,0x00)&&ok;ok=verify(0x15,0x00)&&ok;
      ok=reg(0x01,0x00)&&ok; // disable clocks after proving mic/DAC disabled
    }
    if(driver_){ok=(i2s_driver_uninstall(I2S_NUM_0)==ESP_OK)&&ok;driver_=false;}
    touched_=false;return ok;
  }
};
}
