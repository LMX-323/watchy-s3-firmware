#pragma once
#include <Arduino.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_wifi_default.h>
#include <esp_event.h>
#include <esp_log.h>
#include "wifi_protocol.hpp"
#ifndef WATCHY_WIFI_HOST_TEST
#include "wifi_nvs_guard.hpp"
#endif
namespace lab {
// Single app task owns this adapter. ESP default STA handlers own DHCP/event
// routing. Status never infers association or usable IP from requested config.
class WifiRuntime {
 WifiPhase phase_=WifiPhase::Off;
 bool initialized_=false,started_=false,unknown_=false;
 esp_netif_t* netif_=nullptr;
 bool attached_=false;
 uint32_t armedAt_=0,attemptAt_=0,lastPoll_=0;
 
 static constexpr uint32_t provisionMs=60000,attemptMs=25000,pollMs=250,disconnectGraceMs=2000;
 bool release(){
   // An interrupted/failed initialize may own partially configured stack state.
   // Do not destroy a netif which an uncertain controller could still reference.
   if(unknown_&&!initialized_)return false;
   if(initialized_){
     if(started_){
       (void)esp_wifi_disconnect();
       const auto e=esp_wifi_stop();
       // Deinit is authoritative: even if stop returns an error, attempt deinit.
       if(e==ESP_OK||e==ESP_ERR_WIFI_NOT_STARTED)started_=false;
     }
     const auto e=esp_wifi_deinit();
     if(e!=ESP_OK){unknown_=true;return false;}
     initialized_=false;started_=false;
   }
   if(netif_){if(attached_)esp_netif_destroy_default_wifi(netif_);else esp_netif_destroy(netif_);netif_=nullptr;attached_=false;}
   // If an init returned an ambiguous partial failure, never claim radio off.
   return !unknown_;
 }
 void fail(){(void)release();phase_=WifiPhase::Error;}
 bool configure(const WifiCredential& c){
#ifndef WATCHY_WIFI_HOST_TEST
   if(!wifiNvsLinkGuard())return false;
#endif
   // Suppress Wi-Fi SDK and netif informational logs (may include SSID, MAC or IP).
   esp_log_level_set("wifi",ESP_LOG_NONE);
   esp_log_level_set("wifi_init",ESP_LOG_NONE);
   esp_log_level_set("esp_netif_handlers",ESP_LOG_NONE);
   auto e=esp_netif_init();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return false;
   e=esp_event_loop_create_default();if(e!=ESP_OK&&e!=ESP_ERR_INVALID_STATE)return false;
   esp_netif_config_t staNetif=ESP_NETIF_DEFAULT_WIFI_STA();
   netif_=esp_netif_new(&staNetif);if(!netif_)return false;
   if(esp_netif_attach_wifi_station(netif_)!=ESP_OK)return false;
   attached_=true;
   if(esp_wifi_set_default_wifi_sta_handlers()!=ESP_OK)return false;
   wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
   init.nvs_enable=0; // never let the Wi-Fi driver use factory NVS.
   e=esp_wifi_init(&init);
   if(e!=ESP_OK){unknown_=true;return false;}
   initialized_=true;
   if(esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK||
      esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK)return false;
   wifi_config_t sta{};
   memcpy(sta.sta.ssid,c.ssid,c.ssidLen);memcpy(sta.sta.password,c.psk,c.pskLen);
   sta.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK; // no open/WEP/legacy WPA.
   sta.sta.pmf_cfg.capable=true;sta.sta.pmf_cfg.required=false;
   sta.sta.scan_method=WIFI_FAST_SCAN;
   e=esp_wifi_set_config(WIFI_IF_STA,&sta);
   wifiWipe(&sta,sizeof sta);if(e!=ESP_OK)return false;
   if(esp_wifi_start()!=ESP_OK)return false;
   started_=true;
   // SDK radio modem power save, not a claim of connected light sleep.
   (void)esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
   if(esp_wifi_connect()!=ESP_OK)return false;
   attemptAt_=millis();lastPoll_=attemptAt_;
   phase_=WifiPhase::Connecting;return true;
 }
public:
 WifiPhase phase()const{return phase_;}
 bool connected()const{return phase_==WifiPhase::Connected&&!unknown_;}
 bool radioOn()const{return started_&&!unknown_;}
 bool observationKnown()const{return !unknown_;}
 bool awakeRequired()const{return unknown_||initialized_||started_||phase_==WifiPhase::Provision||phase_==WifiPhase::Connecting;}
 bool beginProvision(){
   if(awakeRequired()||phase_==WifiPhase::Connected)return false;
   armedAt_=millis();phase_=WifiPhase::Provision;return true;
 }
 bool stop(){
   if(!release()){phase_=WifiPhase::Error;return false;}
   phase_=WifiPhase::Off;return true;
 }
 // Called for all recognized command prefixes. No SSID, key, IP, or error
 // payload printed; only constant status words. Caller wipes serial storage.
 bool consumeLine(const char* line,bool usbHost){
   if(!wifiPrefix(line))return false;
   if(!usbHost||phase_!=WifiPhase::Provision||wifiElapsed(millis(),armedAt_,provisionMs)){
     Serial.println("WIFI REJECTED");return true;
   }
   WifiCredential c;
   if(!wifiParse(line,c)){Serial.println("WIFI REJECTED");return true;}
   // Physical authorization is single-use; do not retain credentials for retry.
   phase_=WifiPhase::Connecting;
   if(!configure(c)){fail();Serial.println("WIFI ERROR");}
   else Serial.println("WIFI CONNECTING");
   return true;
 }
 bool tick(){
   auto old=phase_;const uint32_t now=millis();
   if(phase_==WifiPhase::Provision&&wifiElapsed(now,armedAt_,provisionMs)){phase_=WifiPhase::Off;Serial.println("WIFI EXPIRED");}
   if((phase_==WifiPhase::Connecting||phase_==WifiPhase::Connected)&&wifiElapsed(now,lastPoll_,pollMs)){
     lastPoll_=now;wifi_ap_record_t ap{};esp_netif_ip_info_t ip{};
     const bool associated=esp_wifi_sta_get_ap_info(&ap)==ESP_OK;
     const bool usable=associated&&netif_&&esp_netif_get_ip_info(netif_,&ip)==ESP_OK&&ip.ip.addr!=0;
     wifiWipe(&ap,sizeof ap);wifiWipe(&ip,sizeof ip);
     if(usable){
       
       if(phase_!=WifiPhase::Connected){phase_=WifiPhase::Connected;Serial.println("WIFI CONNECTED");}
     }else if(phase_==WifiPhase::Connecting){
       if(wifiElapsed(now,attemptAt_,attemptMs)){fail();Serial.println("WIFI TIMEOUT");}
     }else{
       // Immediately report link as not connected, then allow just a short DHCP
       // recovery interval (no blind esp_wifi_connect retry) before shutting off.
       phase_=WifiPhase::Connecting;attemptAt_=now-(attemptMs-disconnectGraceMs);
       Serial.println("WIFI LINK LOST");
     }
   }
   return old!=phase_;
 }
};
}
