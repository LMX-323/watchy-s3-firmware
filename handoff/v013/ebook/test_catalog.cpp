#define WATCHY_EBOOK_HOST_TEST 1
#include "ebook_runtime.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
#include <filesystem>
#ifdef WATCHY_EBOOK_RENDER_TEST
#include "ebook_view.hpp"
#endif
using namespace watchy_ebook;
void check(Runtime&r){
#ifdef WATCHY_EBOOK_RENDER_TEST
 watchy::hal::Frame frame;auto q=lab::renderEbook(r,frame);assert(q.rendered&&!q.clippedPixels&&!q.missingStaticGlyphs&&!q.forbiddenCalls);
#else
 (void)r;
#endif
}
void enter(Runtime&r){r.prepareEnter();assert(r.poll(true,true));assert(r.screen()==Screen::Shelf);}
void choose(Runtime&r,unsigned i,bool hold=false){while(r.focus()<i)assert(r.key(8,true));while(r.focus()>i)assert(r.key(4,true));assert(r.key(1,true,hold));check(r);}
void back(Runtime&r,bool hold=false){assert(r.key(2,true,hold));check(r);}
void gotoChapter(Runtime&r,unsigned chapter){
 choose(r,1);assert(r.screen()==Screen::Hundreds);
 choose(r,(chapter-1)/100);assert(r.screen()==Screen::Tens);
 choose(r,((chapter-1)%100)/10);assert(r.screen()==Screen::Chapters);
 choose(r,(chapter-1)%10);assert(r.screen()==Screen::Reading);
}
int main(int argc,char**argv){
 assert(argc==2);const unsigned chapters=std::stoul(argv[1]);assert(chapters>=101);
 assert(groupCount(1661,100)==17&&groupEnd(1661,1600,100)==1661&&groupCount(61,10)==7);
 HoldKey h;assert(h.route(1,1,100)==0&&h.route(0,1,599)==0&&h.route(0,0,600)==1);
 assert(h.route(1,1,700)==0&&h.route(0,1,1200)==0x81&&h.route(0,1,1300)==0&&h.route(0,0,1400)==0);
 assert(h.route(2,2,1500)==0&&h.route(0,3,1550)==0&&h.route(0,0,1600)==0);
 assert(h.route(2,0,1700)==2);
 watchy_audio::Lease lease;Runtime r(lease);enter(r);assert(r.count()>=1);assert(r.poll(true,true));check(r);
 assert(strstr(r.item(0),".txt")==nullptr&&strlen(r.subtitle(0))>0);
 choose(r,0,true);assert(r.screen()==Screen::Detail&&strstr(r.detailText(),"章"));
 for(unsigned c:{1u,100u,101u,chapters}){gotoChapter(r,c);assert(r.data().start<r.data().next&&r.chapterTag()==c);std::cout<<"chapter "<<c<<" offset "<<r.data().start<<"\n";if(c==chapters){assert(!r.bookmarked());assert(r.key(1,true)&&!r.bookmarked());assert(r.key(1,true,true)&&r.bookmarked());assert(r.key(1,true,true)&&r.bookmarked());check(r);}back(r);assert(r.screen()==Screen::Detail);}
 choose(r,2);assert(r.screen()==Screen::Marks&&r.count()==1);choose(r,0);assert(r.screen()==Screen::Reading&&r.bookmarked());back(r,true);assert(r.screen()==Screen::Shelf);
 // Return opens the persisted last reading page, not the beginning.
 choose(r,0);assert(r.screen()==Screen::Reading&&r.bookmarked());assert(r.data().start>0);back(r,true);
 r.reset();enter(r);choose(r,0,true);choose(r,2);assert(r.count()==1);choose(r,0,true);assert(r.screen()==Screen::Marks&&r.count()==0);back(r);
 choose(r,0);assert(r.screen()==Screen::Reading&&!r.bookmarked());back(r);
 // Default delete action is Cancel; test never deletes the supplied book.
 choose(r,3);assert(r.screen()==Screen::Delete&&r.focus()==0);choose(r,0);assert(r.screen()==Screen::Detail);
 back(r,true);assert(r.screen()==Screen::Shelf);r.reset();
 assert(lease.owner()==watchy_audio::Owner::None);
 std::cout<<"catalog, chapter navigation, bookmarks, resume, safe cancel, key hold PASS\n";
}
