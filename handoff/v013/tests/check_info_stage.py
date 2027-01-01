#!/usr/bin/env python3
"""Check actual production entry/navigation ownership and unchanged sleep gates."""
from pathlib import Path
import sys
p=Path(sys.argv[1]);s=(p/'Zhiyu/Zhiyu.ino').read_text();n=(p/'dep_src/ui/mite_inspired/navigation.cpp').read_text();v=(p/'dep_src/ui/mite_theme_v2/navigation.cpp').read_text();h=(p/'dep_src/ui/mite_inspired/mite_ui.hpp').read_text();view=(p/'Zhiyu/info_view.hpp').read_text()
assert 'Steps, Settings, InfoWeather, InfoCalendar, InfoLocation' in h
assert 'Page::Timer,Page::Notifications,Page::Task,Page::Health' in n
assert 'if(k==Button::Up&&jump(Page::Task' not in v
assert 'if(before.page==Page::Home&&after.page==Page::InfoWeather)' in v
assert 'infoPage(mite::displayPage(nav.state(),peripherals))' in s
assert 'r=renderInfo(mite::displayPage(nav.state(),peripherals),nav.state().calendarPage,infoData(epoch)' in s
assert 'panel.request(frame.data,forceFull,edges,refreshView())' in s
assert 'infoSubmittedPrivate>infoPrivate(infoSubmittedPage,dataBeforeKeys)' in s
assert 'D67ViewFamily::Information' in s and 'nav.state().calendarPage,D67ViewFamily::Information' in s
assert 'infoFamilyHistory[0]>infoPrivate' in s and 'infoFamilyHistory[2]>infoPrivate' in s
assert 'panel.busy()&&!panel.lastTrace().partial' in s
assert 'infoHistory&&' in s
assert (p/'dep_src/ui/mite_theme_zh/info_native_glyphs.inc').is_file()
assert 'infoNativeLine' in view and 'InfoFace::WeatherBig' in view
assert '||!shortcutUiReady||infoSubmittedLink!=shortcutUiEpoch||infoSubmittedGeneration!=shortcutUiGeneration' in s
key_dispatch='pickerKey(physicalMask);' if 'pickerKey(physicalMask);' in s else 'action(physicalMask);'
if key_dispatch.startswith('pickerKey'):
    assert 'if(e==FacePicker::Event::Pass)action(key);' in s and 'case E::Tap:action(2);' in s
assert s.index('infoSubmittedPrivate>infoPrivate')<s.index(key_dispatch)
assert 'infoSubmittedPrivate=patternMode?0:infoPrivate(infoSubmittedPage,infoData(epoch));' in s
assert 'const bool idle='+('!facePicker.busy()&&' if key_dispatch.startswith('pickerKey') else '')+'nav.state().page==mite::Page::Home' in s
assert 'nav.state().page==mite::Page::Home||infoPage(nav.state().page)' in s
assert 'esp_sleep' not in view and 'Serial.' not in view and 'WiFi' not in view
assert 'watchy::mite::Page::InfoLocation' in view
print('PASS actual info navigation links, original Task menu, one-minute redraw only, private-frame safety erase, unchanged physical sleep guard')
