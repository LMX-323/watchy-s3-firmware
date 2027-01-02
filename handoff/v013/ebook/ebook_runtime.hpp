#pragma once
#include "ebook_catalog.hpp"
#include "music_card.hpp"
#include "audio_bus.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>
#include <cerrno>
namespace watchy_ebook {
class Runtime{
 watchy_audio::Lease& lease_;watchy_music::Card card_;File book_,index_;
 bool active_=false,mounted_=false,pending_=false,writeFault_=false,markWriteFault_=false,readingFromDetail_=false,indexOk_=false,marksKnown_=false,chapterKnown_=false,chapterDisabled_=false;
 Screen screen_=Screen::Shelf;unsigned bookCount_=0,bookFocus_=0,menuFocus_=0,hundred_=0,ten_=0;
 uint32_t activity_=0,size_=0,id_=0,sig_=0,seq_=0,saved_=0,chapterTag_=0,chapterBegin_=0,chapterEnd_=0;Trail trail_{};Page page_{};IndexHeader header_{};
 char names_[32][96]{},titles_[32][96]{},summary_[32][96]{};bool known_[32]{};
 uint32_t marks_[MaxMarks]{};uint8_t markSlots_[MaxMarks]{};unsigned marksCount_=0;char chapterTitles_[10][96]{},markTitles_[MaxMarks][96]{};
 mutable char tmp_[96]{};char status_[48]="",detail_[96]="";
 uint8_t buffer_[256]{};uint32_t base_=~0u;size_t valid_=0;
 void note(const char*s){snprintf(status_,sizeof status_,"%s",s);}
 void go(Screen s){screen_=s;menuFocus_=0;note("");}
 bool mount(){if(mounted_)return true;if(!lease_.acquire(watchy_audio::Owner::Ebook))return false;mounted_=card_.begin();if(!mounted_&&!card_.unsafe())lease_.release(watchy_audio::Owner::Ebook);return mounted_;}
 void close(){book_.close();index_.close();marksKnown_=false;marksCount_=0;chapterKnown_=chapterDisabled_=false;chapterTag_=chapterBegin_=chapterEnd_=0;indexOk_=false;header_=IndexHeader{};base_=~0u;valid_=0;}
 void unmount(){close();if(mounted_){mounted_=false;if(card_.end())lease_.release(watchy_audio::Owner::Ebook);else note("TF关断异常");}}
 bool path(char*p,size_t n,unsigned i,const char*prefix="/Books/")const{
  if(i>=bookCount_||!txtName(names_[i]))return false;const int k=snprintf(p,n,"%s%s",prefix,names_[i]);return k>0&&size_t(k)<n;
 }
 void list(){
  bookCount_=bookFocus_=0;memset(known_,0,sizeof known_);go(Screen::Shelf);File d=card_.open("/Books");
  if(!d||!d.isDirectory()){note("请建立 Books");return;}
  for(unsigned scans=0;scans<256&&bookCount_<32;++scans){
   File f=d.openNextFile();if(!f)break;const char*n=f.name();const char*last=strrchr(n,'/');if(last)n=last+1;
   if(!f.isDirectory()&&f.size()&&f.size()<=MaxBook&&txtName(n)){
    snprintf(names_[bookCount_],96,"%s",n);stripTxt(n,titles_[bookCount_],96);summary_[bookCount_][0]=0;++bookCount_;
   }f.close();
  }d.close();if(!bookCount_)note("没有 TXT");
 }
 static const char* mountRoot(){
#ifdef WATCHY_EBOOK_HOST_TEST
  return watchy_music::hostRoot();
#else
  return "/sdcard";
#endif
 }
 void markPath(char*p,size_t n,unsigned seq,bool user=false){
  snprintf(p,n,"%s/WatchyBookState/%08lx-%08lx-%03u.%s",mountRoot(),(unsigned long)id_,(unsigned long)size_,seq,user?"usr":"bkm");
 }
 bool stateDir(){return card_.exists("/WatchyBookState")||card_.mkdir("/WatchyBookState");}
 bool snapshot(bool write){
  char p[256];
  if(write){
   if(trail_.offset==saved_)return true;if(!stateDir())return false;
   for(unsigned i=seq_+1;i<=128;++i){
    markPath(p,sizeof p,i);int fd=::open(p,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0){if(errno==EEXIST)continue;return false;}
    Bookmark b{};b.identity=id_;b.size=size_;b.seq=i;b.trail=trail_;b.seal();
    bool written=::write(fd,&b,sizeof b)==sizeof b,synced=written&&::fsync(fd)==0,closed=::close(fd)==0;if(!synced||!closed)return false;
    fd=::open(p,O_RDONLY);Bookmark v{};if(fd<0)return false;bool read=::read(fd,&v,sizeof v)==sizeof v;::close(fd);if(!read||!v.valid(id_,size_)||v.seq!=i)return false;
    seq_=i;saved_=trail_.offset;return true;
   }return false;
  }
  seq_=saved_=0;if(!card_.exists("/WatchyBookState"))return true;
  for(unsigned i=128;i>0;--i){markPath(p,sizeof p,i);int fd=::open(p,O_RDONLY);if(fd<0){if(errno==ENOENT)continue;return false;}
   Bookmark b{};auto n=::read(fd,&b,sizeof b);uint8_t extra;auto tail=::read(fd,&extra,1);::close(fd);if(n<0||tail<0)return false;
   if(n==sizeof b&&tail==0&&b.seq==i&&b.valid(id_,size_)&&offsetValid(*this,size_,b.trail.offset)){trail_=b.trail;seq_=i;saved_=trail_.offset;return true;}
  }return true;
 }
 bool rawEntry(unsigned k,IndexEntry&e){
  return indexOk_&&k<header_.count&&index_.seek(sizeof(IndexHeader)+k*sizeof(IndexEntry))&&index_.read((uint8_t*)&e,sizeof e)==sizeof e&&e.valid(size_)&&offsetValid(*this,size_,e.offset);
 }
 bool entry(unsigned k,IndexEntry&e){
  if(!rawEntry(k,e))return false;
  IndexEntry adjacent{};if(k&&(!rawEntry(k-1,adjacent)||adjacent.offset>=e.offset))return false;
  if(k+1<header_.count&&(!rawEntry(k+1,adjacent)||adjacent.offset<=e.offset))return false;
  // A valid CRC is not enough: the marker must also match the current book bytes.
  uint32_t at=e.offset;unsigned skip=0;
  while(at<size_&&skip++<128){uint32_t before=at,cp=0;if(!rune(*this,size_,at,cp))return false;
   if(cp!=32&&cp!=9&&cp!=0x3000&&cp!=0xfeff){at=before;break;}}
  for(size_t i=0;e.title[i];++i){uint8_t b;if(!byte(at++,b)||b!=uint8_t(e.title[i]))return false;}
  return true;
 }
 void openIndex(const char*p){
  char ip[128];const int n=snprintf(ip,sizeof ip,"%s.wci",p);if(n<=0||size_t(n)>=sizeof ip)return;
  index_=card_.open(ip);if(!index_||index_.isDirectory()||index_.size()>sizeof(IndexHeader)+MaxChapters*sizeof(IndexEntry)){index_.close();return;}
  indexOk_=index_.read((uint8_t*)&header_,sizeof header_)==sizeof header_&&header_.valid(size_,sig_,index_.size());
  IndexEntry first{},last{};
  if(indexOk_&&header_.count&&(!entry(0,first)||!entry(header_.count-1,last)))indexOk_=false;
  if(!indexOk_){index_.close();header_=IndexHeader{};}
 }
 bool titleAt(uint32_t off,char*out,size_t n){
  if(!n)return false;out[0]=0;if(indexOk_&&header_.count){unsigned lo=0,hi=header_.count;
   while(lo<hi){unsigned mid=(lo+hi)/2;IndexEntry e{};if(!entry(mid,e))return false;if(e.offset<=off)lo=mid+1;else hi=mid;}
   if(lo){IndexEntry e{};if(!entry(lo-1,e))return false;snprintf(out,n,"%s",e.title);return true;}
  }return snippet(*this,size_,off,out,n);
 }
 bool openBook(unsigned i){
  char p[112];if(!path(p,sizeof p,i))return false;close();book_=card_.open(p);
  if(!book_||book_.isDirectory()||!book_.size()||book_.size()>MaxBook)return false;
  size_=book_.size();if(!signature(*this,size_,sig_))return false;
  // Preserve exact progress identity from the prior immersive implementation.
  id_=hash(2166136261u,p,strlen(p));const uint32_t layout=LayoutId;id_=hash(id_,&layout,sizeof layout);uint8_t b;
  for(unsigned j=0;j<size_&&j<64;++j){if(!byte(j,b))return false;id_=hash(id_,&b,1);}
  for(uint32_t j=size_>64?size_-64:0;j<size_;++j){if(!byte(j,b))return false;id_=hash(id_,&b,1);}
  trail_=Trail{};writeFault_=false;markWriteFault_=false;if(!snapshot(false))return false;openIndex(p);return true;
 }
 void refreshChapter(){
  // Only recalculate at a page-start crossing. Avoid index I/O on normal
  // page turns within the known interval, or when a bookmark is added.
  if(chapterDisabled_||!indexOk_||!header_.count)return;
  const uint32_t off=page_.start;if(chapterKnown_&&off>=chapterBegin_&&off<chapterEnd_)return;
  unsigned lo=0,hi=header_.count;IndexEntry current{},next{};
  auto invalid=[&](){
   // If index I/O fails, stop assigning chapter identities for this book.
   // Retain the last optical tag: a failure must not itself cause a full
   // refresh. Platform fault handling is independent.
   chapterDisabled_=true;chapterKnown_=false;indexOk_=false;index_.close();header_=IndexHeader{};
  };
  while(lo<hi){unsigned mid=(lo+hi)/2;IndexEntry e{};if(!entry(mid,e)){invalid();return;}if(e.offset<=off)lo=mid+1;else hi=mid;}
  if(lo&&!entry(lo-1,current)){invalid();return;}
  if(lo<header_.count&&!entry(lo,next)){invalid();return;}
  const uint32_t begin=lo?current.offset:0u,end=lo<header_.count?next.offset:size_;
  if(begin>off||end<=off){invalid();return;}
  chapterTag_=lo;chapterBegin_=begin;chapterEnd_=end;chapterKnown_=true;
 }
 bool load(){if(!page(*this,size_,trail_.offset,page_))return false;refreshChapter();return true;}
 bool save(){if(writeFault_)return false;bool ok=snapshot(true);if(!ok)writeFault_=true;return ok;}
 bool readAt(uint32_t offset,bool detail){
  Trail old=trail_;if(offset!=trail_.offset){if(!offsetValid(*this,size_,offset))return false;trail_=Trail{};trail_.offset=offset;}
  if(!load()){trail_=old;return false;}readingFromDetail_=detail;go(Screen::Reading);const bool known=loadMarks(false);note(known?"阅读中":"书签读取失败");return true;
 }
 void updateSummary(unsigned i){
  if(i>=bookCount_)return;known_[i]=true;
  if(!titleAt(trail_.offset,summary_[i],sizeof summary_[i])&&!snippet(*this,size_,trail_.offset,summary_[i],sizeof summary_[i]))snprintf(summary_[i],96,"位置未知");
  if(!summary_[i][0])snprintf(summary_[i],96,"正文开头");
 }
 void prefetch(unsigned i){
  if(i>=bookCount_||known_[i])return;
  if(openBook(i))updateSummary(i);else{known_[i]=true;snprintf(summary_[i],96,"位置未知");}
  close();
 }
 void detail(){
  if(indexOk_)snprintf(detail_,sizeof detail_,"%u章 / %lu字",unsigned(header_.count),(unsigned long)header_.characters);
  else snprintf(detail_,sizeof detail_,"章节与字数未知");
  go(Screen::Detail);
 }
 enum class MarkRead:uint8_t{Missing,Valid,Invalid,IoError};
 MarkRead readMark(unsigned slot,UserMark& b){
  if(!slot||slot>MaxMarks)return MarkRead::Invalid;
  char p[256];markPath(p,sizeof p,slot,true);
  int fd=::open(p,O_RDONLY);if(fd<0)return errno==ENOENT?MarkRead::Missing:MarkRead::IoError;
  const auto n=::read(fd,&b,sizeof b);uint8_t extra;const auto tail=::read(fd,&extra,1);const bool closed=::close(fd)==0;
  if(n<0||tail<0||!closed)return MarkRead::IoError;
  if(n!=sizeof b||tail!=0||!b.valid(id_,size_,slot))return MarkRead::Invalid;
  uint8_t first;if(!byte(b.offset,first))return MarkRead::IoError;
  return continuation(first)?MarkRead::Invalid:MarkRead::Valid;
 }
 bool loadMarks(bool labels=true){
  marksKnown_=false;marksCount_=0;
  if(!card_.exists("/WatchyBookState")){marksKnown_=true;return true;}
  for(unsigned i=1;i<=MaxMarks;++i){
   UserMark b{};auto result=readMark(i,b);if(result==MarkRead::IoError)return false;
   if(result!=MarkRead::Valid)continue; // never overwrite or delete malformed records
   marks_[marksCount_]=b.offset;markSlots_[marksCount_]=uint8_t(i);
   if(labels){markTitles_[marksCount_][0]=0;if(!titleAt(b.offset,markTitles_[marksCount_],96))snippet(*this,size_,b.offset,markTitles_[marksCount_],96);}
   ++marksCount_;
  }marksKnown_=true;return true;
 }
 bool addMark(){
  if(markWriteFault_||!loadMarks(false))return false;
  for(unsigned i=0;i<marksCount_;++i)if(marks_[i]==trail_.offset)return true;
  if(marksCount_>=MaxMarks||!stateDir())return false;
  for(unsigned i=1;i<=MaxMarks;++i){
   char p[256];markPath(p,sizeof p,i,true);int fd=::open(p,O_WRONLY|O_CREAT|O_EXCL,0600);
   if(fd<0){if(errno==EEXIST)continue;markWriteFault_=true;return false;}
   UserMark b{};b.identity=id_;b.size=size_;b.offset=trail_.offset;b.seq=i;b.seal();
   const bool written=::write(fd,&b,sizeof b)==sizeof b,synced=written&&::fsync(fd)==0,closed=::close(fd)==0;
   if(!synced||!closed){markWriteFault_=true;return false;}
   UserMark v{};if(readMark(i,v)!=MarkRead::Valid||v.offset!=trail_.offset){markWriteFault_=true;return false;}
   if(!loadMarks(false)){markWriteFault_=true;return false;}return true;
  }return false;
 }
 bool removeMark(unsigned selected){
  if(markWriteFault_||!marksKnown_||selected>=marksCount_)return false;
  const auto slot=markSlots_[selected];const auto expected=marks_[selected];
  UserMark b{};const auto before=readMark(slot,b);
  if(before!=MarkRead::Valid||b.offset!=expected){
   if(before==MarkRead::IoError)markWriteFault_=true;
   (void)loadMarks(true);menuFocus_=marksCount_?(selected<marksCount_?selected:marksCount_-1):0;
   return false;
  }
  // Only delete this validated, generated bookmark record. Never a book,
  // progress record, corrupted slot, or another marker.
  char p[256];markPath(p,sizeof p,slot,true);
  if(::unlink(p)!=0){markWriteFault_=true;return false;}
  UserMark v{};if(readMark(slot,v)!=MarkRead::Missing){markWriteFault_=true;marksKnown_=false;return false;}
  const bool ok=loadMarks(true);if(!ok){markWriteFault_=true;return false;}
  menuFocus_=marksCount_?(selected<marksCount_?selected:marksCount_-1):0;
  return true;
 }
 unsigned chapterStart()const{return hundred_*100+ten_*10;}
 bool openChapters(){
  const unsigned start=chapterStart(),end=groupEnd(header_.count,start,10);
  for(unsigned i=start;i<end;++i){IndexEntry e{};if(!entry(i,e))return false;snprintf(chapterTitles_[i-start],96,"%s",e.title);}
  go(Screen::Chapters);return true;
 }
 void toShelf(bool allowed,bool saveIfReading){
  bool ok=true;if(allowed&&mounted_&&screen_==Screen::Reading&&saveIfReading)ok=save();
  if(allowed&&mounted_&&book_)updateSummary(bookFocus_);close();go(Screen::Shelf);if(!ok)note("保存失败");
 }
 bool deleteBook(){
  // Only the explicitly selected TXT is deleted, never its sidecar or saved state.
  char p[256];const uint32_t expected=id_,expectedSize=size_;
  if(bookFocus_>=bookCount_||!txtName(names_[bookFocus_]))return false;
  const int n=snprintf(p,sizeof p,"%s/Books/%s",mountRoot(),names_[bookFocus_]);
  if(n<=0||size_t(n)>=sizeof p||!openBook(bookFocus_)||id_!=expected||size_!=expectedSize){close();go(Screen::Shelf);return false;}
  close();if(::unlink(p)!=0){go(Screen::Shelf);return false;}
  list();return true;
 }
public:
 explicit Runtime(watchy_audio::Lease& l):lease_(l){}
 bool byte(uint32_t at,uint8_t& b){if(at>=size_||!book_)return false;if(base_==~0u||at<base_||at-base_>=valid_){base_=at;size_t n=(size_-at<sizeof buffer_)?size_-at:sizeof buffer_;if(!book_.seek(at)||book_.read(buffer_,n)!=n){valid_=0;return false;}valid_=n;}b=buffer_[at-base_];return true;}
 bool active()const{return active_;}Screen screen()const{return screen_;}bool reading()const{return screen_==Screen::Reading;}
 unsigned focus()const{return screen_==Screen::Shelf?bookFocus_:menuFocus_;}
 unsigned count()const{
  switch(screen_){case Screen::Shelf:return bookCount_;case Screen::Detail:return 4;case Screen::Hundreds:return groupCount(header_.count,100);
   case Screen::Tens:return groupCount(groupEnd(header_.count,hundred_*100,100)-hundred_*100,10);
   case Screen::Chapters:return groupEnd(header_.count,chapterStart(),10)-chapterStart();case Screen::Marks:return marksKnown_?marksCount_:0;case Screen::Delete:return 2;default:return 0;}
 }
 const char* title()const{
  switch(screen_){case Screen::Shelf:return "书架";case Screen::Detail:return "书籍详情";case Screen::Hundreds:return "章节选择";case Screen::Tens:return "章节分组";case Screen::Chapters:return "章节目录";case Screen::Marks:return "书签";case Screen::Delete:return "删除确认";default:return "阅读";}
 }
 const char* bookTitle()const{return bookFocus_<bookCount_?titles_[bookFocus_]:"";}
 const char* detailText()const{return detail_;}
 const char* item(unsigned i)const{
  if(i>=count())return "";
  switch(screen_){
   case Screen::Shelf:return titles_[i];
   case Screen::Detail:{static const char* const v[]={"继续阅读","章节选择","书签","删除"};return v[i];}
   case Screen::Hundreds:snprintf(tmp_,sizeof tmp_,"%u-%u章",i*100+1,groupEnd(header_.count,i*100,100));return tmp_;
   case Screen::Tens:{unsigned start=hundred_*100+i*10;snprintf(tmp_,sizeof tmp_,"%u-%u章",start+1,groupEnd(header_.count,start,10));return tmp_;}
   case Screen::Chapters:return chapterTitles_[i];
   case Screen::Marks:snprintf(tmp_,sizeof tmp_,"%u. %s",i+1,markTitles_[i]);return tmp_;
   case Screen::Delete:return i?"确认删除":"取消";
   default:return "";
  }
 }
 const char* subtitle(unsigned i)const{return screen_==Screen::Shelf&&i<bookCount_?(known_[i]?summary_[i]:"正在读取…"):"";}
 const char* status()const{return status_;}const Page& data()const{return page_;}
 uint32_t chapterTag()const{return reading()?chapterTag_:0u;}
 bool bookmarked()const{if(!reading()||!marksKnown_)return false;for(unsigned i=0;i<marksCount_;++i)if(marks_[i]==trail_.offset)return true;return false;}
 unsigned percent()const{return size_?(page_.next>=size_?100u:unsigned(uint64_t(trail_.offset)*100/size_)):0;}
 bool expired(uint32_t now)const{return active_&&uint32_t(now-activity_)>=300000u;}
 void timeout(bool allowed){if(reading()&&mounted_&&allowed)(void)save();reset();}
 void prepareEnter(){active_=pending_=true;activity_=millis();screen_=Screen::Shelf;note("正在读取");}
 void reset(){unmount();active_=pending_=false;screen_=Screen::Shelf;}
 bool poll(bool allowed,bool ready){
  if(!active_)return false;
  if(mounted_&&!allowed){unmount();go(Screen::Shelf);note("读取已停止");return true;}
  if(pending_&&ready){pending_=false;if(!allowed||!mount()){note("TF不可用");return true;}list();return true;}
  if(mounted_&&allowed&&ready&&screen_==Screen::Shelf){unsigned start=bookFocus_>3?bookFocus_-3:0;for(unsigned i=start;i<bookCount_&&i<start+4;++i)if(!known_[i]){prefetch(i);return true;}}
  return false;
 }
 bool key(unsigned mask,bool allowed,bool longPress=false){
  if(!active_)return false;activity_=millis();
  if(mask==2){
   if(longPress&&screen_!=Screen::Shelf){toShelf(allowed&&mounted_,true);return true;}
   switch(screen_){
    case Screen::Shelf:if(longPress)return true;reset();return false;
    case Screen::Reading:{const bool ok=!allowed||!mounted_||save();if(readingFromDetail_&&book_&&allowed&&mounted_)detail();else toShelf(allowed&&mounted_,false);if(!ok)note("保存失败");return true;}
    case Screen::Detail:toShelf(allowed&&mounted_,false);return true;
    case Screen::Hundreds:detail();return true;
    case Screen::Tens:go(Screen::Hundreds);menuFocus_=hundred_;return true;
    case Screen::Chapters:go(Screen::Tens);menuFocus_=ten_;return true;
    case Screen::Marks:case Screen::Delete:detail();return true;
   }
  }
  if(!allowed||!mounted_||pending_)return true;
  if(screen_==Screen::Reading){
   if(mask==1){if(longPress)note(addMark()?"阅读中":"书签保存失败");return true;}
   Trail old=trail_;
   if(mask==4){if(!trail_.backward()){note("已到历史起点");return true;}}
   else if(mask==8){if(page_.next>=size_){note("全书结束");return true;}trail_.forward(page_.next);}
   else return true;
   if(!load()){trail_=old;unmount();go(Screen::Shelf);note("TF读取失败");}else note("阅读中");return true;
  }
  unsigned&focus=screen_==Screen::Shelf?bookFocus_:menuFocus_;
  if(mask==4){if(focus)--focus;return true;}
  if(mask==8){if(focus+1<count())++focus;return true;}
  if(mask!=1||!count())return true;
  switch(screen_){
   case Screen::Shelf:if(openBook(bookFocus_)){if(longPress)detail();else if(!readAt(trail_.offset,false)){close();note("读取失败");}}else{close();note("读取失败");}break;
   case Screen::Detail:
    if(focus==0){if(!readAt(trail_.offset,true))note("读取失败");}
    else if(focus==1){if(indexOk_&&header_.count)go(Screen::Hundreds);else note("没有章节目录");}
    else if(focus==2){const bool known=loadMarks(true);go(Screen::Marks);if(!known)note("书签读取失败");else if(!marksCount_)note("暂无书签");}
    else go(Screen::Delete);
    break;
   case Screen::Hundreds:hundred_=focus;go(Screen::Tens);break;
   case Screen::Tens:ten_=focus;if(!openChapters())note("目录读取失败");break;
   case Screen::Chapters:{IndexEntry e{};if(!entry(chapterStart()+focus,e)||!readAt(e.offset,true))note("章节读取失败");break;}
   case Screen::Marks:if(longPress){note(removeMark(focus)?(marksCount_?"书签已删除":"暂无书签"):"书签删除失败");}else if(!readAt(marks_[focus],true))note("书签读取失败");break;
   case Screen::Delete:if(!focus)detail();else note(deleteBook()?"已删除":"删除失败");break;
   default:break;
  }return true;
 }
};
}
