#pragma once
#include "ebook_core.hpp"
#include "music_card.hpp"
#include "audio_bus.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>
#include <cerrno>
namespace watchy_ebook {
class Runtime{
 watchy_audio::Lease& lease_;watchy_music::Card card_;File book_;bool active_=false,mounted_=false,pending_=false,reading_=false,writeFault_=false;uint8_t count_=0,focus_=0;uint32_t activity_=0;char names_[32][96]{};
 uint32_t size_=0,id_=0,seq_=0,saved_=0;Trail trail_{};Page page_{};char status_[48]="";uint8_t buffer_[256]{};uint32_t base_=~0u;size_t valid_=0;
 void note(const char*s){snprintf(status_,sizeof status_,"%s",s);}
 bool mount(){if(mounted_)return true;if(!lease_.acquire(watchy_audio::Owner::Ebook))return false;mounted_=card_.begin();if(!mounted_&&!card_.unsafe())lease_.release(watchy_audio::Owner::Ebook);return mounted_;}
 void close(){book_.close();base_=~0u;valid_=0;}
 void unmount(){close();if(mounted_){mounted_=false;if(card_.end())lease_.release(watchy_audio::Owner::Ebook);else note("TF关断异常");}}
 void list(){count_=focus_=0;File d=card_.open("/Books");if(!d||!d.isDirectory()){note("请建立 Books");return;}for(unsigned scans=0;scans<256&&count_<32;++scans){File f=d.openNextFile();if(!f)break;const char*n=f.name();const char* last=strrchr(n,'/');if(last)n=last+1;if(!f.isDirectory()&&f.size()&&f.size()<=MaxBook&&txtName(n))snprintf(names_[count_++],96,"%s",n);f.close();}d.close();note(count_?"选择书籍":"没有 TXT");}
 void markPath(char* p,size_t n,unsigned seq){snprintf(p,n,"/sdcard/WatchyBookState/%08lx-%08lx-%03u.bkm",(unsigned long)id_,(unsigned long)size_,seq);}
 bool snapshot(bool write){
  // Only immutable, exclusive new files; collisions and invalid records are never overwritten.
  char path[96];if(write){if(trail_.offset==saved_)return true;if(!card_.exists("/WatchyBookState")&&!card_.mkdir("/WatchyBookState"))return false;
   for(unsigned i=seq_+1;i<=128;++i){markPath(path,sizeof path,i);int fd=::open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){if(errno==EEXIST)continue;return false;}Bookmark b{};b.identity=id_;b.size=size_;b.seq=i;b.trail=trail_;b.seal();const bool written=::write(fd,&b,sizeof b)==sizeof b;const bool synced=written&&::fsync(fd)==0;const bool closed=::close(fd)==0;if(!synced||!closed)return false;
    fd=::open(path,O_RDONLY);Bookmark v{};if(fd<0)return false;const bool read=::read(fd,&v,sizeof v)==sizeof v;::close(fd);if(!read||!v.valid(id_,size_)||v.seq!=i)return false;seq_=i;saved_=trail_.offset;return true;}return false;
  }
  seq_=saved_=0;if(!card_.exists("/WatchyBookState"))return true;
  for(unsigned i=128;i>0;--i){markPath(path,sizeof path,i);int fd=::open(path,O_RDONLY);if(fd<0){if(errno==ENOENT)continue;return false;}Bookmark b{};auto n=::read(fd,&b,sizeof b);uint8_t extra;auto tail=::read(fd,&extra,1);::close(fd);if(n<0||tail<0)return false;if(n==sizeof b&&tail==0&&b.seq==i&&b.valid(id_,size_)){trail_=b.trail;seq_=i;saved_=trail_.offset;return true;}}
  return true;
 }
 bool load(){return page(*this,size_,trail_.offset,page_);}
 bool save(){if(writeFault_)return false;bool ok=snapshot(true);if(!ok)writeFault_=true;return ok;}
 bool select(){char p[112];snprintf(p,sizeof p,"/Books/%s",names_[focus_]);close();book_=card_.open(p);if(!book_||book_.isDirectory()||!book_.size()||book_.size()>MaxBook)return false;size_=book_.size();id_=hash(2166136261u,p,strlen(p));const uint32_t layout=LayoutId;id_=hash(id_,&layout,sizeof layout);uint8_t b;
  for(unsigned j=0;j<64&&j<size_;++j){if(!byte(j,b))return false;id_=hash(id_,&b,1);}
  for(uint32_t j=size_>64?size_-64:0;j<size_;++j){if(!byte(j,b))return false;id_=hash(id_,&b,1);}
  trail_=Trail{};writeFault_=false;if(!snapshot(false))return false;if(!load()){trail_=Trail{};if(!load())return false;}reading_=true;note("阅读中");return true;}
public:
 explicit Runtime(watchy_audio::Lease& l):lease_(l){}
 bool byte(uint32_t at,uint8_t& b){if(at>=size_||!book_)return false;if(base_==~0u||at<base_||at-base_>=valid_){base_=at;size_t n=(size_-at<sizeof buffer_)?size_-at:sizeof buffer_;if(!book_.seek(at)||book_.read(buffer_,n)!=n){valid_=0;return false;}valid_=n;}b=buffer_[at-base_];return true;}
 bool active()const{return active_;}bool reading()const{return reading_;}unsigned count()const{return count_;}unsigned focus()const{return focus_;}const char* item(unsigned i)const{return i<count_?names_[i]:"";}const char* title()const{return reading_?item(focus_):"电子书";}const char* status()const{return status_;}const Page& data()const{return page_;}unsigned percent()const{return size_?(page_.next>=size_?100u:unsigned(uint64_t(trail_.offset)*100/size_)):0;}
 bool expired(uint32_t now)const{return active_&&uint32_t(now-activity_)>=300000u;}
 void timeout(bool allowed){if(reading_&&mounted_&&allowed)(void)save();reset();}
 void prepareEnter(){active_=pending_=true;activity_=millis();note("正在读取");}
 void reset(){unmount();active_=pending_=reading_=false;}
 bool poll(bool allowed,bool ready){if(!active_)return false;if(mounted_&&!allowed){unmount();reading_=false;note("读取已停止");return true;}if(pending_&&ready){pending_=false;if(!allowed||!mount()){note("TF不可用");return true;}list();return true;}return false;}
 bool key(unsigned mask,bool allowed){
  if(!active_)return false;activity_=millis();
  if(mask==2){if(reading_){if(allowed&&mounted_)note(save()?"已保存":"保存失败");close();reading_=false;return true;}reset();return false;}
  if(!allowed||!mounted_||pending_)return true;
  if(!reading_){if(mask==4&&focus_)--focus_;else if(mask==8&&focus_+1<count_)++focus_;else if(mask==1&&count_&&!select()){close();note("读取失败");}return true;}
  if(mask==1){note(save()?"已保存":"保存失败");return true;}
  Trail old=trail_;if(mask==4){if(!trail_.backward()){note("已到历史起点");return true;}}
  else if(mask==8){if(page_.next>=size_){note("全书结束");return true;}trail_.forward(page_.next);}
  else return true;
  if(!load()){trail_=old;unmount();reading_=false;note("TF读取失败");}
  else note("阅读中");return true;
 }
};
}
