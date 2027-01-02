/*
 * Rendering adapted from SQFMI Watchy 7_SEG dark face.
 * Copyright (c) 2023 SQFMI, MIT; accompanying SQFMI-MIT.txt.
 * https://github.com/sqfmi/Watchy/blob/master/examples/WatchFaces/7_SEG/Watchy_7_SEG.cpp
 * Only drawing coordinates/art are used. Existing verified owner projections
 * provide all observations, no sensor/network/RTC/ADC side effects.
 */
// Existing MiteOS bitmap assets battery/bluetooth/celsius/weather/steps/wifi
// are byte-identical to the SQFMI icons.h arrays; DSEG fonts reused unchanged.
#include "original_charge.inc"
bool merchantPartial(const StepsView&s){
#if defined(WATCHY_STEPS_RUNTIME) && !defined(WATCHY_NATIVE422_DAILY)
 return s.partialOnly&&s.backgroundFace;
#else
 (void)s;return false;
#endif
}
unsigned merchantWeatherSky(const Observations&o){
#ifdef WATCHY_WEATHER_RUNTIME
 return o.weatherSky;
#else
 (void)o;return 0;
#endif
}
int merchantWeatherC(const Observations&o){
#ifdef WATCHY_WEATHER_RUNTIME
 return o.weatherC;
#else
 (void)o;return 0;
#endif
}
bool originalBounds(const char* text,const GFXfont* font,int left,int right,int baseline,bool paint){
 mDisplay.setFont(font);int16_t x=0,y=0;uint16_t w=0,h=0;
 mDisplay.getTextBounds(text,0,baseline,&x,&y,&w,&h);
 if(int(w)>right-left+1)return false;
 if(paint){mDisplay.setCursor(right-int(w)+1-int(x),baseline);mDisplay.print(text);}
 return true;
}
void originalBadge(int x,RadioStatus st){
 if(st!=RadioStatus::Unknown&&st!=RadioStatus::EnabledUnconnected)return;
 static const uint8_t ex[]={6,6,6,6,0,0,6,6},qu[]={6,9,1,2,4,0,6,6};
 const auto* bits=st==RadioStatus::Unknown?qu:ex;
 mDisplay.fillRect(x,86,4,8,BACKGROUND_COLOR);
 for(int y=0;y<8;++y)for(int i=0;i<4;++i)if(bits[y]&(8u>>i))mDisplay.drawPixel(x+i,86+y,FOREGROUND_COLOR);
}
void originalSlash(int x){
 // Equal visual slash treatment, bounded to each original icon lane.
 for(int i=-1;i<=2;++i)mDisplay.drawLine(x+1+i,92,x+12+i,76,BACKGROUND_COLOR);
 for(int i=0;i<=1;++i)mDisplay.drawLine(x+1+i,92,x+12+i,76,FOREGROUND_COLOR);
}
void originalRadio(const State&s,const Observations&o){
 auto b=observedBle(s.bleConnected,o.ble),w=radioStatus(o.wifi);
 mDisplay.drawBitmap(100,73,bluetooth,13,21,FOREGROUND_COLOR);
 mDisplay.drawBitmap(116,75,wifi,26,18,FOREGROUND_COLOR);
 if(b==RadioStatus::Disabled)originalSlash(100);else originalBadge(109,b);
 if(w==RadioStatus::Disabled)originalSlash(122);else originalBadge(137,w);
 if(s.chargingKnown&&s.charging)mDisplay.drawBitmap(142,75,charge,16,18,FOREGROUND_COLOR);
 mDisplay.drawBitmap(158,73,battery,37,21,FOREGROUND_COLOR);
 mDisplay.fillRect(163,78,27,11,BACKGROUND_COLOR);
 if(s.batteryBarsKnown&&s.batteryBars<=3){
  for(unsigned i=0;i<s.batteryBars;++i)mDisplay.fillRect(163+9*i,78,7,11,FOREGROUND_COLOR);
 }else center("?",176,89,sm,16);
}
void originalDate(bool known){
 mDisplay.setFont(&DSEG7_Classic_Bold_53);mDisplay.setCursor(5,58);
 if(!known){
  mDisplay.print("--:--");left("时钟未同步",7,85,sm,94);return;
 }
 const auto&t=MiteOS::currentTime;
 char b[24];std::snprintf(b,sizeof b,"%02u:%02u",unsigned(t.Hour),unsigned(t.Minute));mDisplay.print(b);
 const char* days[]={"周日","周一","周二","周三","周四","周五","周六"};
 right(days[t.Wday>=1&&t.Wday<=7?t.Wday-1:0],85,85,sm,5);
 std::snprintf(b,sizeof b,"%u月",unsigned(t.Month));right(b,85,110,sm,45);
 mDisplay.setFont(&DSEG7_Classic_Bold_25);
 std::snprintf(b,sizeof b,"%02u",unsigned(t.Day));mDisplay.setCursor(5,120);mDisplay.print(b);
 std::snprintf(b,sizeof b,"%u",1970u+unsigned(t.Year));mDisplay.setCursor(5,150);mDisplay.print(b);
}
void originalSteps(const StepsView&s,const Observations&o){
 char b[16]="--";if(stepsValid(s))std::snprintf(b,sizeof b,"%lu",static_cast<unsigned long>(s.steps));
 mDisplay.drawBitmap(10,165,steps,19,23,FOREGROUND_COLOR);
 mDisplay.setFont(&DSEG7_Classic_Bold_25);
 int16_t x,y;uint16_t w,h;mDisplay.getTextBounds(b,0,190,&x,&y,&w,&h);
 if(w<=104){mDisplay.setCursor(35-x,190);mDisplay.print(b);}
 else {int hp=25;while(hp>10&&metricWidth(b,hp)>103)--hp;
  if(metricWidth(b,hp)<=103)drawMetric(b,35,178,hp);
  else left(b,35,190,sm,140);
 }
 if(merchantPartial(s)&&stepsValid(s)){mDisplay.drawLine(30,186,31,185,FOREGROUND_COLOR);mDisplay.drawLine(31,185,32,186,FOREGROUND_COLOR);}
 if((s.synthetic&&stepsValid(s))||(o.chipTemperatureKnown&&o.chipTemperatureSynthetic&&o.chipTemperatureC>=-40&&o.chipTemperatureC<=125))
  left("模拟",95,109,sm,128);
}
void originalWeather(const State&s,const Observations&o){
 const bool ambient=merchantWeatherSky(o)>=1&&merchantWeatherSky(o)<=4&&merchantWeatherC(o)>=-90&&merchantWeatherC(o)<=60;
 const bool synthetic=!ambient&&o.chipTemperatureKnown&&o.chipTemperatureSynthetic&&o.chipTemperatureC>=-40&&o.chipTemperatureC<=125;
 char b[12]="--";
 if(ambient||synthetic)std::snprintf(b,sizeof b,"%d",ambient?int(merchantWeatherC(o)):int(o.chipTemperatureC));
 if(originalBounds(b,&DSEG7_Classic_Regular_39,88,159,150,false))
  originalBounds(b,&DSEG7_Classic_Regular_39,88,159,150,true);
 else if(!originalBounds(b,&DSEG7_Classic_Bold_25,88,159,136,true))
  right(b,159,136,sm,90);
 mDisplay.drawBitmap(165,110,celsius,26,20,FOREGROUND_COLOR);
 if(inbox::count(s)){
  mDisplay.drawRect(145,158,35,24,FOREGROUND_COLOR);mDisplay.drawRect(146,159,33,22,FOREGROUND_COLOR);
  mDisplay.drawLine(146,159,162,172,FOREGROUND_COLOR);mDisplay.drawLine(162,172,178,159,FOREGROUND_COLOR);
  mDisplay.drawLine(146,180,157,169,FOREGROUND_COLOR);mDisplay.drawLine(178,180,167,169,FOREGROUND_COLOR);
  char tally[5];std::snprintf(tally,sizeof tally,"%u%s",unsigned(inbox::count(s)),s.notificationOverflow?"+":"");
  mDisplay.fillRect(174,151,20,13,BACKGROUND_COLOR);right(tally,193,161,sm,175);
 }else if(ambient&&merchantWeatherSky(o)<=3)
  mDisplay.drawBitmap(145,158,merchantWeatherSky(o)==1?sunny:merchantWeatherSky(o)==2?cloudy:rain,48,32,FOREGROUND_COLOR);
 else if(synthetic)mDisplay.drawBitmap(145,158,chip,48,32,FOREGROUND_COLOR);
 else center("?",169,183,head,28);
}
// Draw conventional ink and invert the canonical finished framebuffer exactly
// once in adapter: Chinese fonts use fixed foreground, not a second renderer.
void originalFace(const State&s,const mite::Peripherals&p,const Observations&o,bool known){
 mDisplay.setTextColor(FOREGROUND_COLOR);
 originalDate(known);originalRadio(s,o);originalSteps(p.steps,o);originalWeather(s,o);
}
