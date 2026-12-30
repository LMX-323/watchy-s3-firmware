"""Dense watch inbox and badge overlay; apply after all PR6 UI stages."""
from pathlib import Path
import shutil
def install(src):
 def edit(rel,a,b):
  p=src/rel;s=p.read_text()
  if s.count(a)!=1:raise SystemExit('notice overlay drift: '+rel+' '+a[:80])
  p.write_text(s.replace(a,b))
 shutil.copy2(Path(__file__).parent/'inbox.hpp',src/'ui/inbox.hpp')
 shutil.copy2(Path(__file__).parent/'inbox_view.inc',src/'ui/mite_theme_zh/inbox_view.inc')
 edit('portable/firmware_core.hpp','struct Notification {','constexpr uint8_t NotificationCapacity=8;\nstruct Notification {')
 edit('portable/firmware_core.hpp','char text[97]{};      // up to 96 UTF-8 bytes, plus NUL.','char text[225]{};     // bounded title/body UTF-8, plus NUL.')
 edit('portable/firmware_core.hpp','Notification notifications[4]{};','bool notificationOverflow=false;\n    Notification notifications[NotificationCapacity]{};')
 edit('portable/firmware_core.cpp','if(state_.notificationCount<4)++state_.notificationCount;','if(state_.notificationCount<NotificationCapacity)++state_.notificationCount;else state_.notificationOverflow=true;')
 edit('portable/firmware_core.cpp','state_.notificationCount=0;dirty();','state_.notificationCount=0;state_.notificationOverflow=false;dirty();')
 edit('portable/view_model.cpp','i<s.notificationCount;++i','i<s.notificationCount&&i<4;++i')
 edit('ui/mite_inspired/mite_ui.hpp','uint8_t selectedNote=0;','uint8_t selectedNote=0,notePage=0;bool noteDetail=false,noteBound=false;uint32_t noteUid=0;')
 edit('ui/mite_inspired/navigation.cpp','#include "mite_ui.hpp"','#include "mite_ui.hpp"\n#include "../inbox.hpp"')
 edit('ui/mite_inspired/navigation.cpp','return s.notificationCount<=4?s.notificationCount:4;','return inbox::count(s);')
 edit('ui/mite_inspired/navigation.cpp','if(nav_.page!=p){nav_.page=p;++nav_.revision;}','if(nav_.page!=p){nav_.page=p;nav_.noteDetail=false;nav_.notePage=0;nav_.noteBound=false;++nav_.revision;}')
 edit('ui/mite_inspired/navigation.cpp','if(!count)changeNote(0);\n    else if(nav_.selectedNote>=count)changeNote(static_cast<uint8_t>(count-1));','''if(!count){changeNote(0);nav_.noteDetail=false;nav_.notePage=0;nav_.noteBound=false;}
    else if(nav_.page==Page::Notifications){
        bool matched=false;
        if(nav_.noteBound)for(uint8_t i=0;i<count;++i)if(s.notifications[i].uid==nav_.noteUid){changeNote(i);matched=true;break;}
        if(!matched){if(nav_.selectedNote>=count)changeNote(uint8_t(count-1));nav_.noteDetail=false;nav_.notePage=0;}
        nav_.noteUid=s.notifications[nav_.selectedNote].uid;nav_.noteBound=true;
        const auto pages=inbox::pages(s.notifications[nav_.selectedNote]);
        if(nav_.notePage>=pages)nav_.notePage=uint8_t(pages-1);
    }else if(nav_.selectedNote>=count)changeNote(uint8_t(count-1));''')
 edit('ui/mite_inspired/navigation.cpp','''            if(key==Button::Back)setPage(Page::Grid);
            else if(count&&key==Button::Up&&nav_.selectedNote>0)changeNote(static_cast<uint8_t>(nav_.selectedNote-1));
            else if(count&&key==Button::Down&&nav_.selectedNote+1<count)changeNote(static_cast<uint8_t>(nav_.selectedNote+1));''','''            if(nav_.noteDetail){
                const auto pages=inbox::pages(s.notifications[nav_.selectedNote]);
                if(key==Button::Back){nav_.noteDetail=false;nav_.notePage=0;++nav_.revision;}
                else if(key==Button::Up&&nav_.notePage){--nav_.notePage;++nav_.revision;}
                else if(key==Button::Down&&nav_.notePage+1<pages){++nav_.notePage;++nav_.revision;}
            }else if(key==Button::Back)setPage(Page::Grid);
            else if(count&&key==Button::Menu){nav_.noteDetail=true;nav_.notePage=0;++nav_.revision;}
            else if(count&&key==Button::Up&&nav_.selectedNote>0){changeNote(uint8_t(nav_.selectedNote-1));nav_.noteUid=s.notifications[nav_.selectedNote].uid;nav_.noteBound=true;}
            else if(count&&key==Button::Down&&nav_.selectedNote+1<count){changeNote(uint8_t(nav_.selectedNote+1));nav_.noteUid=s.notifications[nav_.selectedNote].uid;nav_.noteBound=true;}''')
 edit('ui/mite_theme_v2/navigation.cpp','if(before.focus!=after.focus||before.selectedNote!=after.selectedNote)','''if(before.noteDetail!=after.noteDetail)return out(intent,after.noteDetail?Action::Select:Action::Back);
    if(before.focus!=after.focus||before.selectedNote!=after.selectedNote||before.notePage!=after.notePage)''')
 edit('ui/mite_theme_zh/zh_text.hpp','void preview(const char*,size_t capacity,int x,int baseline,unsigned rows,int right)noexcept;', 'void preview(const char*,size_t capacity,int x,int baseline,unsigned rows,int right)noexcept;\nsize_t previewLineEnd(const char*,size_t capacity,size_t start,int width)noexcept;')
 edit('ui/mite_theme_zh/zh_text.cpp','void preview(const char*p,size_t cap,int x,int y,unsigned rows,int edge)noexcept{', '''size_t previewLineEnd(const char*p,size_t cap,size_t start,int edge)noexcept{
 if(!p||start>=cap)return start;
 size_t n=0;while(n<cap&&p[n])++n;
 int w=0;size_t i=start,lastSpace=start;
 while(i<n){
  const size_t before=i;auto cp=safe(rune(reinterpret_cast<const uint8_t*>(p),n,i));if(i<=before)break;
  if(!cp)continue;
  const auto ref=item(Size::Small,cp,false,true);if(!ref.g)continue;
  if(w+ref.g->advance>edge)return lastSpace>start?lastSpace:before>start?before:i;
  w+=ref.g->advance;if(cp==' ')lastSpace=i;
 }
 return i;
}
void preview(const char*p,size_t cap,int x,int y,unsigned rows,int edge)noexcept{''')
 # Use existing dynamic glyph fallback and framebuffer inverse; title/list/detail share page identity.
 p=src/'ui/mite_theme_zh/adapter.cpp';s=p.read_text()
 a=s.index('void messages(');b=s.index('void health(',a);s=s[:a]+'#include "inbox_view.inc"\n'+s[b:]
 s=s.replace('#include "adapter.hpp"','#include "adapter.hpp"\n#include "../inbox.hpp"').replace('messages(s,st,o,gate==mite2::Gate::Interactive);','messages(s,st,o,gate==mite2::Gate::Interactive,f);')
 p.write_text(s)
 # Replace only the existing 48x32 weather icon slot (142..189,147..178).
 # Temperature glyphs/degree and slot-independent logic remain byte-for-byte unchanged.
 edit('ui/mite_theme_stockface/home.cpp','#include "../mite_theme_stockface/home.hpp"','#include "../mite_theme_stockface/home.hpp"\n#include "../inbox.hpp"')
 edit('ui/mite_theme_stockface/home.cpp','void temperatureAligned(const Observations&o,const MetricPlacement& metrics){','void temperatureAligned(const State&s,const Observations&o,const MetricPlacement& metrics){')
 # Feature-off staging retains its original chip-temperature icon. The
 # same badge replaces only the existing icon slot; no optional weather
 # fields or ambient variable may be referenced in default builds.
 weather_icon=' if(ambient)mDisplay.drawBitmap(142,147,o.weatherSky==1?sunny:o.weatherSky==2?cloudy:rain,WEATHER_ICON_WIDTH,WEATHER_ICON_HEIGHT,FOREGROUND_COLOR);'
 chip_icon=' mDisplay.drawBitmap(142,147,chip,WEATHER_ICON_WIDTH,WEATHER_ICON_HEIGHT,FOREGROUND_COLOR);'
 h=(src/'ui/mite_theme_stockface/home.cpp').read_text()
 if (h.count(weather_icon),h.count(chip_icon))==(1,0):old_icon=weather_icon
 elif (h.count(weather_icon),h.count(chip_icon))==(0,1):old_icon=chip_icon
 else:raise SystemExit('notice overlay drift: expected exactly one known icon variant')
 edit('ui/mite_theme_stockface/home.cpp',old_icon,''' if(inbox::count(s)){
  // Envelope inside the original weather icon, below the temperature. Tally
  // occupies the slot's upper right and reserves enough width for "8+".
  const auto c=FOREGROUND_COLOR;
  mDisplay.drawRect(145,153,34,24,c);mDisplay.drawRect(146,154,32,22,c);
  mDisplay.drawLine(146,154,161,166,c);mDisplay.drawLine(161,166,177,154,c);
  mDisplay.drawLine(146,175,156,165,c);mDisplay.drawLine(177,175,167,165,c);
  char tally[5];std::snprintf(tally,sizeof tally,"%u%s",unsigned(inbox::count(s)),s.notificationOverflow?"+":"");
  mDisplay.fillRect(171,147,19,13,BACKGROUND_COLOR);mite_zh::right(tally,189,158,sm,170);
 }else'''+old_icon)
 edit('ui/mite_theme_stockface/home.cpp','temperatureAligned(obs,metrics);return known;','temperatureAligned(s,obs,metrics);return known;')
 # A compact three-cell icon uses the current measured-voltage band. No
 # changes to ADC or charge logic; uncertainty remains unknown.
 p=src/'ui/mite_theme_stockface/home.cpp';s=p.read_text()
 a=s.index('void batteryArea(');b=s.index('// Measure exact ink extents',a)
 s=s[:a]+'''void batteryArea(const State&s,SEG7Watchface&stock){
 (void)stock;
 const auto c=FOREGROUND_COLOR;
 // Rounded-by-one-pixel silhouette, narrow single-weight border,
 // three rectangular solid cells, and filled centred positive terminal.
 mDisplay.drawFastHLine(156,77,29,c);mDisplay.drawFastHLine(156,92,29,c);
 mDisplay.drawFastVLine(154,79,12,c);mDisplay.drawFastVLine(186,79,12,c);
 mDisplay.drawPixel(155,78,c);mDisplay.drawPixel(185,78,c);
 mDisplay.drawPixel(155,91,c);mDisplay.drawPixel(185,91,c);
 mDisplay.fillRect(187,82,3,6,c);
 const bool bands=s.batteryBarsKnown&&s.batteryBars<=3;
 if(bands){
  const uint8_t bars=s.batteryBars;
  for(uint8_t i=0;i<bars;++i)mDisplay.fillRect(158+8*i,80,6,10,c);
 }else{
  // Exact radio-style unknown mark inside the battery; empty means zero
  // known bars, not a missing observation. No guessed charge indicator.
  static const uint8_t q[]={0x6,0x9,0x1,0x2,0x4,0,0x6,0x6};
  for(int y=0;y<8;++y)for(int x=0;x<4;++x)
   if(q[y]&(8u>>x))mDisplay.drawPixel(169+x,81+y,c);
 }
}
'''+s[b:]
 p.write_text(s)
 # Both radio glyphs have the same 19px vertical lane and pixel-aligned
 # diagonal overlay, stroke width and warning-mark bottom. Keep states unchanged.
 edit('ui/mite_theme_stockface/home.cpp', ''' if(state==RadioStatus::EnabledUnconnected){
  mDisplay.fillRect(x+1,y,2,4,FOREGROUND_COLOR);mDisplay.fillRect(x+1,y+6,2,2,FOREGROUND_COLOR);
 }else{
  static const uint8_t q[]={0x6,0x9,0x1,0x2,0x4,0x0,0x4};
  for(int yy=0;yy<7;++yy)for(int xx=0;xx<4;++xx)
   if(q[yy]&(8u>>xx))mDisplay.drawPixel(x+xx,y+1+yy,FOREGROUND_COLOR);
 }''',''' // Both marks use identical 4x8 raster cells, share the y86..93 bounds
 // and two-pixel dot; semantics remain distinct (! known unlinked, ? unknown).
 static const uint8_t exclaim[]={0x6,0x6,0x6,0x6,0,0,0x6,0x6};
 static const uint8_t unknown[]={0x6,0x9,0x1,0x2,0x4,0,0x6,0x6};
 const auto* mark=state==RadioStatus::EnabledUnconnected?exclaim:unknown;
 for(int yy=0;yy<8;++yy)for(int xx=0;xx<4;++xx)
  if(mark[yy]&(8u>>xx))mDisplay.drawPixel(x+xx,y+yy,FOREGROUND_COLOR);''')
 edit('ui/mite_theme_stockface/home.cpp','void radio(const State&s,PairingObservation pair,const Observations&o){', '''void radioSlash(int cx){
 // Identical 18x19 45-degree diagonal with 1px white isolation halo and
 // 2px black ink; both disabled glyphs have exactly the same endpoints.
 for(int dx=-1;dx<=2;++dx)mDisplay.drawLine(cx-9+dx,93,cx+9+dx,75,BACKGROUND_COLOR);
 for(int dx=0;dx<=1;++dx)mDisplay.drawLine(cx-9+dx,93,cx+9+dx,75,FOREGROUND_COLOR);
}
void radio(const State&s,PairingObservation pair,const Observations&o){''')
 edit('ui/mite_theme_stockface/home.cpp',''' mDisplay.drawBitmap(103,76,w==RadioStatus::Disabled?wifioff:wifi,26,18,FOREGROUND_COLOR);
 badge(125,w);
 bluetoothRune();
 if(b==RadioStatus::Disabled){
  mDisplay.drawLine(132,93,147,75,BACKGROUND_COLOR);
  mDisplay.drawLine(132,92,147,74,BACKGROUND_COLOR);
  mDisplay.drawLine(132,93,147,76,FOREGROUND_COLOR);
 }else badge(147,b);''',''' mDisplay.drawBitmap(103,76,wifi,26,18,FOREGROUND_COLOR);
 if(w==RadioStatus::Disabled)radioSlash(114);else badge(125,w);
 bluetoothRune();
 if(b==RadioStatus::Disabled)radioSlash(139);else badge(147,b);''')
 return ' -DWATCHY_NOTICE_LIST=1'
