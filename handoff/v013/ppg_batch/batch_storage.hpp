#pragma once
#include "batch_format.hpp"
#include "music_card.hpp"
#include <atomic>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace lab { namespace ppgbatch {
class Storage{
 enum : uint8_t{Idle,Busy,Pass,Fail,Unsafe};std::atomic<uint8_t> state_{Idle};std::atomic<bool> quarantine_{false};
 uint8_t data_[BufferBytes]{};size_t len_=0;uint32_t id_=0;uint8_t round_=0;
 static bool dir(const char*p){struct stat st{};return stat(p,&st)==0&&S_ISDIR(st.st_mode);}
 bool write(){
  watchy_music::Card card;
  if(!card.begin()){quarantine_=true;if(card.unsafe())state_=Unsafe;return false;}
  bool ok=false;char folder[64],path[80];snprintf(folder,sizeof folder,"/sdcard/PPGLOG/%08lx",(unsigned long)id_);snprintf(path,sizeof path,"%s/R%02u.BIN",folder,unsigned(round_));
  if(round_==1){if(!dir("/sdcard/PPGLOG")&&::mkdir("/sdcard/PPGLOG",0700)!=0)goto finished;if(::mkdir(folder,0700)!=0)goto finished;}
  else if(!dir(folder))goto finished;
  {int fd=::open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)goto finished;ok=true;
   for(size_t at=0;at<len_&&ok;){size_t n=len_-at>512?512:len_-at;ok=::write(fd,data_+at,n)==ssize_t(n);at+=n;}
   ok=(::fsync(fd)==0)&&ok;ok=(::close(fd)==0)&&ok;
  }
  if(ok){File f=card.open(path+7,FILE_READ);ok=f&&!f.isDirectory()&&f.size()==len_;uint8_t chunk[512];for(size_t at=0;ok&&at<len_;){size_t n=len_-at>sizeof chunk?sizeof chunk:len_-at;ok=f.read(chunk,n)==n&&!memcmp(data_+at,chunk,n);at+=n;}if(f)f.close();}
 finished:
  if(!card.end()){quarantine_=true;state_=Unsafe;return false;}return ok;
 }
 static void worker(void*p){auto&s=*static_cast<Storage*>(p);bool ok=s.write();if(s.state_.load()!=Unsafe)s.state_.store(ok?Pass:Fail,std::memory_order_release);vTaskDelete(nullptr);}
 public:
 bool busy()const{return state_.load(std::memory_order_acquire)==Busy;}
 bool locked()const{return state_.load(std::memory_order_acquire)==Unsafe;}
 bool pending()const{return state_.load(std::memory_order_acquire)!=Idle;}
 bool quarantined()const{return quarantine_.load();}
 template<class C> bool launch(const C&cap,uint32_t id,uint8_t round,uint32_t elapsed,uint64_t utc){
  if(pending()||quarantined())return false;len_=encode(cap,data_,sizeof data_,id,round,elapsed,utc);if(!len_)return false;id_=id;round_=round;state_=Busy;
  if(xTaskCreate(worker,"ppg-save",8192,this,2,nullptr)!=pdPASS){state_=Fail;return false;}return true;
 }
 // Return 1 success, -1 failure, 0 pending/no result. Never erase a live buffer.
 int collect(){const auto s=state_.load(std::memory_order_acquire);if(s==Idle||s==Busy)return 0;if(len_){volatile uint8_t*p=data_;for(size_t i=0;i<len_;++i)p[i]=0;len_=0;}if(s!=Unsafe)state_=Idle;return s==Pass?1:-1;}
};
}}
