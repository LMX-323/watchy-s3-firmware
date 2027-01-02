"""Health history overlay after daily radio/health/media/time and optional reader."""
from pathlib import Path
import shutil
def patch(p,a,b):
 s=p.read_text(encoding="utf-8-sig")
 if s.count(a)!=1:raise ValueError(f"history anchor {p.name}: {a[:100]!r} ({s.count(a)})")
 p.write_text(s.replace(a,b,1),encoding="utf-8")
def install(work):
 work=Path(work);here=Path(__file__).parent;target=work/'Zhiyu';dep=work/'dep_src'
 shutil.copy2(here/'health_history.hpp',target/'health_history.hpp')
 ui=dep/'ui/mite_inspired/mite_ui.hpp';nav=dep/'ui/mite_inspired/navigation.cpp'
 patch(ui,'#include <cstddef>','#include <cstddef>\n#include "health_history.hpp"')
 patch(ui,'StartPpg, CancelPpg,','StartPpg, CancelPpg, ToggleHealthBackground,')
 patch(ui,'    HealthView health{};','    HealthView health{};\n    const lab::healthhist::View* healthHistory=nullptr;')
 patch(ui,'    uint8_t calendarPage=0;','    uint8_t calendarPage=0,healthPage=0;')
 patch(nav,'nav_.page=p;nav_.calendarPage=0;','nav_.page=p;nav_.calendarPage=0;nav_.healthPage=0;')
 patch(nav,'else if(measuring(p.health)){clearArm();changeFocus(3);setPage(Page::Health);}',
       'else if(measuring(p.health)){clearArm();changeFocus(3);setPage(Page::Health);if(nav_.healthPage){nav_.healthPage=0;++nav_.revision;}}')
 patch(nav,'else if(key==Button::Menu&&healthStart(p.health))return Intent::StartPpg;',
       '''else if(key==Button::Up||key==Button::Down){nav_.healthPage^=1u;++nav_.revision;}
            else if(key==Button::Menu&&nav_.healthPage&&(p.health.backgroundVerified||p.health.backgroundMinutes))return Intent::ToggleHealthBackground;
            else if(key==Button::Menu&&!nav_.healthPage&&healthStart(p.health))return Intent::StartPpg;''')
 theme=dep/'ui/mite_theme_v2/theme.hpp';vnav=dep/'ui/mite_theme_v2/navigation.cpp'
 patch(theme,'ShortcutInfo, InfoMore','ShortcutInfo, InfoMore, HealthPrevious, HealthNext, HealthBgOn, HealthBgOff')
 patch(vnav,'case Intent::CancelPpg:return Action::StopHealth;','case Intent::CancelPpg:return Action::StopHealth;\n      case Intent::ToggleHealthBackground:return p.health.backgroundMinutes?Action::HealthBgOff:Action::HealthBgOn;')
 patch(vnav,'    if(before.calendarPage!=after.calendarPage)','    if(before.healthPage!=after.healthPage)return out(intent,k==Button::Up?Action::HealthPrevious:Action::HealthNext);\n    if(before.calendarPage!=after.calendarPage)')
 ad=dep/'ui/mite_theme_zh/adapter.cpp'
 shutil.copy2(here/'health_history_ui.inc',ad.parent/'health_history_ui.inc')
 patch(ad,'case Action::StartHealth:return "测量";','case Action::StartHealth:return "测量";case Action::HealthPrevious:return "上页";case Action::HealthNext:return "下页";case Action::HealthBgOn:return "后台开";case Action::HealthBgOff:return "后台关";')
 patch(ad,'case Action::Previous:return icon_up;case Action::Next:return icon_down;','case Action::Previous:case Action::HealthPrevious:return icon_up;case Action::Next:case Action::HealthNext:return icon_down;')
 patch(ad,'case Action::TurnNotifyOn:case Action::TurnNotifyOff:return icon_switch;','case Action::TurnNotifyOn:case Action::TurnNotifyOff:case Action::HealthBgOn:case Action::HealthBgOff:return icon_switch;')
 patch(ad,'void health(const HealthView&h){','#include "health_history_ui.inc"\nvoid health(const HealthView&h){')
 patch(ad,'title(h.synthetic?"健康 · 模拟":"健康");','healthHeader(h.synthetic,1);')
 patch(ad,'BG %um / UP DN','BG %um')
 patch(ad,'BG OFF / UP DN','BG OFF')
 patch(ad,'center("非医疗 仅参考",100,171,sm);return;','center("仅参考",100,171,sm);return;')
 patch(ad,'if(!ref)center("非医疗 仅参考",100,171,sm);','if(!ref)center("仅参考",100,171,sm);')
 patch(ad,'case mite::Page::Health:health(p.health);break;',
       'case mite::Page::Health:if(st.healthPage)healthHistory(p.health,p.healthHistory?*p.healthHistory:lab::healthhist::View{});else health(p.health);break;')
 ino=target/'Zhiyu.ino'
 patch(ino,'ppgbg::Schedule ppgSchedule;','''ppgbg::Schedule ppgSchedule;
RTC_NOINIT_ATTR healthhist::Journal rtcHealthHistory;
healthhist::History healthHistory;
healthhist::View healthHistoryView{}; // stable, single-owner UI snapshot
extern bool dirty; // defined by the existing UI state below
void saveHealthHistory(){
 const auto j=healthHistory.journal();
 rtcHealthHistory.magic=0;
 memcpy(reinterpret_cast<uint8_t*>(&rtcHealthHistory)+sizeof(j.magic),
        reinterpret_cast<const uint8_t*>(&j)+sizeof(j.magic),sizeof(j)-sizeof(j.magic));
 rtcHealthHistory.magic=j.magic;
}
void healthHistoryReset(uint64_t now){
 healthHistory.invalidate(now);healthHistoryView=healthHistory.view();peripherals.healthHistory=&healthHistoryView;saveHealthHistory();
}
void restoreHealthHistory(){
 healthHistory.restore(rtcHealthHistory,esp_reset_reason()==ESP_RST_DEEPSLEEP&&sleep.restored()&&sleep.timeValid(),sleep.epoch());
 healthHistoryView=healthHistory.view();peripherals.healthHistory=&healthHistoryView;saveHealthHistory();
}
void publishHealthHistory(uint64_t now,uint64_t resultEpoch,uint8_t interval,const ppgbg::Sample& sample){
 healthHistory.observe(now);
 if(sample.valid)healthHistory.accept(now,resultEpoch,interval,sample.bpm,spo2ref::referencePercentMilli(sample.ratio),true);
 const auto view=healthHistory.view();
 if(!healthhist::sameView(view,healthHistoryView)){
  healthHistoryView=view;peripherals.healthHistory=&healthHistoryView;
  if(nav.state().page==mite::Page::Health&&nav.state().healthPage)dirty=true;
 }
 saveHealthHistory();
}''')
 patch(ino,'healthMinuteSample=ppgSchedule.latest(epoch);saveHealthSchedule();',
       'healthMinuteSample=ppgSchedule.latest(epoch);saveHealthSchedule();\n    publishHealthHistory(sleep.timeValid()?epoch:0,ppgSchedule.journal().resultEpoch,ppgSchedule.interval(),healthMinuteSample);')
 # Remove the old right-key interval handler; now navigation owns page switches,
 # and the historical page's explicit confirm toggles verified BG at 15min.
 s=ino.read_text(encoding='utf-8')
 start='  if(nav.state().page==mite::Page::Health&&(mask==4||mask==8)&&!healthRuntime.awakeRequired()&&'
 end='  Serial.printf("key dispatch mask=%u\\n",unsigned(mask));'
 if s.count(start)!=1 or s.count(end)!=1:raise ValueError('old right-key handler drift')
 lo=s.index(start);hi=s.index(end,lo)
 if 'healthConfigure(next);dirty=true;return;' not in s[lo:hi]:raise ValueError('right-key handler scope drift')
 ino.write_text(s[:lo]+s[hi:],encoding='utf-8')
 patch(ino,'  if(a.intent==mite::Intent::StartPpg){','''  if(a.intent==mite::Intent::ToggleHealthBackground){
    if(!healthRuntime.awakeRequired()&&!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision)
      (void)healthConfigure(ppgSchedule.interval()?0:15);
    dirty=true;return;
  }
  if(a.intent==mite::Intent::StartPpg){''')
 patch(ino,'lab::restoreHealthSchedule();}','lab::restoreHealthSchedule();}\n  if(lab::boardOK())lab::restoreHealthHistory();')
 patch(ino,'if(sleep.setEpoch(strtoull(b+1,nullptr,10))){dirty=true;forceFull=true;}',
       'const uint64_t beforeTime=sleep.epoch();if(sleep.setEpoch(strtoull(b+1,nullptr,10))){const uint64_t afterTime=sleep.epoch();if(afterTime<beforeTime||afterTime-beforeTime>120u)healthHistoryReset(afterTime);dirty=true;forceFull=true;}')
 patch(ino,'if(correction==lab::PhoneCorrection::Set&&sleep.setEpoch(corrected,"iphone-cts")){',
       'const uint64_t beforeTime=sleep.epoch();\n    if(correction==lab::PhoneCorrection::Set&&sleep.setEpoch(corrected,"iphone-cts")){\n      const uint64_t afterTime=sleep.epoch();if(afterTime<beforeTime||afterTime-beforeTime>120u)healthHistoryReset(afterTime);')
