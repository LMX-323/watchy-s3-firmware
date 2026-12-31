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
#ifndef WATCHY_BAT_TF_TEST_ALLOWED
#define WATCHY_BAT_TF_TEST_ALLOWED 0
#endif
#ifndef WATCHY_BAT_TF_BYTES
#define WATCHY_BAT_TF_BYTES 0ULL
#endif
namespace lab { namespace batpersist {
enum class FileKind {Legacy,Test,Trend};
class FileIO {
 int fd_=-1;bool mounted_=false,tf_=false;uint64_t expected_=0;
 public:
 ~FileIO(){closeFile();}
 // Arduino 3.3.5 SD_MMC 1-bit replaces host.flags and uses the global
 // deinit callback, including FAT mount-error paths. IDF 5.5.1 can reset
 // unused-slot GPIO0. Lock physical FAT until a separate safe mount design
 // is reviewed; host-only injected tests remain available.
 static constexpr bool tfLifecycleSafe(){
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM)
   return false;
#else
   return true;
#endif
 }
 static bool verified(){
   if(WATCHY_BAT_TF_VERIFIED==1)return tfLifecycleSafe() && WATCHY_BAT_FILE_VERIFIED==0 && WATCHY_BAT_TF_BYTES>=Bytes*2;
   if(!WATCHY_BAT_FILE_VERIFIED||!WATCHY_BAT_FILE_ADDRESS||WATCHY_BAT_FILE_SIZE<Bytes*2)return false;
   const auto*p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_FAT,WATCHY_BAT_FILE_LABEL);
   return p && !p->encrypted && p->address==WATCHY_BAT_FILE_ADDRESS && p->size==WATCHY_BAT_FILE_SIZE;}
 bool openFile(uint32_t epoch,bool create,FileKind kind=FileKind::Legacy,bool readOnly=false,uint64_t testedBytes=0){
   if(create&&readOnly)return false;
   const bool test=kind==FileKind::Test&&WATCHY_BAT_TF_TEST_ALLOWED==1&&testedBytes>=Bytes*2&&!WATCHY_BAT_FILE_VERIFIED;
   if((kind==FileKind::Test&&!test)||((test||WATCHY_BAT_TF_VERIFIED==1)&&!tfLifecycleSafe())||(!verified()&&!test)||epoch<1700000000u)return false;
   expected_=test?testedBytes:uint64_t(WATCHY_BAT_TF_BYTES);
   // Never format. FAT geometry/ownership and existing filesystem must be
   // verified locally, backed up, and explicitly approved before building.
   if(test||WATCHY_BAT_TF_VERIFIED==1){
     // Seller example SDMMC 1-bit CLK/CMD/D0=4/3/5. GPIO3 is a strap:
     // only configure after boot and explicit board-specific verification.
     // Never drive undocumented GPIO40 or any power rail; if the card
     // cannot mount with known wiring, the candidate fails closed.
     if(!SD_MMC.setPins(4,3,5)||!SD_MMC.begin(WATCHY_BAT_FILE_MOUNT,true,false))return false;
     mounted_=tf_=true;
     if(SD_MMC.cardType()==CARD_NONE||SD_MMC.cardSize()!=expected_)return false;
   }else{if(!FFat.begin(false,WATCHY_BAT_FILE_MOUNT,1,WATCHY_BAT_FILE_LABEL))return false;mounted_=true;}
   char path[128];int len=snprintf(path,sizeof path,"%s/%s%lu.BIN",WATCHY_BAT_FILE_MOUNT,kind==FileKind::Test?"TST":kind==FileKind::Trend?"TRD":"BAT",(unsigned long)epoch);if(len<=0||size_t(len)>=sizeof path)return false;
   fd_=open(path,create?(O_RDWR|O_CREAT|O_EXCL):(readOnly?O_RDONLY:O_RDWR),0600);
   if(fd_<0)return false;
   if(create){uint8_t pad[512];memset(pad,0xff,sizeof pad);for(size_t i=0;i<Bytes;i+=sizeof pad)if(!present()||::write(fd_,pad,sizeof pad)!=ssize_t(sizeof pad))return false;
     if(!sync())return false;}
   struct stat st{};return fstat(fd_,&st)==0&&S_ISREG(st.st_mode)&&size_t(st.st_size)==Bytes;
 }
 bool closeFile(){bool ok=true;if(fd_>=0){ok=::close(fd_)==0;fd_=-1;}if(mounted_){if(tf_)SD_MMC.end();else FFat.end();mounted_=false;tf_=false;}return ok;}
 bool present()const{return !tf_||(SD_MMC.cardType()!=CARD_NONE&&SD_MMC.cardSize()==expected_);}
 bool read(size_t p,uint8_t*b,size_t n){return present()&&fd_>=0&&p+n<=Bytes&&lseek(fd_,p,SEEK_SET)==off_t(p)&&::read(fd_,b,n)==ssize_t(n);}
 bool write(size_t p,const uint8_t*b,size_t n){return present()&&fd_>=0&&p+n<=Bytes&&lseek(fd_,p,SEEK_SET)==off_t(p)&&::write(fd_,b,n)==ssize_t(n);}
 bool sync(){return present()&&fd_>=0&&fsync(fd_)==0;}
};
}}




