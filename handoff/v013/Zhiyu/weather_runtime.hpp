#pragma once
#include "weather_cache.hpp"
#ifdef WATCHY_WIFI_RUNTIME
#include <Arduino.h>
#include <atomic>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include "weather_data.hpp"
namespace lab {
class WeatherRuntime {
 static constexpr unsigned limit=8192,refreshMs=1800000,retryMs=300000;
 std::atomic<bool> busy_{false},done_{false};
 WeatherReading result_{};
 bool resultOk_=false,discard_=false,wasConnected_=false,attempted_=false;
 uint32_t base_=0,interval_=0;
 struct Body {
  char* data=nullptr;unsigned size=0;bool complete=false,overflow=false;
 };
 static esp_err_t receive(esp_http_client_event_t* event){
  auto& b=*static_cast<Body*>(event->user_data);
  if(event->event_id==HTTP_EVENT_ON_DATA){
   if(event->data_len<0||unsigned(event->data_len)>limit-b.size){b.overflow=true;return ESP_FAIL;}
   if(event->data_len){memcpy(b.data+b.size,event->data,size_t(event->data_len));b.size+=unsigned(event->data_len);}
  }
  if(event->event_id==HTTP_EVENT_ON_FINISH)b.complete=true;
  return ESP_OK;
 }
 bool fetch(WeatherReading &reading){
  Body body;body.data=static_cast<char*>(malloc(limit+1));if(!body.data)return false;
  esp_http_client_config_t config={};
  config.url="https://wttr.in/?format=j2";config.crt_bundle_attach=esp_crt_bundle_attach;
  config.timeout_ms=6000;config.disable_auto_redirect=true;config.is_async=true;
  config.buffer_size=1024;config.buffer_size_tx=512;config.event_handler=receive;config.user_data=&body;
  esp_http_client_handle_t h=esp_http_client_init(&config);if(!h){free(body.data);return false;}
  // Nonblocking HTTPS client; stop at the absolute deadline rather than letting
  // a long sequence of slow chunks extend a full 12s timeout per iteration.
  const int64_t start=esp_timer_get_time(),maxUs=15000000;
  esp_err_t ret=ESP_ERR_HTTP_EAGAIN;
  while(!body.overflow&&ret==ESP_ERR_HTTP_EAGAIN&&esp_timer_get_time()-start<maxUs){
   ret=esp_http_client_perform(h);
   if(ret==ESP_ERR_HTTP_EAGAIN)vTaskDelay(pdMS_TO_TICKS(20)+1);
  }
  bool ok=false;
  if(ret==ESP_OK&&!body.overflow&&body.complete&&body.size&&
     esp_http_client_get_status_code(h)==200&&esp_http_client_is_complete_data_received(h)&&esp_timer_get_time()-start<maxUs){
   body.data[body.size]=0;ok=weatherParse(body.data,body.size,reading);
  }
  esp_http_client_cleanup(h);free(body.data);return ok;
 }
 static void worker(void*arg){
  auto*self=static_cast<WeatherRuntime*>(arg);
  self->resultOk_=self->fetch(self->result_);
  self->done_.store(true,std::memory_order_release);
  self->busy_.store(false,std::memory_order_release);
  vTaskDelete(nullptr);
 }
public:
 bool busy()const{return busy_.load(std::memory_order_acquire);}
 // Physical USB update supersedes any earlier concurrent request.
 void supersede(){discard_=true;}
 // No timer/task persists after fetch. Only an already-usable WiFi session can
 // start work, and sensor/other radio/unsafe state excludes it. Caller owns cache.
 bool tick(bool connected,bool allowed,uint64_t epoch,WeatherCache&cache){
  const uint32_t now=millis();bool updated=false;
  if(!connected&&wasConnected_)discard_=true;
  if(done_.load(std::memory_order_acquire)&&!busy()){
   done_.store(false,std::memory_order_release);
   if(!discard_&&connected&&allowed&&resultOk_&&cache.put(epoch,epoch,result_)){
    interval_=refreshMs;updated=true;
   }else interval_=retryMs;
   base_=now;
  }
  if(connected&&!busy()&&allowed&&epoch>=1577836800ull
    &&(!cache.valid(epoch)||epoch-cache.journal().stamp>=1800)
    &&(!attempted_||uint32_t(now-base_)>=interval_)){
   attempted_=true;base_=now;interval_=retryMs;discard_=false;
   // Spare internal memory required (no PSRAM); fail closed rather than starving
   // BLE/display/health. One task only; no Wi-Fi start/reconnect here.
   if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=55000 &&
      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=24000){
    busy_.store(true,std::memory_order_release);
    if(xTaskCreate(worker,"weather",8192,this,1,nullptr)!=pdPASS)busy_.store(false,std::memory_order_release);
   }
  }
  wasConnected_=connected;return updated;
 }
};
}
#endif
