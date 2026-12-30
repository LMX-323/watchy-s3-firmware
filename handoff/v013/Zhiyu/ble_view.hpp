#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include <cstdio>
namespace lab {
// Render-only template enables independent host pixel checks without NimBLE SDK.
template<class View>
inline watchy::mite_zh::RenderReport renderBlePage(const View& v,bool preview,bool chooser,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;
 RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 const auto sz=Size::Small;
 center("设置",100,44,Size::Heading);
 center(chooser?"选择":"蓝牙",100,62,sz);
 d.drawFastHLine(8,68,184,FOREGROUND_COLOR);
 if(chooser){
   center("电脑连接",100,92,sz);center("显示",100,118,sz);center("蓝牙",100,144,sz);
   right("电脑连接",196,16,sz,115);right("显示",196,191,sz,115);left("蓝牙",4,191,sz,99);
 }else if(v.challenge){
   center("配对中",100,92,sz);char n[8];snprintf(n,sizeof n,"%06lu",(unsigned long)v.number);
   center(n,100,126,Size::Heading);center("按键确认",100,152,sz);
   right("确认",196,16,sz,115);right("取消",196,191,sz,115);
 }else{
   center(v.fault?"状态未知":v.ready?"已连接":v.enabled?"配对中":"未连接",100,94,Size::Heading);
   center(preview?"通知":"内容已隐藏",100,134,sz);
   right(v.enabled?"关闭":"开启",196,16,sz,115);
   left("通知",4,191,sz,99);right("关闭",196,191,sz,115);
 }
 d.drawFastHLine(8,170,184,FOREGROUND_COLOR);left("返回",4,16,sz,85);
 auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;
 r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;
 r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;
 d.unbind();return r;
}
}
