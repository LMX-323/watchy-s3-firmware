#pragma once
#include "settings_list.hpp"
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
namespace lab {
// A separate Latin-only value shares the 12px Chinese row's optical center;
// mixed strings already get the standard alignment overlay.
inline int settingsRowBaseline(const char* text,int baseline){
 if(!text||!*text)return baseline;
 for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p)
  if(*p>=128)return baseline;
 return baseline-2;
}
inline watchy::mite_zh::RenderReport renderSettingsList(const SettingsList& list,const SettingsData& data,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;
 RenderReport report;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 const auto rows=settingsRows(list.page(),data);const auto focus=list.focus(rows),first=list.first(rows);
 const Size sz=Size::Small;
 center("设置",100,44,Size::Heading,160);
 center(list.page()==SettingsPage::Root?"选择":settingsTitle(list.page()),100,62,sz);
 d.drawFastHLine(8,68,184,FOREGROUND_COLOR);d.drawFastHLine(8,170,184,FOREGROUND_COLOR);
 left("返回",4,16,sz,85);
 if(focus>0)right("上移",196,16,sz,115);
 if(focus+1<rows.count)right("下移",196,191,sz,115);
 if(rows.count&&rows.row[focus].action!=SettingsIntent::None)left("选择",4,191,sz,99);
 for(unsigned i=first;i<rows.count&&i<first+SettingsList::visible;++i){
  const auto& row=rows.row[i];const int y=87+25*(i-first);
  left(row.label,20,settingsRowBaseline(row.label,y),sz,114);right(row.value,186,settingsRowBaseline(row.value,y),sz,115);
  if(i==focus){
   // Original MiteOS-style reverse selection. Only the bounded current row
   // is inverted in the canonical framebuffer; glyph and icon assets unchanged.
   for(int py=y-15;py<=y+3;++py)for(int px=8;px<=190;++px)
    frame.pixel(px,py,!frame.ink(px,py));
  }
 }
 if(rows.count>SettingsList::visible){
  constexpr int top=73,height=93;
  const int thumb=height*SettingsList::visible/rows.count;
  const int y=top+(height-thumb)*first/(rows.count-SettingsList::visible);
  d.drawFastVLine(195,top,height,FOREGROUND_COLOR);d.fillRect(193,y,4,thumb,FOREGROUND_COLOR);
 }
 const auto z=textStats();report.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;report.clippedPixels=d.clipAttempts+z.clipped;
 report.missingStaticGlyphs=z.missingStatic;report.fallbackDynamicGlyphs=z.fallbackDynamic;
 report.rendered=!report.forbiddenCalls&&!report.clippedPixels&&!report.missingStaticGlyphs;d.unbind();return report;
}
}
