"""Install the independent read-only information navigator and renderer on final staged tree."""
from pathlib import Path
import shutil

def install(src):
 def edit(rel,a,b):
  p=src/rel;s=p.read_text()
  if s.count(a)!=1:raise SystemExit('info overlay drift: '+rel+' '+a[:80])
  p.write_text(s.replace(a,b))
 nav='ui/mite_inspired/navigation.cpp';h='ui/mite_inspired/mite_ui.hpp';t='ui/mite_theme_v2/theme.hpp';v='ui/mite_theme_v2/navigation.cpp';zh='ui/mite_theme_zh/adapter.cpp'
 edit(h,'Steps, Settings };','Steps, Settings, InfoWeather, InfoCalendar, InfoLocation };')
 edit(h,'struct Peripherals {','struct Peripherals {\n    uint8_t infoCalendarCount=0;bool infoWeatherDetail=false;')
 edit(h,'struct Navigation {','struct Navigation {\n    uint8_t calendarPage=0;')
 # Existing numeric page IDs stay unchanged; safety projection still wins.
 p=src/nav;s=p.read_text();s=s.replace('static_cast<uint8_t>(Page::Settings)','static_cast<uint8_t>(Page::InfoLocation)')
 p.write_text(s)
 edit(nav,'nav_.page=p;nav_.noteDetail=false;','nav_.page=p;nav_.calendarPage=0;nav_.noteDetail=false;')
 edit(nav,'if(key==Button::Menu)setPage(Page::Grid);','if(key==Button::Menu)setPage(Page::Grid);\n            else if(key==Button::Up)setPage(Page::InfoWeather);')
 edit(nav,'        case Page::Settings:\n            if(key==Button::Back)setPage(Page::Grid);','''        case Page::InfoWeather:case Page::InfoCalendar:case Page::InfoLocation:
            if(key==Button::Back)setPage(Page::Home);
            else if(key==Button::Up)setPage(nav_.page==Page::InfoWeather?Page::InfoLocation:Page(uint8_t(nav_.page)-1));
            else if(key==Button::Down)setPage(nav_.page==Page::InfoLocation?Page::InfoWeather:Page(uint8_t(nav_.page)+1));
            else if(key==Button::Menu&&((nav_.page==Page::InfoCalendar&&p.infoCalendarCount>0)||(nav_.page==Page::InfoWeather&&p.infoWeatherDetail))){
                const uint8_t pages=nav_.page==Page::InfoWeather?3:uint8_t((p.infoCalendarCount>3?2:1)+2*(p.infoCalendarCount<=6?p.infoCalendarCount:6));
                nav_.calendarPage=uint8_t((nav_.calendarPage+1)%pages);++nav_.revision;
            }
            break;
        case Page::Settings:
            if(key==Button::Back)setPage(Page::Grid);''')
 edit(t,'ShortcutNote, ShortcutTask, ShortcutTimer','ShortcutNote, ShortcutTask, ShortcutTimer, ShortcutInfo, InfoMore')
 edit(v,'if(k==Button::Up&&jump(Page::Task,2,s,p))return out(Intent::None,Action::ShortcutTask);','// Right-upper enters information via the normal navigator below; Codex remains in Grid.')
 edit(v,'    const auto intent=inner_.press(k,s,p);','    if(before.page==Page::Home&&k==Button::Up&&!shortcuts_)return {};\n    const auto intent=inner_.press(k,s,p);')
 edit(v,'if(before.page==Page::Home&&after.page==Page::Grid)return out(intent,Action::Grid);','''if(before.page==Page::Home&&after.page==Page::Grid)return out(intent,Action::Grid);
        if(before.page==Page::Home&&after.page==Page::InfoWeather)return out(intent,Action::ShortcutInfo);
        if(before.page>=Page::InfoWeather&&before.page<=Page::InfoLocation)return out(intent,k==Button::Up?Action::Previous:Action::Next);''')
 edit(v,'    if(before.focus!=after.focus','    if(before.calendarPage!=after.calendarPage)return out(intent,Action::InfoMore);\n    if(before.focus!=after.focus')
 edit(zh,'case Action::ShortcutNote:return "通知";', 'case Action::ShortcutInfo:return "信息";case Action::InfoMore:return "更多";case Action::ShortcutNote:return "通知";')
 edit(zh,'case Action::ShortcutNote:return shortcut_notes;', 'case Action::ShortcutInfo:return shortcut_task;case Action::InfoMore:return icon_down;case Action::ShortcutNote:return shortcut_notes;')
 # Native pixel font already contains every static label in Small/Body.
 return ' -DWATCHY_INFO_UI=1'

