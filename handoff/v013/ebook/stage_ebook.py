"""Independent daily-only TXT reader overlay. No hardware operation."""
from pathlib import Path
import shutil
def patch(p,a,b):
 s=p.read_text(encoding='utf-8-sig')
 if s.count(a)!=1:raise ValueError(f'ebook anchor {p.name}:{a!r}: {s.count(a)}')
 p.write_text(s.replace(a,b,1),encoding='utf-8')
def install(work):
 work=Path(work);here=Path(__file__).parent;target=work/'Zhiyu';dep=work/'dep_src'
 for n in ('ebook_core.hpp','ebook_catalog.hpp','ebook_runtime.hpp','ebook_view.hpp','ebook_font.inc','ebook_refresh.hpp'):
  shutil.copy2(here/n,target/n)
 patch(target/'audio_bus.hpp','{None,Recorder,Music}','{None,Recorder,Music,Ebook}')
 # Stage-only optical identity qualifier; all non-reader callers retain zero
 # and the existing settings/Information/Legacy safety behavior.
 panel=target/'d67_panel.hpp'
 patch(panel,'  D67ViewFamily family;','  D67ViewFamily family;\n  uint32_t detail; // ebook chapter identity, never truncated to 8 bits')
 patch(panel,'D67ViewFamily f=D67ViewFamily::None)\n     :scope(s),page(p),subpage(sub),family(f){}','D67ViewFamily f=D67ViewFamily::None,uint32_t d=0)\n     :scope(s),page(p),subpage(sub),family(f),detail(d){}')
 patch(panel,'subpage==other.subpage && family==other.family;','subpage==other.subpage && family==other.family && detail==other.detail;')
 # Reuse the exact existing native 12px Small glyphs, instead of duplicating
 # the entire approved UI subset in the reader. Not an alternate font option.
 zh=dep/'ui/mite_theme_zh'
 patch(zh/'zh_text.hpp','void resetTextStats()noexcept;', 'bool ebookSharedHas(uint32_t cp)noexcept;\nbool ebookSharedGlyph(uint32_t cp,int x,int y)noexcept;\nvoid resetTextStats()noexcept;')
 patch(zh/'zh_text.cpp','void resetTextStats()noexcept{stats={};}', """
bool ebookSharedHas(uint32_t cp)noexcept{return lookup(Size::Small,cp).g!=nullptr;}
bool ebookSharedGlyph(uint32_t cp,int x,int y)noexcept{
 const auto r=lookup(Size::Small,cp);if(!r.g)return false;
 const int cw=cp<128?8:16;
 glyph(r,x+(cw-int(r.g->advance))/2,y+14);
 return true;
}
void resetTextStats()noexcept{stats={};}""")
 nav=dep/'ui/mite_inspired/navigation.cpp'
 patch(dep/'ui/mite_inspired/mite_ui.hpp','InfoWeather, InfoCalendar, InfoLocation };','InfoWeather, InfoCalendar, InfoLocation, Ebook };')
 patch(nav,'Page::Record,Page::Storage,Page::Steps,Page::Settings};','Page::Record,Page::Storage,Page::Steps,Page::Settings,Page::Ebook};')
 patch(nav,'n.page)<=static_cast<uint8_t>(Page::InfoLocation)','n.page)<=static_cast<uint8_t>(Page::Ebook)')
 patch(nav,'((nav_.focus+7)%8)','((nav_.focus+8)%9)')
 patch(nav,'((nav_.focus+1)%8)','((nav_.focus+1)%9)')
 patch(nav,'case Page::Storage:', 'case Page::Ebook:\n            if(key==Button::Back)setPage(Page::Grid);\n            break;\n        case Page::Storage:')
 patch(nav,'plan.page==Page::Grid&&n.focus>=4?1:0','plan.page==Page::Grid?n.focus/4:0')
 patch(nav,'static_cast<uint8_t>(Page::InfoLocation)||plan.gridPage>1','static_cast<uint8_t>(Page::Ebook)||plan.gridPage>2')
 grid=dep/'mite_dep/src/UI/AppPage.cpp'
 patch(grid,'#define APP_PAGE_COUNT 2','#define APP_PAGE_COUNT 3\nstatic const unsigned char ebookIcon[200]={'+','.join(str(x) for y in range(40) for x in ((0 if y<5 or y>34 else 0x0f), (0 if y<5 or y>34 else 0xff if y in (5,34) else 0x80), (0 if y<5 or y>34 else 0x81), (0 if y<5 or y>34 else 0xff if y in (5,34) else 0x01), (0 if y<5 or y>34 else 0xf0)))+'};')
 patch(grid,'app_icon_music, app_icon_gear};','app_icon_music, app_icon_gear,ebookIcon,ebookIcon,ebookIcon,ebookIcon};')
 patch(grid,'"设置"};','"设置","阅读","","",""};')
 patch(grid,'204,GLOBAL_PAGE_SETTINGS};','204,GLOBAL_PAGE_SETTINGS,205,255,255,255};')
 patch(grid,'uint8_t x = 25','if(pageTarget[i + (currentAppPage * 4)] == 255)continue;\n        uint8_t x = 25')
 # Runtime is gated after the existing media stage.
 ino=target/'Zhiyu.ino';p=lambda a,b:patch(ino,a,b)
 p('#include "music_view.hpp"','#include "music_view.hpp"\n#include "ebook_runtime.hpp"\n#include "ebook_view.hpp"\n#include "ebook_refresh.hpp"')
 p('watchy_music::Runtime musicRuntime(sensorBus,watchyAudioLease);','watchy_music::Runtime musicRuntime(sensorBus,watchyAudioLease);\nwatchy_ebook::Runtime ebookRuntime(watchyAudioLease);\nwatchy_ebook::HoldKey ebookHold;')
 p('  if(infoPage(page))return {D67ViewScope::App,uint8_t(page),nav.state().calendarPage,D67ViewFamily::Information};','  if(infoPage(page))return {D67ViewScope::App,uint8_t(page),nav.state().calendarPage,D67ViewFamily::Information};\n  if(page==mite::Page::Ebook)return ebookOpticalView(uint8_t(page),ebookRuntime.reading(),ebookRuntime.chapterTag());')
 p('void action(uint8_t mask){','void action(uint8_t mask,bool ebookLong){')
 p('void pickerEvent(FacePicker::Event e){','void action(uint8_t mask){action(mask,false);}\nvoid pickerEvent(FacePicker::Event e){')
 p(' const auto e=facePicker.route(key,raw,pickerAllowed(),ready,millis());',' if(nav.state().page==mite::Page::Ebook){const auto routed=ebookHold.route(key,raw,millis());if(routed)action(routed&15u,(routed&0x80u)!=0);return;}\n ebookHold.reset();\n const auto e=facePicker.route(key,raw,pickerAllowed(),ready,millis());')
 p('  if(nav.state().page==mite::Page::Storage){if(mask==1','  if(nav.state().page==mite::Page::Ebook){if(mask==1&&!ebookLong&&ebookRuntime.reading())return;if(mask!=2&&(dirty||panel.busy()||pendingPartial||!drawnRevision||completedRevision!=drawnRevision))return;if(ebookRuntime.key(mask,musicBrowseAllowed(),ebookLong)){dirty=true;return;}}\n  if(nav.state().page==mite::Page::Storage){if(mask==1')
 p('  if(pageBeforeTiming!=mite::Page::Storage&&nav.state().page==mite::Page::Storage)','  if(pageBeforeTiming!=mite::Page::Ebook&&nav.state().page==mite::Page::Ebook){ebookRuntime.prepareEnter();dirty=true;}\n  if(pageBeforeTiming!=mite::Page::Storage&&nav.state().page==mite::Page::Storage)')
 p('  if(nav.state().page!=mite::Page::Storage&&musicRuntime.active())','  if(nav.state().page!=mite::Page::Ebook&&ebookRuntime.active())ebookRuntime.reset();\n  if(nav.state().page==mite::Page::Ebook&&ebookRuntime.expired(millis())){ebookRuntime.timeout(musicBrowseAllowed());nav.home(state,peripherals);dirty=forceFull=true;}\n  if(ebookRuntime.poll(musicBrowseAllowed(),!dirty&&!panel.busy()&&!pendingPartial&&drawnRevision&&completedRevision==drawnRevision))dirty=true;\n  if(nav.state().page!=mite::Page::Storage&&musicRuntime.active())')
 p('      else if(nav.state().page==mite::Page::Storage)r=renderMusic','      else if(nav.state().page==mite::Page::Ebook)r=renderEbook(ebookRuntime,frame);\n      else if(nav.state().page==mite::Page::Storage)r=renderMusic')
