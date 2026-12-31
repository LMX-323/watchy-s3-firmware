#pragma once
#include "music_core.hpp"
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include "Images/menu_icons.h"
namespace lab {
template<class Model> inline watchy::mite_zh::RenderReport renderMusic(Model& music,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;
 RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 const Size sm=Size::Small;using V=typename Model::View;
 auto label=[&](const uint8_t* icon,const char* s,bool rightSide,bool bottom){
  const int y=bottom?175:5;d.drawBitmap(rightSide?175:5,y,icon,20,20,FOREGROUND_COLOR);
  if(rightSide)right(s,173,y+16,sm,104);else left(s,27,y+16,sm,96);
 };
 label(icon_left,"返回",false,false);label(icon_up,"上",true,false);label(icon_down,"下",true,true);label(icon_checkmark,music.view()==V::Playing?"停止":music.view()==V::Create?"确定":"选择",false,true);
 d.drawFastHLine(8,23,184,FOREGROUND_COLOR);d.drawFastHLine(8,170,184,FOREGROUND_COLOR);
 if(music.view()==V::Playing){
  center("播放中",100,52,Size::Heading,172);preview(music.title(),watchy_music::kName,10,81,2,190);center("播放中",100,127,sm,174);
 }else if(music.view()==V::Create){
  center("新建歌单",100,62,sm,180);center("确认创建",100,106,sm,176);center("返回取消",100,137,sm,176);
 }else{
  preview(music.title(),watchy_music::kName,10,44,1,190);
  const unsigned first=music.focus()>3?music.focus()-3:0;
  for(unsigned i=first;i<music.count()&&i<first+4;i++){
   const int y=65+24*(i-first);preview(music.item(i),watchy_music::kName,16,y,1,187);
   if(i==music.focus())for(int py=y-14;py<=y+3;py++)for(int px=8;px<=190;px++)frame.pixel(px,py,!frame.ink(px,py));
  }
  preview(music.status(),32,10,163,1,190);
 }
 const auto stats=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+stats.clipped;r.missingStaticGlyphs=stats.missingStatic;r.fallbackDynamicGlyphs=stats.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
