#pragma once
#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_zh/zh_text.hpp"
#include "MiteOS.h"
#include "batch_schedule.hpp"
namespace lab {
inline watchy::mite_zh::RenderReport renderBatch(const ppgbatch::Schedule&s,bool ready,watchy::hal::Frame&f){
 using namespace watchy::mite_zh;using P=ppgbatch::Phase;
 RenderReport r;auto&d=mDisplay;const auto before=forbiddenEffects+d.refreshAttempt;d.bind(f);d.fillScreen(BACKGROUND_COLOR);resetTextStats();
 center("PPG采集",100,34,Size::Heading,180);
 char b[32];snprintf(b,sizeof b,"%02u / 30",unsigned(s.round()));center(b,100,82,Size::Heading,180);
 const char* msg=s.phase()==P::Armed?"拔下USB":s.phase()==P::Ready?(ready?"等待开始":"等待电量"):s.phase()==P::Sample?"采集中":s.phase()==P::Write?"保存TF":s.phase()==P::Rest?"休息":s.phase()==P::Done?"完成":"已停止";
 center(msg,100,118,Size::Body,180);snprintf(b,sizeof b,"已保存 %02u/30",unsigned(s.saved()));center(b,100,143,Size::Body,180);
 if(s.phase()==P::Fault){snprintf(b,sizeof b,"故障 %u",unsigned(s.fault()));center(b,100,165,Size::Small,180);}
 left("返回/停止",8,14,Size::Small,100);if(s.phase()==P::Ready)left("开始",8,193,Size::Small,80);
 auto z=textStats();r.clippedPixels=d.clipAttempts+z.clipped;r.forbiddenCalls=forbiddenEffects+d.refreshAttempt-before;r.missingStaticGlyphs=z.missingStatic;r.fallbackDynamicGlyphs=z.fallbackDynamic;r.rendered=!r.clippedPixels&&!r.forbiddenCalls&&!r.missingStaticGlyphs;d.unbind();return r;
}
}
