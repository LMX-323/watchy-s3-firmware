#pragma once
#include "ebook_core.hpp"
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
template<class Model> inline watchy::mite_zh::RenderReport renderEbook(Model& m,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 auto label=[&](const uint8_t* icon,const char*s,bool rt,bool bottom){const int y=bottom?179:2;d.drawBitmap(rt?175:5,y,icon,20,20,FOREGROUND_COLOR);if(rt)right(s,173,y+15,Size::Small,107);else left(s,27,y+15,Size::Small,100);};
 if(m.reading()){
  // Full content area; physical buttons still retain all original functions.
  for(unsigned i=0;i<watchy_ebook::Rows;++i){const auto& line=m.data().rows[i];for(unsigned j=0;j<line.count;++j)ebookGlyph(line.cells[j].cp,4+line.cells[j].column*8,2+i*17);}
  char pc[12];snprintf(pc,sizeof pc,"%u%%",m.percent());right(pc,194,197,Size::Small,140);
  // No constant reading-status label. Retain feedback for save/error only.
  if(strcmp(m.status(),"阅读中")&&*m.status())left(m.status(),5,197,Size::Small,145);
 }else{
  label(icon_left,"返回",false,false);label(icon_up,"上",true,false);label(icon_down,"下",true,true);label(icon_checkmark,"选择",false,true);
  ebookGlyph(0x7535,76,26);ebookGlyph(0x5b50,92,26);ebookGlyph(0x4e66,108,26);unsigned start=m.focus()>4?m.focus()-4:0;
  for(unsigned i=start;i<m.count()&&i<start+5;++i){const int y=53+21*(i-start);const char* title=m.item(i);uint32_t off=0;struct TextReader{const char* s;bool byte(uint32_t i,uint8_t&b){b=uint8_t(s[i]);return true;}} tr{title};unsigned col=0;while(off<strlen(title)){uint32_t cp=0;if(!watchy_ebook::rune(tr,strlen(title),off,cp)||col+watchy_ebook::width(cp)>22)break;ebookGlyph(cp,12+col*8,y);col+=watchy_ebook::width(cp);}if(i==m.focus())for(int py=y-1;py<y+17;++py)for(int px=8;px<192;++px)frame.pixel(px,py,!frame.ink(px,py));}
 }
 // Bookshelf status uses full CJK font, not restricted static UI subset.
 if(!m.reading()){const char* st=m.status();struct TextReader{const char* s;bool byte(uint32_t i,uint8_t&b){b=uint8_t(s[i]);return true;}} tr{st};uint32_t off=0;unsigned col=0;const int sy=157;
 while(off<strlen(st)&&col<15){uint32_t cp=0;if(!watchy_ebook::rune(tr,strlen(st),off,cp)||col+watchy_ebook::width(cp)>15)break;ebookGlyph(cp,8+col*8,sy);col+=watchy_ebook::width(cp);}}
 const auto stat=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+stat.clipped;r.missingStaticGlyphs=stat.missingStatic;r.fallbackDynamicGlyphs=stat.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
