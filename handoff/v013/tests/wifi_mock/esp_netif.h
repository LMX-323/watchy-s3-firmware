#pragma once
#include "esp_wifi.h"
struct esp_netif_t{int dummy=0;};
struct esp_netif_config_t{};
struct esp_netif_ip_info_t{struct{uint32_t addr;}ip;};
#define ESP_NETIF_DEFAULT_WIFI_STA() esp_netif_config_t()
int esp_netif_init();
esp_netif_t* esp_netif_new(const esp_netif_config_t*);
void esp_netif_destroy(esp_netif_t*);
int esp_netif_get_ip_info(esp_netif_t*,esp_netif_ip_info_t*);
