#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include <cstring>
#include <cstdio>
#include "display_preferences.hpp"
namespace lab {
struct MaintenanceView {
  bool usb=false,valid=false,prefKnown=false,pref=false,held=false;
  const char* source="none";
  const char* wake="reset";
};
// Same ZLabs renderer/font, 200x200 bounded static labels. No actual hardware I/O.
inline watchy::mite_zh::RenderReport renderMaintenance(const MaintenanceView& v,watchy::hal::Frame& frame){
  using namespace watchy::mite_zh;
  RenderReport r;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
  d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
  const Size sz=Size::Small;
  center("设置",100,44,Size::Heading);
  center("电脑连接",100,62,sz);
  d.drawFastHLine(8,68,184,FOREGROUND_COLOR);
  left(v.usb?"USB 已连接":"USB 未连接",12,86,sz);
  const bool rtc=!strcmp(v.source,"rtc-warm")||!strcmp(v.source,"rtc-deep");
  left(!v.valid?"时间 未同步":rtc?"时间来源 RTC":"时间来源 USB",12,105,sz);
  left(!v.prefKnown?"深睡 未设置":v.pref?"深睡 已开启":"深睡 已关闭",12,124,sz);
  const char* w=!strcmp(v.wake,"timer")?"唤醒 定时":!strcmp(v.wake,"keys")?"唤醒 按键":"唤醒 重启";
  left(w,12,143,sz);
  left(v.held?"当前保持清醒":"保持清醒 60s",12,162,sz);
  d.drawFastHLine(8,170,184,FOREGROUND_COLOR);
  left("返回",4,16,sz,85);right("开启",196,16,sz,115);
  left("保持清醒",4,191,sz,99);right("关闭",196,191,sz,115);
  auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;
  r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;
  r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;
  d.unbind();return r;
}
inline watchy::mite_zh::RenderReport renderDisplayMenu(bool edit,const DisplayPreferences& pref,watchy::hal::Frame& frame){
  using namespace watchy::mite_zh;
  RenderReport r;auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
  d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
  const Size sz=Size::Small;
  center("设置",100,44,Size::Heading);
  center(edit?"显示":"选择",100,62,sz);
  d.drawFastHLine(8,68,184,FOREGROUND_COLOR);
  if(edit){
    char face[40];std::snprintf(face,sizeof face,"表盘 %s",pref.faceName());left(face,12,92,sz);
    left(!pref.gray?"灰阶 关闭":pref.round?"灰阶 开启":"灰阶 暂停",12,116,sz);
    left(!pref.partial?"局刷 关闭":pref.grayActive()?"局刷 暂停":"局刷 开启",12,140,sz);
    left("灰阶 局刷 实验",12,162,sz);
    right("表盘",196,16,sz,115);right("局刷",196,191,sz,115);left("灰阶",4,191,sz,99);
  }else{
    center("电脑连接",100,108,sz);
    center("显示",100,144,sz);
    right("电脑连接",196,16,sz,115);right("显示",196,191,sz,115);
  }
  d.drawFastHLine(8,170,184,FOREGROUND_COLOR);left("返回",4,16,sz,85);
  auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;
  r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;
  r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;
  d.unbind();return r;
}
}
