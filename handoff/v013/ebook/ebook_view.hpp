#pragma once
#include "ebook_core.hpp"
#include "ebook_catalog.hpp"
#include "ebook_font.inc"
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include "Images/menu_icons.h"
namespace lab {
inline void ebookGlyph(uint32_t cp,int x,int y){
 if(cp==32)return;
 if(watchy::mite_zh::ebookSharedGlyph(cp,x,y))return;
 const uint8_t* bits=watchy_ebook::glyph(cp);
 for(unsigned r=0;r<16;++r)for(unsigned c=0;c<16;++c)
  if(bits[r*2+c/8]&(0x80u>>(c%8)))mDisplay.drawPixel(x+c,y+r,FOREGROUND_COLOR);
}
inline void ebookLine(const char*s,int x,int y,unsigned columns){
 if(!s)return;
 struct R{const char*s;bool byte(uint32_t i,uint8_t& b){b=uint8_t(s[i]);return true;}}r{s};
 const uint32_t n=strlen(s);uint32_t pos=0;unsigned col=0;
 struct Part{uint32_t cp;unsigned col;}parts[24];unsigned used=0;
 while(pos<n&&used<24){uint32_t cp;const uint32_t start=pos;if(!watchy_ebook::rune(r,n,pos,cp))break;const auto w=watchy_ebook::width(cp);
  if(col+w>columns){pos=start;break;}parts[used++]={cp,col};col+=w;
 }
 if(pos<n&&columns>=2){while(used&&parts[used-1].col+watchy_ebook::width(parts[used-1].cp)>columns-2)--used;col=used?parts[used-1].col+watchy_ebook::width(parts[used-1].cp):0;parts[used++]={0x2026,col};}
 for(unsigned i=0;i<used;++i)ebookGlyph(parts[i].cp,x+parts[i].col*8,y);
}
template<class Model> inline watchy::mite_zh::RenderReport renderEbook(Model& m,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;using S=watchy_ebook::Screen;RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 auto label=[&](const uint8_t* icon,const char*s,bool rt,bool bottom){const int y=bottom?179:2;d.drawBitmap(rt?175:5,y,icon,20,20,FOREGROUND_COLOR);if(rt)right(s,173,y+15,Size::Small,107);else left(s,27,y+15,Size::Small,100);};
 auto highlight=[&](int y,int height){for(int py=y;py<y+height;++py)for(int px=5;px<195;++px)frame.pixel(px,py,!frame.ink(px,py));};
 if(m.reading()){
  // Unchanged approved immersive page.
  for(unsigned i=0;i<watchy_ebook::Rows;++i){const auto& line=m.data().rows[i];for(unsigned j=0;j<line.count;++j)ebookGlyph(line.cells[j].cp,4+line.cells[j].column*8,2+i*17);}
  char pc[12];snprintf(pc,sizeof pc,"%u%%",m.percent());right(pc,194,197,Size::Small,140);
  const bool marked=m.bookmarked();
  if(marked){
   // A native filled 9×9 five-point star, entirely in the vacant footer.
   static constexpr uint16_t star[9]={0x010,0x010,0x038,0x1ff,0x0fe,0x07c,0x07c,0x0ee,0x082};
   for(unsigned y=0;y<9;++y)for(unsigned x=0;x<9;++x)if(star[y]&(0x100u>>x))d.drawPixel(5+x,189+y,FOREGROUND_COLOR);
  }
  if(strcmp(m.status(),"阅读中")&&*m.status())ebookLine(m.status(),marked?20:5,181,marked?14:16);
 }else{
  label(icon_left,"返回",false,false);label(icon_up,"上",true,false);label(icon_down,"下",true,true);label(icon_checkmark,"选择",false,true);
  center(m.title(),100,17,Size::Small,94);
  if(m.screen()==S::Shelf){
   const unsigned start=m.focus()>3?m.focus()-3:0;
   for(unsigned i=start;i<m.count()&&i<start+4;++i){
    int y=26+34*(i-start);ebookLine(m.item(i),10,y,22);
    char sub[128];snprintf(sub,sizeof sub,"已读到：%s",m.subtitle(i));ebookLine(sub,10,y+16,22);
    if(i==m.focus())highlight(y-1,33);
   }
  }else if(m.screen()==S::Detail){
   ebookLine(m.bookTitle(),9,27,22);ebookLine(m.detailText(),9,46,22);
   for(unsigned i=0;i<4;++i){int y=66+23*i;ebookLine(m.item(i),10,y,22);if(i==m.focus())highlight(y-1,18);}
  }else if(m.screen()==S::Delete){
   ebookLine(m.bookTitle(),9,28,22);ebookLine("仅删除本书TXT",9,49,22);
   ebookLine("删除后不可恢复",9,68,22);
   for(unsigned i=0;i<2;++i){int y=95+25*i;ebookLine(m.item(i),10,y,22);if(i==m.focus())highlight(y-1,19);}
  }else{
   const unsigned start=m.focus()>7?m.focus()-7:0;
   for(unsigned i=start;i<m.count()&&i<start+8;++i){int y=26+17*(i-start);ebookLine(m.item(i),10,y,22);if(i==m.focus())highlight(y-1,16);}
  }
  if(*m.status())ebookLine(m.status(),8,163,22);
 }
 const auto stat=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+stat.clipped;r.missingStaticGlyphs=stat.missingStatic;r.fallbackDynamicGlyphs=stat.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
