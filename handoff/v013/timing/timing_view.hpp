#pragma once
#include "timing_runtime.hpp"
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include "Images/menu_icons.h"
#include <cstdio>
namespace lab {
inline void timingValue(char* b,size_t n,uint32_t s){
 std::snprintf(b,n,"%02lu:%02lu:%02lu",(unsigned long)(s/3600),(unsigned long)(s/60%60),(unsigned long)(s%60));
}
inline watchy::mite_zh::RenderReport renderTiming(const timing::Runtime& t,bool alert,bool timeValid,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;using timing::Page;
 RenderReport r;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 auto label=[&](const uint8_t* icon,const char* s,bool rightSide,bool bottom){
  const int y=bottom?175:5;d.drawBitmap(rightSide?175:5,y,icon,20,20,FOREGROUND_COLOR);
  if(rightSide)right(s,173,y+16,Size::Small,104);else left(s,27,y+16,Size::Small,96);
 };
 if(alert){
  center("时间到",100,73,Size::Heading,170);
  center(t.event()==timing::Event::Both?"倒计时 / 闹铃":t.event()==timing::Event::Alarm?"闹铃":"倒计时",100,115,Size::Small,170);
  label(icon_checkmark,"关闭",false,true);
 }else if(t.page()==Page::List){
  center("计时",100,53,Size::Heading,170);
  const char* items[]={"倒计时","秒表","闹铃"};
  for(unsigned i=0;i<3;++i){const int y=86+29*i;left(items[i],22,y,Size::Small,178);
   if((i==0&&t.running())||(i==1&&t.watching())||(i==2&&t.armed()))right("开启",174,y,Size::Small,122);
   if(i==t.focus())for(int py=y-16;py<=y+4;++py)for(int px=9;px<=190;++px)frame.pixel(px,py,!frame.ink(px,py));
  }
  label(icon_checkmark,"选择",false,true);label(icon_left,"返回",false,false);label(icon_up,"上",true,false);label(icon_down,"下",true,true);
 }else {
  char b[24];const bool timer=t.page()==Page::Countdown,watch=t.page()==Page::Stopwatch;
  center(timer?"倒计时":watch?"秒表":"闹铃",100,60,Size::Small,170);
  if(timer||watch){
   timingValue(b,sizeof b,timer?t.remaining():t.elapsed());
   center(b,100,107,Size::Numeric,186);
   const bool running=timer?t.running():t.watching();
   center(running?"开启":"暂停",100,143,Size::Small,160);
   label(icon_checkmark,running?"暂停":"开始",false,true);
   if(!running){label(icon_up,timer?"加时":"清零",true,false);if(timer)label(icon_down,"减时",true,true);}
  }else{
   std::snprintf(b,sizeof b,"%02u:%02u",unsigned(t.alarmMinute()/60),unsigned(t.alarmMinute()%60));
   center(b,100,107,Size::Numeric,186);
   center(!timeValid?"时钟未同步":t.armed()?"已开启":"未开启",100,143,Size::Small,170);
   if(timeValid||t.armed())label(icon_checkmark,t.armed()?"关闭":"开启",false,true);
   if(!t.armed()){label(icon_up,"小时",true,false);label(icon_down,"分钟",true,true);}
  }
  label(icon_left,"返回",false,false);
 }
 const auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;
 r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;r.fallbackDynamicGlyphs=z.fallbackDynamic;
 r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
