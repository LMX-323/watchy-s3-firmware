#pragma once
#include <Arduino.h>
#include <SD_MMC.h>
#include <driver/i2s.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include "sensor_i2c.hpp"
#include "audio_bus.hpp"
#include "music_core.hpp"
#ifndef WATCHY_MUSIC_HW_VERIFIED
#define WATCHY_MUSIC_HW_VERIFIED 0
#endif
namespace watchy_music {
class Runtime {
 public: enum class View:uint8_t{Hub,Lists,Tracks,Playing,Create};
 private:
 lab::SensorI2c& bus_;watchy_audio::Lease& lease_;
 View screen_=View::Hub;bool mounted_=false,codec_=false,driver_=false,playing_=false,failed_=false,locked_=false;
 unsigned hub_=0,list_=0,track_=0,n_=0;uint8_t ids_[kPlaylists]{};unsigned lists_=0;
 char labels_[kPlaylists][kName]{},tracks_[kTracks][kName]{};char folder_[32]{};
 const char* status_="就绪";char tfStatus_[32]{};
 File file_;Wav wav_{};uint32_t remaining_=0,lastIo_=0,drain_=0,start_=0;
 uint8_t raw_[1024]{};int16_t pcm_[1024]{};size_t sent_=0,queued_=0;
 bool reg(uint8_t r,uint8_t v){return bus_.write(0x18,r,v);}
 bool expect(uint8_t r,uint8_t v){uint8_t b=0;return bus_.read(0x18,r,&b,1)&&b==v;}
 bool configure(){
  if(!bus_.begin())return false;
  // Verify only the documented I2C address before enabling PA, no bus reset.
  uint8_t b=0;if(!bus_.read(0x18,0x00,&b,1))return false;
  pinMode(8,OUTPUT);digitalWrite(8,LOW);codec_=true;
  if(!reg(0,0x1f))return false;delay(20);
  if(!reg(0,0)||!reg(0,0x80))return false;delay(10);
  // Merchant documented fixed 44.1kHz, 16b stereo framing; register values are
  // device configuration facts. No vendor driver/library redistributed.
  constexpr uint8_t clock[][2]={{1,0xbf},{2,0x18},{3,0x10},{4,0x10},{5,0},{6,4},{7,0},{8,31},{9,0x30},{10,0x30}};
  for(const auto&r:clock)if(!reg(r[0],r[1]))return false;
  if(!reg(0x0b,0)||!reg(0x0c,0x10)||!reg(0x0d,1))return false;delay(10);
  if(!reg(0x0d,3))return false;delay(10);if(!reg(0x0d,7))return false;delay(10);
  constexpr uint8_t dac[][2]={{0x12,4},{0x13,0x30},{0x37,8},{0x31,0},{0x32,0x70},{0x0e,2},{0x1c,0x6a},{0x14,0},{0x15,0}};
  for(const auto&r:dac)if(!reg(r[0],r[1]))return false;
  if(!expect(9,0x30)||!expect(0x12,4)||!expect(0x13,0x30)||!expect(0x32,0x70))return false;
  i2s_config_t c{};c.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);c.sample_rate=kRate;c.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;c.communication_format=I2S_COMM_FORMAT_STAND_I2S;c.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;
  c.dma_buf_count=8;c.dma_buf_len=256;c.use_apll=false;c.tx_desc_auto_clear=true;c.fixed_mclk=0;
  if(i2s_driver_install(I2S_NUM_0,&c,0,nullptr)!=ESP_OK)return false;driver_=true;
  i2s_pin_config_t p{};p.mck_io_num=37;p.bck_io_num=18;p.ws_io_num=1;p.data_out_num=2;p.data_in_num=I2S_PIN_NO_CHANGE;
  if(i2s_set_pin(I2S_NUM_0,&p)!=ESP_OK||i2s_set_sample_rates(I2S_NUM_0,kRate)!=ESP_OK||i2s_zero_dma_buffer(I2S_NUM_0)!=ESP_OK)return false;
  digitalWrite(8,HIGH);return true;
 }
 void silence(){
  if(codec_){digitalWrite(8,LOW);if(digitalRead(8)!=LOW)locked_=true;} // PA off before codec/I2S cleanup
  if(driver_){(void)i2s_zero_dma_buffer(I2S_NUM_0);(void)i2s_stop(I2S_NUM_0);if(i2s_driver_uninstall(I2S_NUM_0)!=ESP_OK)locked_=true;driver_=false;}
  if(codec_){ bool ok=true;const uint8_t off[]={0x32,0x12,0x14,0x15,0x0d,0x01,0x00};for(auto r:off)ok=reg(r,0)&&ok;ok=expect(0x00,0)&&ok;if(!ok)locked_=true;codec_=false; }
  if(file_)file_.close();playing_=false;queued_=sent_=remaining_=0;drain_=0;
 }
 void stopMount(){silence();if(mounted_){SD_MMC.end();mounted_=false;}if(!locked_)lease_.release(watchy_audio::Owner::Music);}
 void fault(const char* s){failed_=true;status_=s;stopMount();screen_=View::Hub;}
 bool mount(){
  if(!WATCHY_MUSIC_HW_VERIFIED){status_="硬件未验证";return false;}
  if(locked_||!lease_.acquire(watchy_audio::Owner::Music)){status_="音频占用";return false;}
  // GPIO40 scope not verified: do not configure/write it. A card without
  // power must fail; ordinary FAT mount is NOT a strictly read-only probe.
  if(!SD_MMC.setPins(4,3,5)||!SD_MMC.begin("/sdcard",true,false)){SD_MMC.end();lease_.release(watchy_audio::Owner::Music);status_="TF卡异常";return false;}
  mounted_=true;status_="已挂载";return true;
 }
 void folder(unsigned id,char* out,size_t n){snprintf(out,n,"/watchy_music/%02u",id);}
 bool loadLabel(const char* path,char*out,bool journal){
  File f=SD_MMC.open(path,FILE_READ);if(!f||f.isDirectory())return false;
  char b[kName+9]{};const size_t n=f.size();if(n>=sizeof b){f.close();return false;}
  size_t z=f.read((uint8_t*)b,n);f.close();if(z!=n||memchr(b,0,z))return false;
  const char* name=b;
  if(journal){if(z<10||b[8]!='\n'||strspn(b,"0123456789abcdefABCDEF")!=8)return false;
   b[8]=0;name=b+9;if(uint32_t(strtoul(b,nullptr,16))!=crc((const uint8_t*)name,z-9))return false;}
  if(!label(name))return false;strcpy(out,name);return true;
 }
 void scanLists(){
  lists_=0;list_=0;memset(labels_,0,sizeof labels_);
  for(unsigned id=1;id<=kPlaylists;id++){
   char p[kPath];folder(id,p,sizeof p);File f=SD_MMC.open(p,FILE_READ);if(!f||!f.isDirectory()){if(f)f.close();continue;}f.close();
   ids_[lists_]=id;snprintf(labels_[lists_],kName,"%02u",id);strcat(p,"/name.txt");
      (void)loadLabel(p,labels_[lists_],false);
   folder(id,p,sizeof p);char q[kPath];
   for(unsigned generation=1;generation<=16;generation++){
     snprintf(q,sizeof q,"%s/name.%02u.txt",p,generation);(void)loadLabel(q,labels_[lists_],true);
   }
   lists_++;
  }
 }
 bool scanTracks(){
  n_=track_=0;folder(ids_[list_],folder_,sizeof folder_); File dir=SD_MMC.open(folder_,FILE_READ);if(!dir||!dir.isDirectory())return false;
  for(unsigned examined=0;examined<128&&n_<kTracks;examined++){
   File f=dir.openNextFile(FILE_READ);if(!f)break;
   const char* s=f.name();if(s&&strrchr(s,'/'))s=strrchr(s,'/')+1;
   if(!f.isDirectory()&&s&&trackName(s)){strcpy(tracks_[n_++],s);}f.close();
  }dir.close();
  for(unsigned i=1;i<n_;i++)for(unsigned j=i;j&&strcmp(tracks_[j-1],tracks_[j])>0;j--){char temp[kName];memcpy(temp,tracks_[j],kName);memcpy(tracks_[j],tracks_[j-1],kName);memcpy(tracks_[j-1],temp,kName);}
  return true;
 }
 bool startTrack(){
  if(!mounted_||!n_||track_>=n_)return false;
  char p[kPath];snprintf(p,sizeof p,"%s/%s",folder_,tracks_[track_]);file_=SD_MMC.open(p,FILE_READ);
  if(!file_||file_.isDirectory()||!parseWav(file_,wav_)){silence();status_="格式错误";return false;}
  if(!configure()){fault("音频异常");return false;}
  remaining_=wav_.length;lastIo_=start_=millis();playing_=true;screen_=View::Playing;status_="播放中";return true;
 }
 bool create(){
  // This is a user-confirmed creation, never deletes, formats or overwrites.
  if(!mounted_)return false;
  File root=SD_MMC.open("/watchy_music",FILE_READ);
  if(root){const bool dir=root.isDirectory();root.close();if(!dir)return false;}else if(!SD_MMC.mkdir("/watchy_music"))return false;
  for(unsigned id=1;id<=kPlaylists;id++){char p[32];folder(id,p,sizeof p);if(!SD_MMC.exists(p)){if(!SD_MMC.mkdir(p))return false;scanLists();return true;}}
  return false;
 }
 public:
 Runtime(lab::SensorI2c& b,watchy_audio::Lease& l):bus_(b),lease_(l){}
 View view()const{return screen_;}bool active()const{return mounted_||playing_||locked_;}bool playing()const{return playing_;}bool locked()const{return locked_;}
 unsigned count()const{return screen_==View::Lists?lists_+1:screen_==View::Tracks?n_:2;}
 unsigned focus()const{return screen_==View::Hub?hub_:screen_==View::Lists?list_:track_;}
 const char* item(unsigned i)const{
  if(screen_==View::Hub)return i?"TF 卡":"音乐";
  if(screen_==View::Lists)return i<lists_?labels_[i]:"新建歌单";
  if(screen_==View::Tracks)return i<n_?tracks_[i]:"";
  return "";
 }
 const char* title()const{return screen_==View::Playing&&track_<n_?tracks_[track_]:screen_==View::Tracks&&list_<lists_?labels_[list_]:"音乐";}
 const char* status()const{return status_;}
 bool renameUsb(unsigned id,const char* name,bool allow){
  if(!allow||active()||!label(name)||id<1||id>kPlaylists||!mount())return false;
  char p[64];folder(id,p,sizeof p);File dir=SD_MMC.open(p,FILE_READ);
  if(!dir||!dir.isDirectory()){if(dir)dir.close();stopMount();return false;}dir.close();
  char file[96];bool ok=false;unsigned highest=0;struct stat st{};
  for(unsigned i=1;i<=16;i++){
   snprintf(file,sizeof file,"/sdcard%s/name.%02u.txt",p,i);
   if(stat(file,&st)==0)highest=i;else if(errno!=ENOENT){stopMount();return false;}
  }
  if(highest<16){
   const unsigned gen=highest+1;snprintf(file,sizeof file,"/sdcard%s/name.%02u.txt",p,gen);
   char record[kName+9];int n=snprintf(record,sizeof record,"%08lx\n%s",(unsigned long)crc((const uint8_t*)name,strlen(name)),name);
   int fd=open(file,O_WRONLY|O_CREAT|O_EXCL,0600);
   if(fd>=0){ok=write(fd,record,n)==n;bool synced=fsync(fd)==0;bool closed=close(fd)==0;ok=ok&&synced&&closed;
    char verify[kName]{};char cardPath[96];snprintf(cardPath,sizeof cardPath,"%s/name.%02u.txt",p,gen);
    ok=ok&&loadLabel(cardPath,verify,true)&&!strcmp(verify,name);
   }
  }
  // A short/broken generation is preserved and skipped on next read; older
  // complete CRC-verified labels remain intact. No deleting/replacing files.
  stopMount();return ok&&!locked_;
 }
 void reset(){stopMount();screen_=View::Hub;hub_=0;if(!locked_){status_="就绪";failed_=false;}}
 // Return true if key consumed. Back at hub exits into original navigator.
 bool key(uint8_t mask,bool allow){
  if(locked_){status_="音频锁定";return true;} if(!allow&&active()){fault("安全停止");return true;}
  if(mask==2){if(screen_==View::Hub){reset();return false;}if(screen_==View::Playing){silence();screen_=View::Tracks;}else if(screen_==View::Tracks||screen_==View::Create)screen_=View::Lists;else reset();return true;}
  if(screen_==View::Playing){if(mask==1){silence();screen_=View::Tracks;}return true;}
  if(screen_==View::Create){if(mask==1){status_=create()?"创建完成":"创建失败";screen_=View::Lists;}return true;}
  unsigned* sel=screen_==View::Hub?&hub_:screen_==View::Lists?&list_:&track_;unsigned count_=count();
  if(mask==4&&*sel)(*sel)--;if(mask==8&&*sel+1<count_)(*sel)++;
  if(mask==1){
   if(screen_==View::Hub){if(!allow)return true;if(mount()){
    if(hub_){snprintf(tfStatus_,sizeof tfStatus_,"TF %lluMB",(unsigned long long)(SD_MMC.cardSize()/1048576));status_=tfStatus_;stopMount();}else{scanLists();screen_=View::Lists;}
   }}else if(screen_==View::Lists){if(list_==lists_)screen_=View::Create;else if(scanTracks())screen_=View::Tracks;else fault("读取失败");}
   else if(screen_==View::Tracks&&n_)startTrack();
  }
  return true;
 }
 bool poll(bool allow){
  if(locked_)return false; if(!allow&&active()){fault("安全停止");return true;}
  if(!playing_)return false;
  uint32_t now=millis();
  if(now-start_>600000u||now-lastIo_>1000u){fault("音频超时");return true;}
  for(unsigned work=0;work<8;work++){
   if(sent_==queued_){
    sent_=queued_=0;
    if(!remaining_){if(!drain_)drain_=now;if(now-drain_>=80){silence();screen_=View::Tracks;status_="播放完成";return true;}return false;}
    size_t n=remaining_<sizeof raw_?remaining_:sizeof raw_;n-=n%(wav_.channels*2u);
    if(!n||file_.read(raw_,n)!=n){fault("TF读写异常");return true;}
    const size_t frames=n/(wav_.channels*2u);stereo(raw_,frames,wav_.channels,pcm_);remaining_-=n;queued_=frames*4;
   }
   size_t wrote=0;const auto e=i2s_write(I2S_NUM_0,reinterpret_cast<uint8_t*>(pcm_)+sent_,queued_-sent_,&wrote,0);
   if(e!=ESP_OK||wrote>queued_-sent_||wrote%4){fault("I2S异常");return true;}
   if(!wrote)return false;sent_+=wrote;lastIo_=now;
  }
  return false;
 }
};
}
