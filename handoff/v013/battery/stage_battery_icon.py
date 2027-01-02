"""Watchface-only USB-host bolt and pending ellipsis; no charge inference."""
from pathlib import Path

def install(root):
    root=Path(root);s=root/'dep_src/ui/mite_theme_stockface'
    def edit(path,a,b):
        t=path.read_text(encoding='utf8')
        if t.count(a)!=1:raise ValueError(f'{path.name} battery icon anchor {t.count(a)}: {a[:80]}')
        path.write_text(t.replace(a,b,1),encoding='utf8')
    edit(root/'dep_src/portable/firmware_core.hpp','bool batteryEstimateKnown{},batteryEstimateSaturated{};','bool batteryUsbHost{};bool batteryEstimateKnown{},batteryEstimateSaturated{};')
    edit(root/'Zhiyu/Zhiyu.ino','    const bool usbClear=sleep.batteryUsbClear();','    const bool liveBatteryUsb=sleep.usbConnected();\n    if(state.batteryUsbHost!=liveBatteryUsb){state.batteryUsbHost=liveBatteryUsb;if(nav.state().page==mite::Page::Home)dirty=true;}\n    const bool usbClear=sleep.batteryUsbClear();')
    edit(s/'home.cpp','void batteryArea(const State&s,SEG7Watchface&stock){',"""bool batteryPowerBadge(const State&s){return s.batteryUsbHost||(s.chargingKnown&&s.charging);}
// Center the mark in the available interior; marks replace the fill.
void batteryStatusMark(int x,int y,int w,int h,uint16_t c,bool power){
 if(!power){const int dot=h>=6?3:2,gap=h>=6?2:1,ww=3*dot+2*gap;
  if(w<ww||h<dot)return;for(int i=0;i<3;++i)mDisplay.fillRect(x+(w-ww)/2+i*(dot+gap),y+(h-dot)/2,dot,dot,c);return;}
 static const char* const big[]={".....###.......","...#####.......",".######........","###############","........######.",".......#####...",".......###....."};
 static const char* const small[]={"..###....",".########","########.","....###.."};
 const bool compact=h<7;const int bw=compact?9:15,bh=compact?4:7;
 if(w<bw||h<bh)return;for(int i=0;i<bh;++i)for(int j=0;j<bw;++j)if((compact?small:big)[i][j]=='#')mDisplay.drawPixel(x+(w-bw)/2+j,y+(h-bh)/2+i,c);
}
void batteryArea(const State&s,SEG7Watchface&stock){""")
    # Main (stock and rounded clock) silhouette: two-pixel rounded border.
    # Outer bounds and terminal stay fixed. At full fill the inner left and
    # right margins are each two pixels, top/bottom each one pixel.
    edit(s/'home.cpp',""" // Rounded-by-one-pixel silhouette, narrow single-weight border,
 // three rectangular solid cells, and filled centred positive terminal.
 mDisplay.drawFastHLine(156,77,29,c);mDisplay.drawFastHLine(156,92,29,c);
 mDisplay.drawFastVLine(154,79,12,c);mDisplay.drawFastVLine(186,79,12,c);
 mDisplay.drawPixel(155,78,c);mDisplay.drawPixel(185,78,c);
 mDisplay.drawPixel(155,91,c);mDisplay.drawPixel(185,91,c);""",""" // Rounded two-pixel outline with unchanged external dimensions.
 mDisplay.drawFastHLine(156,77,29,c);mDisplay.drawFastHLine(156,92,29,c);
 mDisplay.drawFastHLine(155,78,31,c);mDisplay.drawFastHLine(155,91,31,c);
 mDisplay.drawFastVLine(154,79,12,c);mDisplay.drawFastVLine(155,79,12,c);
 mDisplay.drawFastVLine(185,79,12,c);mDisplay.drawFastVLine(186,79,12,c);""")
    edit(s/'home.cpp','displayBatteryFill(s,26)','displayBatteryFill(s,25)')
    edit(s/'home.cpp',' if(bands){',' if(batteryPowerBadge(s))batteryStatusMark(158,80,25,10,c,true);\n else if(bands){')
    edit(s/'home.cpp',"""  // Exact radio-style unknown mark inside the battery; empty means zero
  // known bars, not a missing observation. No guessed charge indicator.
  static const uint8_t q[]={0x6,0x9,0x1,0x2,0x4,0,0x6,0x6};
  for(int y=0;y<8;++y)for(int x=0;x<4;++x)
   if(q[y]&(8u>>x))mDisplay.drawPixel(169+x,81+y,c);""",'  batteryStatusMark(158,80,25,10,c,false);')
    edit(s/'original_draw.inc',' if(s.chargingKnown&&s.charging)mDisplay.drawBitmap(142,75,charge,16,18,FOREGROUND_COLOR);\n','')
    edit(s/'original_draw.inc',' if(displayBatteryKnown(s)){',' if(batteryPowerBadge(s))batteryStatusMark(163,78,27,11,FOREGROUND_COLOR,true);\n else if(displayBatteryKnown(s)){')
    edit(s/'original_draw.inc',' }else center("?",176,89,sm,16);',' }else batteryStatusMark(163,78,27,11,FOREGROUND_COLOR,false);')
    edit(s/'merchant_games.inc',' if(!displayBatteryKnown(s)){const int q=x+w/2-1;mDisplay.drawFastHLine(q,y+1,3,FOREGROUND_COLOR);mDisplay.drawPixel(q+2,y+2,FOREGROUND_COLOR);mDisplay.drawPixel(q+1,y+3,FOREGROUND_COLOR);mDisplay.drawPixel(q+1,y+5,FOREGROUND_COLOR);return;}',' if(batteryPowerBadge(s)||!displayBatteryKnown(s)){batteryStatusMark(x+2,y+2,w-4,4,FOREGROUND_COLOR,batteryPowerBadge(s));return;}')
