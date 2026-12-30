#define WATCHY_WIFI_HOST_TEST 1
#include "../Zhiyu/wifi_runtime.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
TestSerial Serial;
uint32_t testNow=100;
static int step=0,initCalls=0,stopCalls=0,deinitCalls=0;static bool ap=false,hasIP=false,failStop=false,failInit=false,failStart=false;
static esp_netif_t netif;
int esp_netif_init(){return ESP_OK;}int esp_event_loop_create_default(){return ESP_OK;}
esp_netif_t* esp_netif_new(const esp_netif_config_t*){return &netif;}
void esp_netif_destroy(esp_netif_t*){}
int esp_netif_attach_wifi_station(esp_netif_t*){return ESP_OK;}
int esp_wifi_set_default_wifi_sta_handlers(){return ESP_OK;}
void esp_netif_destroy_default_wifi(void*){}
int esp_wifi_init(const wifi_init_config_t*c){assert(c->nvs_enable==0);step=1;++initCalls;return failInit?99:ESP_OK;}
int esp_wifi_set_storage(int s){assert(step==1&&s==WIFI_STORAGE_RAM);step=2;return ESP_OK;}
int esp_wifi_set_mode(int m){assert(step==2&&m==WIFI_MODE_STA);step=3;return ESP_OK;}
int esp_wifi_set_config(int i,wifi_config_t*c){assert(step==3&&i==WIFI_IF_STA&&c->sta.threshold.authmode==WIFI_AUTH_WPA2_PSK);assert(c->sta.ssid[0]=='a'&&c->sta.password[0]=='1');step=4;return ESP_OK;}
int esp_wifi_start(){assert(step==4);step=5;return failStart?99:ESP_OK;}
int esp_wifi_set_ps(int p){assert(step==5&&p==WIFI_PS_MIN_MODEM);return ESP_OK;}
int esp_wifi_connect(){assert(step==5);step=6;return ESP_OK;}
int esp_wifi_disconnect(){return ESP_OK;}
int esp_wifi_stop(){++stopCalls;return failStop?99:ESP_OK;}
int esp_wifi_deinit(){++deinitCalls;return failStop?99:ESP_OK;}
int esp_wifi_sta_get_ap_info(wifi_ap_record_t*){return ap?ESP_OK:99;}
int esp_netif_get_ip_info(esp_netif_t*,esp_netif_ip_info_t*i){i->ip.addr=hasIP?1:0;return ESP_OK;}
static const char valid[]="WIFI SET 61 3132333435363738";
int main(){
 WifiRuntime w;
 assert(!w.awakeRequired()&&!w.radioOn()&&!w.connected()&&w.observationKnown());
 assert(w.consumeLine(valid,true)&&initCalls==0);
 assert(!w.consumeLine("STATUS",true));
 assert(w.beginProvision()&&w.awakeRequired()&&!w.radioOn());
 assert(w.consumeLine(valid,false)&&initCalls==0);
 assert(w.consumeLine("WIFI SET 61 00",true)&&initCalls==0);
 testNow+=60000;assert(w.tick()&&!w.awakeRequired());
 assert(w.consumeLine(valid,true)&&initCalls==0);
 assert(w.beginProvision());assert(w.consumeLine(valid,true)&&initCalls==1);
 assert(w.phase()==WifiPhase::Connecting&&w.radioOn()&&!w.connected()&&w.awakeRequired());
 testNow+=250;ap=true;assert(!w.tick()&&!w.connected());hasIP=true;testNow+=250;
 assert(w.tick()&&w.connected());assert(w.consumeLine(valid,true)&&initCalls==1);
 ap=false;testNow+=250;assert(w.tick()&&!w.connected()&&w.awakeRequired());
 testNow+=2000;assert(w.tick()&&w.phase()==WifiPhase::Error&&!w.awakeRequired()&&stopCalls==1&&deinitCalls==1);
 assert(w.beginProvision()&&w.consumeLine(valid,true));assert(w.stop()&&!w.awakeRequired());
 failStart=true;assert(w.beginProvision()&&w.consumeLine(valid,true)&&!w.awakeRequired()&&w.phase()==WifiPhase::Error);failStart=false;
 assert(w.beginProvision()&&w.consumeLine(valid,true));failStop=true;assert(!w.stop()&&w.awakeRequired()&&!w.observationKnown()&&!w.beginProvision());failStop=false;
 WifiRuntime x;failInit=true;assert(x.beginProvision()&&x.consumeLine(valid,true)&&x.awakeRequired()&&!x.observationKnown());assert(!x.beginProvision());
 for(const auto& line:Serial.lines)assert(line.find("313233")==std::string::npos&&line.find("12345678")==std::string::npos);
 puts("Wi-Fi runtime mock: physical window, RAM storage order, live link/IP, timeout, stop & ambiguous failure, no credential output PASS");
}
