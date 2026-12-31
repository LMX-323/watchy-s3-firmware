#pragma once
#include <driver/sdmmc_host.h>
#include <cstring>
struct sdmmc_card_t{struct {int capacity=120000000,sector_size=512;} csd;bool is_mmc=false;uint32_t ocr=1U<<30;};
inline int sdmmc_card_init(const sdmmc_host_t*h,sdmmc_card_t*){assert(h->slot==1&&h->flags==(SDMMC_HOST_FLAG_1BIT|SDMMC_HOST_FLAG_DEINIT_ARG)&&h->deinit_p==sdmmc_host_deinit_slot);return fake.cardError;}
inline int sdmmc_read_sectors(sdmmc_card_t*,void*b,uint32_t,unsigned){memset(b,0,512);return fake.readError;}
