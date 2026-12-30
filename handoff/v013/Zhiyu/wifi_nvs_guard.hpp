#pragma once
// This optional radio image never initializes, opens or erases any NVS
// partition. SDK PHY calibration may still call these APIs; fail closed.
#include <nvs.h>
#include <nvs_flash.h>
#include <esp_err.h>
extern "C" {
esp_err_t __real_nvs_open(const char*,nvs_open_mode_t,nvs_handle_t*);
esp_err_t __real_nvs_open_from_partition(const char*,const char*,nvs_open_mode_t,nvs_handle_t*);
esp_err_t __real_nvs_flash_init_partition(const char*);
esp_err_t __real_nvs_flash_init_partition_ptr(const esp_partition_t*);
esp_err_t __real_nvs_flash_erase(void);
esp_err_t __real_nvs_flash_erase_partition(const char*);
esp_err_t __real_nvs_flash_erase_partition_ptr(const esp_partition_t*);
esp_err_t __wrap_nvs_open(const char*,nvs_open_mode_t,nvs_handle_t* out){if(out)*out=0;return ESP_ERR_NVS_NOT_INITIALIZED;}
esp_err_t __wrap_nvs_open_from_partition(const char*,const char*,nvs_open_mode_t,nvs_handle_t*out){if(out)*out=0;return ESP_ERR_NVS_NOT_INITIALIZED;}
esp_err_t __wrap_nvs_flash_init_partition(const char*){return ESP_ERR_NOT_SUPPORTED;}
esp_err_t __wrap_nvs_flash_init_partition_ptr(const esp_partition_t*){return ESP_ERR_NOT_SUPPORTED;}
esp_err_t __wrap_nvs_flash_erase(void){return ESP_ERR_NOT_SUPPORTED;}
esp_err_t __wrap_nvs_flash_erase_partition(const char*){return ESP_ERR_NOT_SUPPORTED;}
esp_err_t __wrap_nvs_flash_erase_partition_ptr(const esp_partition_t*){return ESP_ERR_NOT_SUPPORTED;}
}
namespace lab {
// Never call real NVS functions. Volatile symbol references deliberately
// require every link --wrap flag: omission fails link instead of silently
// bypassing the guard. Existing nvs_flash_init wrapper remains separate.
inline bool wifiNvsLinkGuard(){
 static auto volatile g1=&__real_nvs_open;
 static auto volatile g2=&__real_nvs_open_from_partition;
 static auto volatile g3=&__real_nvs_flash_init_partition;
 static auto volatile g4=&__real_nvs_flash_init_partition_ptr;
 static auto volatile g5=&__real_nvs_flash_erase;
 static auto volatile g6=&__real_nvs_flash_erase_partition;
 static auto volatile g7=&__real_nvs_flash_erase_partition_ptr;
 return g1&&g2&&g3&&g4&&g5&&g6&&g7;
}
}
