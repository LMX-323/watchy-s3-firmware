#define WATCHY_EBOOK_HOST_TEST 1
#include "ebook_runtime.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace watchy_ebook;
namespace fs=std::filesystem;
struct Text{std::string s;bool byte(uint32_t off,uint8_t&v){if(off>=s.size())return false;v=uint8_t(s[off]);return true;}};
int main(){
 const fs::path books=fs::path(watchy_music::hostRoot())/"Books";
 assert(fs::create_directory(books));
 Text content{"第一章 示例\n"};for(int i=0;i<65;++i)content.s+="清风明月山水如画溪流花草\n";
 const uint32_t marker=content.s.size();content.s+="第二章 示例\n";
 for(int i=0;i<65;++i)content.s+="清风明月山水如画溪流花草\n";
 for(auto name:{"a-index.txt","b-plain.txt"}){std::ofstream f(books/name,std::ios::binary);f<<content.s;}
 IndexHeader h;h.size=content.s.size();assert(signature(content,h.size,h.signature));h.count=2;h.seal();
 IndexEntry e[2];strcpy(e[0].title,"第一章 示例");strcpy(e[1].title,"第二章 示例");e[1].offset=marker;for(auto&i:e)i.seal();
 {std::ofstream f(books/"a-index.txt.wci",std::ios::binary);f.write((char*)&h,sizeof h);f.write((char*)e,sizeof e);}
 watchy_audio::Lease lease;Runtime r(lease);r.prepareEnter();assert(r.poll(true,true)&&r.count()==2);
 if(strcmp(r.item(r.focus()),"a-index"))assert(r.key(8,true));assert(!strcmp(r.item(r.focus()),"a-index"));
 assert(r.key(1,true)&&r.reading()&&r.chapterTag()==1);
 unsigned n=0;while(r.chapterTag()==1&&n++<20)assert(r.key(8,true));
 assert(n>1&&n<20&&r.chapterTag()==2&&r.data().start>=marker);
 assert(r.key(4,true)&&r.chapterTag()==1&&r.data().start<marker);
 assert(r.key(8,true)&&r.chapterTag()==2);
 assert(r.key(1,true,true)&&r.bookmarked()&&r.chapterTag()==2);
 assert(r.key(2,true)&&r.screen()==Screen::Shelf&&r.chapterTag()==0);
 assert(r.key(1,true)&&r.reading()&&r.chapterTag()==2);
 assert(r.key(2,true)&&r.screen()==Screen::Shelf);
 if(strcmp(r.item(r.focus()),"b-plain"))assert(r.key(r.focus()?4:8,true));
 assert(!strcmp(r.item(r.focus()),"b-plain")&&r.key(1,true)&&r.reading()&&r.chapterTag()==0);
 for(unsigned i=0;i<8;++i){assert(r.key(8,true)&&r.chapterTag()==0);}
 assert(r.key(4,true)&&r.chapterTag()==0);
 assert(r.key(2,true)&&r.chapterTag()==0);
 r.reset();
 std::cout<<"PASS indexed sequential forward/back boundary, bookmark stable chapter tag, resume, unindexed page turns\n";
}
