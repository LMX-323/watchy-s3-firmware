/*
 * StarryHorizon renderer adapted from original Watchy face.
 * Copyright (c) 2021 Dan Delany, MIT. See StarryHorizon-MIT.txt.
 * https://github.com/dandelany/watchy-faces
 * Source starfield and layout preserved. No network, sensor or RTC side effects.
 * The personal-use-only MADE font is deliberately NOT included; the licensed
 * Noto Serif SC bitmap subset provides a visually related retro serif clock.
 */
#include "merchant_starry_assets.inc"

// Canonical ink is inverted by the caller only for the Starry Home frame.
// All screen coordinates passed to the renderer are inside the 200x200 panel.
int merchantHorizonAt(int x){
 const int dx=x-100;int y=150;
 while(y<199 && dx*dx+(800-y)*(800-y)>650*650)++y;
 return y;
}
int merchantRoundDiv(int n,int d){return n>=0?(n+d/2)/d:(n-d/2)/d;}
void merchantStarGrid(){
 for(int x=0;x<200;++x){const int y=merchantHorizonAt(x);mDisplay.drawFastVLine(x,y,200-y,FOREGROUND_COLOR);}
 // Source drawGrid() accumulated integer abs(sin(i/10)*10) between
 // horizontal rows; exact visible row sequence, eliminating duplicate draws.
 static constexpr int lines[]={150,151,153,156,160,165,171,178,185,193};
 for(const int y:lines){
  for(int x=0;x<200;++x)if(y>=merchantHorizonAt(x))mDisplay.drawPixel(x,y,BACKGROUND_COLOR);
 }
 // Perspective lines converge to the same (100,125) as upstream. Only
 // pixels on the visible ground are painted, so no off-panel GFX requests.
 for(int end=-230;end<430;end+=20){
  int x=end,y=200;const int dx=end<100?100-end:end-100,dy=-75,sx=end<100?1:-1;
  int err=dx+dy;
  for(;;){
   if(x>=0&&x<200&&y>=150&&y<200&&y>=merchantHorizonAt(x))mDisplay.drawPixel(x,y,BACKGROUND_COLOR);
   if(x==100&&y==125)break;
   const int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;--y;}
  }
 }
}
void merchantStarField(unsigned minute){
 minute%=60;const int sn=merchantSin[minute],cs=merchantSin[(minute+15)%60];
 for(const auto& st:merchantStars){
  const int ox=st.x-100,oy=st.y-100;
  const int x=100+merchantRoundDiv(cs*ox+sn*oy,32767),y=100+merchantRoundDiv(-sn*ox+cs*oy,32767);
  if(x<0||x>=200||y<0||y>=150)continue;
  const int r=st.r;
  for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i){
   const int xx=x+i,yy=y+j;
   if(xx>=0&&xx<200&&yy>=0&&yy<merchantHorizonAt(xx)&&i*i+j*j<=r*r)
    mDisplay.drawPixel(xx,yy,FOREGROUND_COLOR);
  }
 }
}
const MerchantStarGlyph& merchantStarGlyph(char c){
 return merchantStarGlyphs[c>='0'&&c<='9'?unsigned(c-'0'):c==':'?10:11];
}
void merchantStarClock(const char* time){
 int width=0;for(const char* c=time;*c;++c)width+=merchantStarGlyph(*c).advance;
 int x=(200-width)/2;const int baseline=115;
 for(;*time;++time){
  const auto& g=merchantStarGlyph(*time);
  for(int j=0;j<g.h;++j)for(int i=0;i<g.w;++i){
   const unsigned bit=unsigned(j*g.w+i);
   if(!(merchantStarPixels[g.offset+bit/8]&(0x80u>>(bit%8))))continue;
   const int y=baseline+g.top+j,xx=x+g.left+i;
   if(xx>=0&&xx<200&&y>=0&&y<150)mDisplay.drawPixel(xx,y,FOREGROUND_COLOR);
  }
  x+=g.advance;
 }
}
void merchantStarry(const State&,const mite::Peripherals&,const Observations&,bool known){
 const auto&t=MiteOS::currentTime;
 mDisplay.fillScreen(BACKGROUND_COLOR);
 merchantStarGrid();merchantStarField(known?t.Minute:0);
 char text[32]="--:--";
 if(known)std::snprintf(text,sizeof text,"%u:%02u",unsigned(t.Hour),unsigned(t.Minute));
 merchantStarClock(text);
 // The original date clears surrounding star field. Fit Chinese weekday and
 // natural date with a single native baseline, not translated character slots.
 mDisplay.fillRect(22,121,156,24,BACKGROUND_COLOR);
 if(known){
  const char* days[]={"周日","周一","周二","周三","周四","周五","周六"};
  std::snprintf(text,sizeof text,"%u月%u日 %s",unsigned(t.Month),unsigned(t.Day),days[t.Wday>=1&&t.Wday<=7?t.Wday-1:0]);
 }else std::snprintf(text,sizeof text,"时间未同步");
 center(text,100,140,body,148);
}

// Official 7_SEG LIGHT differs from DARK only in background/ink. Reuse the
// already ported source layout and battery/steps/radio/temperature validity.
// This face is intentionally NOT inverted by the Home adapter.
void merchantLight(const State&s,const mite::Peripherals&p,const Observations&o,bool known){
 originalFace(s,p,o,known);
}
