#pragma once
#include "battery_persist.hpp"
#include <FFat.h>
#include <SD_MMC.h>
#include <esp_partition.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
// These defaults deliberately cannot match a real partition. Enable only
// after local proof of exact existing FAT geometry, ownership and backup.
#ifndef WATCHY_BAT_FILE_VERIFIED
#define WATCHY_BAT_FILE_VERIFIED 0
#endif
#ifndef WATCHY_BAT_FILE_LABEL
#define WATCHY_BAT_FILE_LABEL ""
#endif
#ifndef WATCHY_BAT_FILE_ADDRESS
#define WATCHY_BAT_FILE_ADDRESS 0
#endif
#ifndef WATCHY_BAT_FILE_SIZE
#define WATCHY_BAT_FILE_SIZE 0
#endif
#ifndef WATCHY_BAT_FILE_MOUNT
#define WATCHY_BAT_FILE_MOUNT "/batlog"
#endif
#ifndef WATCHY_BAT_TF_VERIFIED
#define WATCHY_BAT_TF_VERIFIED 0
#endif
#ifndef WATCHY_BAT_TF_BYTES
#define WATCHY_BAT_TF_BYTES 0ULL
#endif
namespace lab { namespace batpersist {
class FileIO {
 int fd_=-1;bool mounted_=false,tf_=false;
 public:
 ~FileIO(){closeFile();}
 static bool verified(){
   if(WATCHY_BAT_TF_VERIFIED==1)return WATCHY_BAT_FILE_VERIFIED==0 && WATCHY_BAT_TF_BYTES>=Bytes*2;
   if(!WATCHY_BAT_FILE_VERIFIED||!WATCHY_BAT_FILE_ADDRESS||WATCHY_BAT_FILE_SIZE<Bytes*2)return false;
   const auto*p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_FAT,WATCHY_BAT_FILE_LABEL);
   return p && !p->encrypted && p->address==WATCHY_BAT_FILE_ADDRESS && p->size==WATCHY_BAT_FILE_SIZE;}
 bool openFile(uint32_t epoch,bool create){
   if(!verified()||epoch<1700000000u)return false;
   // Never format. FAT geometry/ownership and existing filesystem must be
   // verified locally, backed up, and explicitly approved before building.
   if(WATCHY_BAT_TF_VERIFIED==1){
     // Seller example SDMMC 1-bit CLK/CMD/D0=4/3/5. GPIO3 is a strap:
     // only configure after boot and explicit board-specific verification.
     // Never drive undocumented GPIO40 or any power rail; if the card
     // cannot mount with known wiring, the candidate fails closed.
     if(!SD_MMC.setPins(4,3,5)||!SD_MMC.begin(WATCHY_BAT_FILE_MOUNT,true,false))return false;
     mounted_=tf_=true;
     if(SD_MMC.cardType()==CARD_NONE||SD_MMC.cardSize()!=uint64_t(WATCHY_BAT_TF_BYTES))return false;
   }else{if(!FFat.begin(false,WATCHY_BAT_FILE_MOUNT,1,WATCHY_BAT_FILE_LABEL))return false;mounted_=true;}
   char path[128];int len=snprintf(path,sizeof path,"%s/BAT%lu.BIN",WATCHY_BAT_FILE_MOUNT,(unsigned long)epoch);if(len<=0||size_t(len)>=sizeof path)return false;
   fd_=open(path,create?(O_WRONLY|O_CREAT|O_EXCL):O_RDWR,0600);
   if(fd_<0)return false;
   if(create){uint8_t pad[512];memset(pad,0xff,sizeof pad);for(size_t i=0;i<Bytes;i+=sizeof pad)if(::write(fd_,pad,sizeof pad)!=sizeof pad)return false;
     if(fsync(fd_))return false;
     const int closed=::close(fd_);fd_=-1;if(closed)return false;
     fd_=open(path,O_RDWR);if(fd_<0)return false;}
   struct stat st{};return fstat(fd_,&st)==0&&S_ISREG(st.st_mode)&&size_t(st.st_size)==Bytes;
 }
 void closeFile(){if(fd_>=0){::close(fd_);fd_=-1;}if(mounted_){if(tf_)SD_MMC.end();else FFat.end();mounted_=false;tf_=false;}}
 bool present()const{return !tf_||(SD_MMC.cardType()!=CARD_NONE&&SD_MMC.cardSize()==uint64_t(WATCHY_BAT_TF_BYTES));}
 bool read(size_t p,uint8_t*b,size_t n){return present()&&fd_>=0&&p+n<=Bytes&&lseek(fd_,p,SEEK_SET)==off_t(p)&&::read(fd_,b,n)==ssize_t(n);}
 bool write(size_t p,const uint8_t*b,size_t n){return present()&&fd_>=0&&p+n<=Bytes&&lseek(fd_,p,SEEK_SET)==off_t(p)&&::write(fd_,b,n)==ssize_t(n);}
 bool sync(){return present()&&fd_>=0&&fsync(fd_)==0;}
};
}}