def patch_entry(path:Path):
 s=path.read_text()
 def edit(a,b):
  nonlocal s
  if s.count(a)!=1:raise SystemExit('info entry drift: '+a[:80])
  s=s.replace(a,b)
 edit('#include "maintenance_view.hpp"','#include "maintenance_view.hpp"\n#include "info_view.hpp"')
 edit('void tick(){','''InfoData infoData(uint64_t epoch){
 InfoData d;
#ifdef WATCHY_WEATHER_RUNTIME
 const auto basic=weatherCache.get(epoch);if(weatherCache.valid(epoch)){d.weather.stamp=weatherCache.journal().stamp;d.weather.sky=basic.sky;d.weather.celsius=basic.celsius;}
#endif
#ifdef WATCHY_SHORTCUT_SYNC
 d.weather.enabled=bleOwner.weatherPreferred();d.privateEnabled=bleOwner.privatePreferred();
 if(auto w=shortcutStore.weather(epoch)){
  d.weather.stamp=w->stamp;d.weather.sky=w->sky;d.weather.celsius=w->celsius;d.weather.fields=w->fields;d.weather.extended=true;
  d.weather.feels=w->feelsDeci;d.weather.high=w->hiDeci;d.weather.low=w->loDeci;d.weather.humidity=w->humidityDeci;d.weather.rain=w->rainDeci;d.weather.uv=w->uvDeci;d.weather.wind=w->windDeci;d.weather.windDir=w->windDir;d.weather.condition=w->condition;d.weather.city=w->city;
 }
 d.count=shortcutStore.calendarCount(epoch);if(d.count>6)d.count=6;
 for(unsigned i=0;i<d.count;++i)if(auto e=shortcutStore.calendarAt(epoch,i)){d.events[i].start=e->start;d.events[i].duration=e->durationSec;d.events[i].title=e->title;d.events[i].location=e->location;d.events[i].notes=e->notes;d.events[i].calendar=e->calendar;d.events[i].received=e->received;}
 if(auto l=shortcutStore.location(epoch)){d.location.stamp=l->stamp;d.location.lat=l->latitudeE6;d.location.lon=l->longitudeE6;d.location.city=l->city;}
#endif
 return d;
}
// Track only whether a submitted frame displayed sensitive information, never text.
uint8_t infoSubmittedPrivate=0;
#ifdef WATCHY_SHORTCUT_SYNC
uint32_t infoSubmittedLink=0,infoSubmittedGeneration=0;
#endif
watchy::mite::Page infoSubmittedPage=watchy::mite::Page::Home;
uint8_t infoPrivate(watchy::mite::Page p,const InfoData& d){
 return p==watchy::mite::Page::InfoWeather?(d.weather.extended?1:0):p==watchy::mite::Page::InfoCalendar?d.count:p==watchy::mite::Page::InfoLocation?(d.location.stamp?1:0):0;
}
void tick(){''')
 edit('  action(physicalMask);','''  // No autonomous wake or radio start: snapshot only while awake and existing
  // minute/user-driven drawing. Expiry/removal of visible private details is
  // the one safety exception; full erase only on loss of displayed data.
  const auto dataBeforeKeys=(infoPage(nav.state().page)||infoSubmittedPrivate||physicalMask==4)?infoData(epoch):InfoData{};
  peripherals.infoCalendarCount=dataBeforeKeys.count;
  peripherals.infoWeatherDetail=dataBeforeKeys.weather.extended;
  if(infoPage(infoSubmittedPage)&&infoSubmittedPrivate&&(infoSubmittedPrivate>infoPrivate(infoSubmittedPage,dataBeforeKeys)
#ifdef WATCHY_SHORTCUT_SYNC
      ||!shortcutUiReady||infoSubmittedLink!=shortcutUiEpoch||infoSubmittedGeneration!=shortcutUiGeneration
#endif
      )){
    dirty=forceFull=true;infoSubmittedPrivate=0;
  }
  action(physicalMask);''')
 edit('      else if(nav.state().page==mite::Page::Settings)','''      else if(infoPage(mite::displayPage(nav.state(),peripherals)))
        r=renderInfo(mite::displayPage(nav.state(),peripherals),nav.state().calendarPage,infoData(epoch),options.utcOffsetSeconds,frame);
      else if(nav.state().page==mite::Page::Settings)''')
 edit('        ++drawnRevision;submittedEpoch=epoch;','''        infoSubmittedPage=mite::displayPage(nav.state(),peripherals);
        infoSubmittedPrivate=patternMode?0:infoPrivate(infoSubmittedPage,infoData(epoch));
#ifdef WATCHY_SHORTCUT_SYNC
        infoSubmittedLink=shortcutUiEpoch;infoSubmittedGeneration=shortcutUiGeneration;
#endif
        ++drawnRevision;submittedEpoch=epoch;''')
 edit('&& nav.state().page==mite::Page::Home)dirty=true;', '&& (nav.state().page==mite::Page::Home||infoPage(nav.state().page)))dirty=true;')
 path.write_text(s)
