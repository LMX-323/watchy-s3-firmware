#pragma once
#include <cstdint>
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_ERR_INVALID_STATE=1,ESP_ERR_WIFI_NOT_STARTED=2;
constexpr int WIFI_STORAGE_RAM=1,WIFI_MODE_STA=2,WIFI_AUTH_WPA2_PSK=3,WIFI_FAST_SCAN=4,WIFI_IF_STA=5,WIFI_PS_MIN_MODEM=6;
struct wifi_init_config_t{int nvs_enable=1;};
#define WIFI_INIT_CONFIG_DEFAULT() wifi_init_config_t()
struct wifi_sta_config_t{uint8_t ssid[32]{},password[64]{};struct{int authmode=0;}threshold;struct{bool capable=false,required=false;}pmf_cfg;int scan_method=0;};
struct wifi_config_t{wifi_sta_config_t sta;};
struct wifi_ap_record_t{uint8_t ssid[33];};
int esp_wifi_init(const wifi_init_config_t*);
int esp_wifi_set_storage(int);
int esp_wifi_set_mode(int);
int esp_wifi_set_config(int,wifi_config_t*);
int esp_wifi_start();
int esp_wifi_set_ps(int);
int esp_wifi_connect();
int esp_wifi_disconnect();
int esp_wifi_stop();
int esp_wifi_deinit();
int esp_wifi_sta_get_ap_info(wifi_ap_record_t*);
