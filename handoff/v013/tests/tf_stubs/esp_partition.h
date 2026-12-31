#pragma once
#include <stdint.h>
enum {ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_FAT};
struct esp_partition_t {bool encrypted;uint32_t address,size;};
inline const esp_partition_t*esp_partition_find_first(int,int,const char*){return nullptr;}
