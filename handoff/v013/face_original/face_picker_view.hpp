#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "ui/mite_theme_stockface/coverage.hpp"
#include "MiteOS.h"
namespace lab {
inline void facePickerToast(watchy::hal::Frame& frame,watchy::mite_zh::RenderReport& report,bool entering=false){
 using namespace watchy::mite_zh;
 auto& d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 constexpr int x=54,y=81,w=92,h=38;
 d.bind(frame);resetTextStats();d.fillRect(x,y,w,h,BACKGROUND_COLOR);d.drawRect(x,y,w,h,FOREGROUND_COLOR);
 center(entering?"表盘切换":"已应用",100,106,Size::Body,88);
 auto stats=textStats();report.clippedPixels+=d.clipAttempts+stats.clipped;
 report.forbiddenCalls+=forbiddenEffects+d.refreshAttempt-before;
 report.missingStaticGlyphs+=stats.missingStatic;report.fallbackDynamicGlyphs+=stats.fallbackDynamic;
 report.rendered=report.rendered&&!report.clippedPixels&&!report.forbiddenCalls&&!report.missingStaticGlyphs;
 d.unbind();auto& e=watch_round::coverage().edges;
 for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)e[yy*25+xx/8]&=uint8_t(~(0x80u>>(xx%8)));
}
}
