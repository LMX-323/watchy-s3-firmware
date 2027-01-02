#define WATCHY_EBOOK_HOST_TEST 1
#include "ebook_runtime.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using namespace watchy_ebook;
void choose(Runtime&r,unsigned i,bool hold=false){while(r.focus()<i)assert(r.key(8,true));while(r.focus()>i)assert(r.key(4,true));assert(r.key(1,true,hold));}
void enter(Runtime&r){r.prepareEnter();assert(r.poll(true,true));assert(r.screen()==Screen::Shelf);}
void back(Runtime&r,bool hold=false){assert(r.key(2,true,hold));}
unsigned files(fs::path p,const char*ext){unsigned n=0;if(fs::exists(p))for(auto&e:fs::directory_iterator(p))if(e.path().extension()==ext)++n;return n;}
fs::path slot(fs::path p,const char*suffix){for(auto&e:fs::directory_iterator(p)){auto n=e.path().filename().string(),v=std::string(suffix);if(n.size()>=v.size()&&n.substr(n.size()-v.size())==v)return e.path();}return {};}
void detailMarks(Runtime&r){assert(r.screen()==Screen::Shelf);choose(r,0,true);assert(r.screen()==Screen::Detail);choose(r,2);assert(r.screen()==Screen::Marks);}
int main(){
 fs::path root=watchy_music::hostRoot(),books=root/"Books",state=root/"WatchyBookState";
 fs::create_directory(books);auto book=books/"synthetic.txt";assert(!fs::exists(book));
 {std::ofstream out(book);for(unsigned i=0;i<200;++i)out<<"第"<<i<<"页：测试文本，用于书签持久化和翻页回归。\n"; }
 const auto bookBytes=fs::file_size(book);
 watchy_audio::Lease lease;Runtime r(lease);enter(r);assert(r.poll(true,true));choose(r,0);assert(r.reading()&&!r.bookmarked());
 const auto start=r.data().start;
 assert(r.key(1,true)&&r.data().start==start&&!r.bookmarked()&&!fs::exists(state)); // short confirm has no storage effect
 for(unsigned i=0;i<MaxMarks;++i){
  assert(!r.bookmarked());const auto off=r.data().start;assert(r.key(1,true,true)&&r.bookmarked());
  assert(files(state,".usr")==i+1&&files(state,".bkm")==0);
  assert(r.key(1,true,true)&&r.bookmarked()&&files(state,".usr")==i+1); // duplicate
  assert(r.key(8,true)&&r.data().start>off&&!r.bookmarked());
 }
 assert(r.key(1,true,true)&&!r.bookmarked()&&files(state,".usr")==MaxMarks&&std::string(r.status())=="书签保存失败");
 const auto last=r.data().start;back(r);assert(r.screen()==Screen::Shelf&&files(state,".bkm")>=1); // progress independent of star
 r.reset();enter(r);choose(r,0);assert(r.data().start==last&&!r.bookmarked());back(r);
 detailMarks(r);assert(r.count()==MaxMarks);auto first=slot(state,"-001.usr");assert(!first.empty());
 choose(r,0,true);assert(r.count()==MaxMarks-1&&!fs::exists(first)); // long confirm deletes selected only
 auto second=slot(state,"-002.usr");assert(!second.empty());
 {std::fstream f(second,std::ios::in|std::ios::out|std::ios::binary);f.seekp(-1,std::ios::end);char bad=0;f.write(&bad,1);}
 choose(r,0,true);assert(fs::exists(second)&&files(state,".usr")==MaxMarks-1&&r.count()==MaxMarks-2); // invalid CRC never deleted
 // Deletion failure must retain the record and report failure, not fake success.
 auto third=slot(state,"-003.usr");assert(!third.empty());
 fs::permissions(state,fs::perms::owner_read|fs::perms::owner_exec,fs::perm_options::replace);
 choose(r,0,true);assert(fs::exists(third)&&std::string(r.status())=="书签删除失败");
 fs::permissions(state,fs::perms::owner_all,fs::perm_options::replace);
 back(r,true);detailMarks(r);choose(r,0,true);assert(!fs::exists(third));
 back(r,true);choose(r,0);assert(r.data().start==last&&!r.bookmarked());
 // Add failure locks bookmark writes only; progress still saves after storage is restored.
 fs::permissions(state,fs::perms::owner_read|fs::perms::owner_exec,fs::perm_options::replace);
 assert(r.key(1,true,true)&&!r.bookmarked()&&std::string(r.status())=="书签保存失败");
 fs::permissions(state,fs::perms::owner_all,fs::perm_options::replace);
 const unsigned countBefore=files(state,".usr");assert(r.key(8,true));
 const auto after=r.data().start;back(r);r.reset();enter(r);choose(r,0);assert(r.data().start==after&&!r.bookmarked());
 // Deleted slots are reusable on the next session, corrupted slot remains occupied.
 assert(r.key(1,true,true)&&r.bookmarked()&&files(state,".usr")==countBefore+1&&fs::exists(second));
 back(r);detailMarks(r);assert(r.count()==MaxMarks-2);back(r,true);r.reset();
 assert(fs::exists(book)&&fs::file_size(book)==bookBytes&&lease.owner()==watchy_audio::Owner::None);
 HoldKey h;assert(h.route(1,1,100)==0);assert(h.route(0,1,599)==0);assert(h.route(0,1,600)==0x81);assert(h.route(0,1,1300)==0);assert(h.route(0,0,1400)==0);
 assert(h.route(1,1,1500)==0);assert(h.route(0,0,1550)==1);assert(h.route(0,0,1600)==0);
 std::cout<<"bookmark short/long, star, max32, duplicate, CRC corruption, unlink failure, write failure, slot reuse, progress persistence PASS\n";
}
