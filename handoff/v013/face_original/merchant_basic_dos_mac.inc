/*
 * Port of SQFMI Watchy merchant-provided Basic, DOS and MacPaint examples.
 * Copyright (c) 2023 SQFMI; MIT license in SQFMI-MIT.txt.
 * Original URLs: https://github.com/sqfmi/Watchy/tree/master/examples/WatchFaces
 * Rendering only; use previously projected clock, never initialize peripherals.
 * DOS uses the already licensed Chinese bitmap font instead of importing
 * the bundled Px437_IBM_BIOS font with independent third-party license.
 */
#include "merchant_mac_art.inc"

void merchantBasic(const State&,const mite::Peripherals&,const Observations&,bool known){
 // As upstream Basic: one large digital time, no decorative information.
 const auto&t=MiteOS::currentTime;
 char time[6]="--:--";
 if(known)std::snprintf(time,sizeof time,"%02u:%02u",unsigned(t.Hour%24),unsigned(t.Minute%60));
 mDisplay.setFont(&DSEG7_Classic_Bold_53);
 mDisplay.setTextColor(FOREGROUND_COLOR);
 mDisplay.setCursor(5,113);mDisplay.print(time);
}

// The existing small glyph raster supplies a fixed ten-pixel DOS cell.
// Each filename and its clock are independently aligned; translated labels
// use native CJK height rather than being compressed into Latin cells.
void merchantDosAscii(const char*t,int x,int baseline){
 for(;*t&&x+10<=200;++t,x+=10){
   const char c[2]={*t,0};
   centerInk(c,x+5,baseline,sm,10);
 }
}
void merchantDos(const State&,const mite::Peripherals&,const Observations&,bool known){
 const auto&t=MiteOS::currentTime;
 char time[6]="--:--";
 if(known)std::snprintf(time,sizeof time,"%02u:%02u",unsigned(t.Hour%24),unsigned(t.Minute%60));
 merchantDosAscii("WATCHY-DOS 1.1.8",4,24);
 left("版权 (c) 2020",4,40,sm,196);
 const char* files[]={"AUTOEXEC BAT","COMMAND  COM","CONFIG   SYS","ESPTOOL  PY "};
 for(int i=0;i<4;++i){
   merchantDosAscii(files[i],4,62+15*i);
   merchantDosAscii(time,144,62+15*i);
 }
 // The original file-listing counts are decorative, not storage telemetry.
 // Mark them as a simulation instead of presenting false live measurements.
 left("模拟目录 4 个文件",4,127,sm,196);
 left("563 字节 / 2048 字节",4,143,sm,196);
 merchantDosAscii("<C:\\>esptool",4,169);
 // Canonical black-on-white; enclosing adapter inverts only displayed DOS.
}
const unsigned char* const merchantMacDigits[10]={merchantMac_numbers0,merchantMac_numbers1,
 merchantMac_numbers2,merchantMac_numbers3,merchantMac_numbers4,merchantMac_numbers5,
 merchantMac_numbers6,merchantMac_numbers7,merchantMac_numbers8,merchantMac_numbers9};
void merchantMacPaint(const State&,const mite::Peripherals&,const Observations&,bool known){
 // Original 200x200 artist bitmap and original digit shapes, with narrow optical gaps to avoid colon overlap.
 mDisplay.drawBitmap(0,0,merchantMac_window,200,200,FOREGROUND_COLOR);
 // Erase the original English menubar; keep its border and pixel-art chrome.
 // Dark boundary at y0..10 and divider at y21 remain unchanged.
 mDisplay.fillRect(0,11,199,10,BACKGROUND_COLOR);
 // Native 12 px CJK ink cannot fit a 10 px band. Open two rows on its upper
 // edge and draw the translated word row on the unbroken white menubar.
 mDisplay.fillRect(0,8,199,13,BACKGROUND_COLOR);
 // Replace vendor's tiny logo with a simple neutral square.
 mDisplay.drawRect(3,11,6,6,FOREGROUND_COLOR);
 mDisplay.fillRect(5,13,2,2,FOREGROUND_COLOR);
 left("文件",15,20,sm,43);
 left("编辑",52,20,sm,80);
 left("工具",89,20,sm,117);
 left("字体",126,20,sm,154);
 if(known){
  const auto&t=MiteOS::currentTime;
  const unsigned h=t.Hour%24,m=t.Minute%60;
  mDisplay.drawBitmap(35,70,merchantMacDigits[h/10],38,50,FOREGROUND_COLOR);
  mDisplay.drawBitmap(70,70,merchantMacDigits[h%10],38,50,FOREGROUND_COLOR);
  mDisplay.drawBitmap(119,70,merchantMacDigits[m/10],38,50,FOREGROUND_COLOR);
  mDisplay.drawBitmap(154,70,merchantMacDigits[m%10],38,50,FOREGROUND_COLOR);
 }else{
  // Unknown time is explicit; never draw a midnight placeholder.
  const int dashX[]={41,77,125,160}; for(int x:dashX)mDisplay.fillRect(x,94,23,5,FOREGROUND_COLOR);
 }
 mDisplay.drawBitmap(107,80,merchantMac_colon,11,31,FOREGROUND_COLOR);
}
