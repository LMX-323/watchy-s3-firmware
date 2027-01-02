#include "ebook_view.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <fstream>
#include <string>
#include <iterator>
using namespace watchy;
struct Model{
 bool isReading=false,marked=false;watchy_ebook::Page p{};const char* message=nullptr;
 bool reading()const{return isReading;}bool bookmarked()const{return marked;}watchy_ebook::Screen screen()const{return isReading?watchy_ebook::Screen::Reading:watchy_ebook::Screen::Shelf;} unsigned count()const{return 1;}unsigned focus()const{return 0;}
 const char* title()const{return "书架";}const char* bookTitle()const{return "西游记";}const char* detailText()const{return "100章";}const char* subtitle(unsigned)const{return "第一回 示例摘要";}
 const char* item(unsigned)const{return "西游记 Journey to the West";}const char* status()const{return message?message:isReading?"阅读中":"";}unsigned percent()const{return 42;}const watchy_ebook::Page& data()const{return p;}
};
struct Reader{std::string bytes;bool byte(uint32_t i,uint8_t&b){if(i>=bytes.size())return false;b=uint8_t(bytes[i]);return true;}};
int main(int argc,char**argv){
 State s{};mite::Peripherals p{};mite2::Navigator n;n.dispatch(Button::Menu,s,p);assert(n.state().page==mite::Page::Grid);
 for(unsigned i=0;i<8;++i)n.dispatch(Button::Down,s,p);assert(n.state().focus==8);
 hal::Frame frame;auto r=mite_zh::render(s,false,p,n,frame,mite2::Gate::Interactive);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 n.dispatch(Button::Down,s,p);assert(n.state().focus==0);n.dispatch(Button::Up,s,p);assert(n.state().focus==8);
 n.dispatch(Button::Menu,s,p);assert(n.state().page==mite::Page::Ebook);
 Model m;for(unsigned i=0;i<watchy_ebook::Rows;i++){auto& row=m.p.rows[i];for(unsigned j=0;j<12;j++)row.cells[row.count++]={0x4e2d,uint8_t(j*2)};}
 r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"bookshelf clip=%u static=%u side=%u\n",r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);assert(r.rendered);
 m.isReading=true;r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"page clip=%u static=%u side=%u\n",r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);assert(r.rendered);
 // The bookmark changes only the small footer rectangle; body and progress remain byte-identical.
 hal::Frame unmarked=frame;m.marked=true;r=lab::renderEbook(m,frame);assert(r.rendered);
 unsigned ink=0;for(int y=0;y<200;++y)for(int x=0;x<200;++x){bool diff=frame.ink(x,y)!=unmarked.ink(x,y);if(diff){assert(x>=5&&x<=13&&y>=189&&y<=197);assert(frame.ink(x,y));++ink;}}
 assert(ink>20&&ink<81);m.marked=false;
 for(const char* msg: {"已保存","保存失败","已到历史起点","全书结束"} ){m.message=msg;r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"status %s clip=%u static=%u\n",msg,r.clippedPixels,r.missingStaticGlyphs);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);}
 // Render a mixed page with shared, supplementary, rare and unavailable characters.
 m.message=nullptr;m.p=watchy_ebook::Page{};
 const uint32_t mixed[]={0x4e2d,0x84cb,0xfe54,0x10ffff,'A','W'};
 for(unsigned i=0,col=0;i<6;i++){m.p.rows[0].cells[m.p.rows[0].count++]={mixed[i],uint8_t(col)};col+=watchy_ebook::width(mixed[i]);}
 assert(mite_zh::ebookSharedHas(0x4e2d)&&watchy_ebook::pixelGlyph(0x84cb)&&watchy_ebook::rareGlyph(0xfe54));
 assert(!mite_zh::ebookSharedHas(0x10ffff)&&!watchy_ebook::pixelGlyph(0x10ffff)&&!watchy_ebook::rareGlyph(0x10ffff));
 r=lab::renderEbook(m,frame);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 if(argc==2){
  std::ifstream in(argv[1],std::ios::binary);Reader book;book.bytes.assign(std::istreambuf_iterator<char>(in),{});assert(!book.bytes.empty());
  uint32_t at=0,pages=0;uint64_t shared=0,extra=0,rare=0,unknown=0;
  while(at<book.bytes.size()){
   assert(watchy_ebook::page(book,book.bytes.size(),at,m.p)&&m.p.next>at);
   for(const auto& row:m.p.rows)for(unsigned j=0;j<row.count;++j){
    auto cp=row.cells[j].cp;if(mite_zh::ebookSharedHas(cp))++shared;
    else if(watchy_ebook::pixelGlyph(cp))++extra;else if(watchy_ebook::rareGlyph(cp))++rare;else ++unknown;
   }
   r=lab::renderEbook(m,frame);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
   at=m.p.next;++pages;
  }
  printf("book actual rendered %u pages; shared=%llu extra=%llu rare=%llu replacement=%llu\n",pages,(unsigned long long)shared,(unsigned long long)extra,(unsigned long long)rare,(unsigned long long)unknown);
  assert(unknown==0);
 }
 n.dispatch(Button::Back,s,p);assert(n.state().page==mite::Page::Grid);
 puts("ebook actual grid/nav + bookshelf/page draw PASS");
}
