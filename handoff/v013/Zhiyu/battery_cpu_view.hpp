#pragma once
#include "battery_cpu.hpp"
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include <stdio.h>
namespace lab {
inline watchy::mite_zh::RenderReport renderCpuBattery(const batcpu::Control& c,uint32_t now,unsigned rows,watchy::hal::Frame& frame){
 using namespace watchy::mite_zh;RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;
 d.bind(frame);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 const auto sz=Size::Small;char b[64]{};
 center("BATTERY TEST",100,25,Size::Heading);d.drawFastHLine(8,33,184,FOREGROUND_COLOR);
 left(c.phase==batcpu::Phase::Armed?"WAIT UNPLUG":c.running()?"CPU TEST RUNNING":"STOPPED",8,51,sz);
 if(c.phase==batcpu::Phase::Stopped)right(batcpu::reason(c.why),192,69,sz,8);
 const auto&s=c.sample;
 if(c.hasSample&&batcpu::trustworthy(s))snprintf(b,sizeof b,"%u mV",unsigned(s.cellMv));else snprintf(b,sizeof b,"UNKNOWN");
 left("CELL",8,88,sz,68);right(b,192,88,sz,69);
 if(c.hasSample)snprintf(b,sizeof b,"%u mV",unsigned(s.mvMedian));else snprintf(b,sizeof b,"--");
 left("ADC",8,106,sz,68);right(b,192,106,sz,69);
 if(c.hasSample)snprintf(b,sizeof b,"%u",unsigned(s.rawMedian));else snprintf(b,sizeof b,"--");
 left("RAW12",8,124,sz,68);right(b,192,124,sz,69);
 left(!c.hasSample?"NO SAMPLE":(s.flags&batlog::RailSuspect)?"ADC SATURATED":batcpu::trustworthy(s)?"VALID MEASURE":"UNCALIBRATED",8,142,sz);
 snprintf(b,sizeof b,"STOP %u mV",batcpu::StopMv);left(b,8,161,sz);
 snprintf(b,sizeof b,"%u s LEFT",unsigned(c.remain(now)));right(b,192,161,sz,95);
 d.drawFastHLine(8,170,184,FOREGROUND_COLOR);
 snprintf(b,sizeof b,"RTC %u",rows);left(b,8,191,sz);right("KEY STOP",192,191,sz,100);
 const auto z=textStats();r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.clippedPixels=d.clipAttempts+z.clipped;r.missingStaticGlyphs=z.missingStatic;r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.forbiddenCalls&&!r.clippedPixels&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
