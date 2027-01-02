#include "ebook_view.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace watchy;
struct Model{
 bool isReading=false;watchy_ebook::Page p{};const char* message=nullptr;
 bool reading()const{return isReading;}unsigned count()const{return 1;}unsigned focus()const{return 0;}
 const char* item(unsigned)const{return "西游记 Journey to the West";}const char* status()const{return message?message:isReading?"阅读中":"选择书籍";}unsigned percent()const{return 42;}const watchy_ebook::Page& data()const{return p;}
};
int main(){
 State s{};mite::Peripherals p{};mite2::Navigator n;n.dispatch(Button::Menu,s,p);assert(n.state().page==mite::Page::Grid);
 for(unsigned i=0;i<8;++i)n.dispatch(Button::Down,s,p);assert(n.state().focus==8);
 hal::Frame frame;auto r=mite_zh::render(s,false,p,n,frame,mite2::Gate::Interactive);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);
 n.dispatch(Button::Down,s,p);assert(n.state().focus==0);n.dispatch(Button::Up,s,p);assert(n.state().focus==8);
 n.dispatch(Button::Menu,s,p);assert(n.state().page==mite::Page::Ebook);
 Model m;for(unsigned i=0;i<watchy_ebook::Rows;i++){auto& row=m.p.rows[i];for(unsigned j=0;j<12;j++)row.cells[row.count++]={0x4e2d,uint8_t(j*2)};}
 r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"bookshelf clip=%u static=%u side=%u\n",r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);assert(r.rendered);
 m.isReading=true;r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"page clip=%u static=%u side=%u\n",r.clippedPixels,r.missingStaticGlyphs,r.forbiddenCalls);assert(r.rendered);
 for(const char* msg: {"已保存","保存失败","已到历史起点","全书结束"}){m.message=msg;r=lab::renderEbook(m,frame);if(!r.rendered)fprintf(stderr,"status %s clip=%u static=%u\n",msg,r.clippedPixels,r.missingStaticGlyphs);assert(r.rendered&&!r.clippedPixels&&!r.missingStaticGlyphs&&!r.forbiddenCalls);}
 n.dispatch(Button::Back,s,p);assert(n.state().page==mite::Page::Grid);
 puts("ebook actual grid/nav + bookshelf/page draw PASS");
}
