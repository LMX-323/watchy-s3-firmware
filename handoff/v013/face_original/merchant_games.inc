/*
 * Layout adapted from SQFMI Watchy examples Pokemon, Mario, Tetris.
 * Copyright (c) SQFMI; MIT notice in accompanying SQFMI-MIT.txt.
 * Re-created generic sprite and grid artwork is original to this port;
 * no commercial-game sprite, bitmap, logo or font is redistributed.
 * These render-only faces do not access sensors, radio, time or storage.
 */
static const uint8_t merchantDigitRows[10][7]={
 {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},
 {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
 {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};
static void merchantDigit(int n,int x,int y,int c,bool grid){
 for(int j=0;j<7;++j)for(int i=0;i<5;++i){
  const bool on=n>=0?n<10&&(merchantDigitRows[n][j]&(16u>>i)):j==3&&i>=1&&i<=3;
  if(!on)continue;
  mDisplay.fillRect(x+i*c,y+j*c,c,c,FOREGROUND_COLOR);
  if(grid&&c>=5)mDisplay.drawRect(x+i*c+1,y+j*c+1,c-2,c-2,BACKGROUND_COLOR);
 }
}
static void merchantSprite(const char*const* rows,int w,int h,int x,int y,int scale){
 for(int j=0;j<h;++j)for(int i=0;i<w;++i)if(rows[j][i]=='#')mDisplay.fillRect(x+i*scale,y+j*scale,scale,scale,FOREGROUND_COLOR);
}
static void merchantBattery(const State&s,int x,int y,int w){
 mDisplay.drawRect(x,y,w,8,FOREGROUND_COLOR);mDisplay.fillRect(x+w,y+2,2,4,FOREGROUND_COLOR);
 if(!s.batteryBarsKnown||s.batteryBars>3){const int q=x+w/2-1;mDisplay.drawFastHLine(q,y+1,3,FOREGROUND_COLOR);mDisplay.drawPixel(q+2,y+2,FOREGROUND_COLOR);mDisplay.drawPixel(q+1,y+3,FOREGROUND_COLOR);mDisplay.drawPixel(q+1,y+5,FOREGROUND_COLOR);return;}
 const int cell=(w-4)/3;
 for(unsigned j=0;j<s.batteryBars;++j)mDisplay.fillRect(x+2+int(j)*cell,y+2,cell-1,4,FOREGROUND_COLOR);
}
static void merchantStepsText(const StepsView&s,char*b,size_t cap){
 if(stepsValid(s))std::snprintf(b,cap,"%lu",static_cast<unsigned long>(s.steps));
 else std::snprintf(b,cap,"--");
}
static void merchantShortDate(bool known,char*b,size_t cap){
 if(known){const auto&t=MiteOS::currentTime;std::snprintf(b,cap,"%u/%u",unsigned(t.Month),unsigned(t.Day));}
 else std::snprintf(b,cap,"--");
}
static void merchantClockText(bool known,char*b,size_t cap){
 if(known){const auto&t=MiteOS::currentTime;std::snprintf(b,cap,"%02u:%02u",unsigned(t.Hour),unsigned(t.Minute));}
 else std::snprintf(b,cap,"--:--");
}
// Creature encounter layout: independently drawn mechanical owl and small explorer,
// actual battery/steps/status instead of fictional health and battle statistics.
void merchantPokemon(const State&s,const mite::Peripherals&p,const Observations&o,bool known){
 static const char* const owl[]={
 "...............","....###.###....","...#...#...#...","..#.........#..",
 ".##.###.###.##.",".#...#...#...#.",".#.....#.....#.",".##...###...##.",
 "..#.........#..","..###.....###..",".....#####.....",".....#...#.....",
 "...###...###...","..............."
 };
 static const char* const robot[]={
 "......###......",".......#.......","...#########...","..#.........#..",
 "..#..#...#..#..","..#.........#..","...#########...","......###......",
 "....#######....","..###..#..###..","..#.#..#..#.#..","....#######....",
 "....##...##....","...###...###...","..............."
 };
 const auto c=FOREGROUND_COLOR;
 left("电量",9,24,sm,100);
 merchantBattery(s,18,31,66);
 mDisplay.drawLine(7,26,7,46,c);mDisplay.drawFastHLine(7,46,83,c);mDisplay.drawLine(90,46,98,50,c);
 merchantSprite(owl,15,14,124,19,4);
 mDisplay.drawFastHLine(116,80,77,c);mDisplay.drawFastHLine(124,82,61,c);
 merchantSprite(robot,15,15,15,69,4);
 mDisplay.drawFastHLine(5,132,78,c);mDisplay.drawFastHLine(10,134,68,c);
 left("步数",95,94,sm,190);
 char stepsText[16];merchantStepsText(p.steps,stepsText,sizeof stepsText);
 right(stepsText,190,111,sm,95);
 if(stepsValid(p.steps)&&merchantPartial(p.steps))left("~",96,111,sm,105);
 mDisplay.drawFastHLine(93,116,100,c);mDisplay.drawLine(93,116,85,124,c);mDisplay.drawFastVLine(192,100,17,c);
 if(p.steps.synthetic&&stepsValid(p.steps))left("模拟",95,128,sm,190);
 // Two-pane dialogue with balanced Chinese labels and tabular clock.
 mDisplay.drawRect(1,138,198,60,c);mDisplay.drawRect(3,140,194,56,c);
 mDisplay.drawFastVLine(84,140,56,c);mDisplay.drawFastVLine(86,140,56,c);
 char time[10];merchantClockText(known,time,sizeof time);
 centerInk("时间",43,155,sm,74);center(time,43,181,head,74);
 char date[10];merchantShortDate(known,date,sizeof date);
 left("日期",94,155,sm,130);right(date,190,155,sm,132);
 left("温度",94,176,sm,131);
 char temp[12]="--";const bool weather=merchantWeatherSky(o)>=1&&merchantWeatherSky(o)<=4&&merchantWeatherC(o)>=-90&&merchantWeatherC(o)<=60;
 if(weather)std::snprintf(temp,sizeof temp,"%d℃",int(merchantWeatherC(o)));
 right(temp,190,176,sm,132);
 if(inbox::count(s)){
  center("通知",112,191,sm,40);char n[5];std::snprintf(n,sizeof n,"%u%s",unsigned(inbox::count(s)),s.notificationOverflow?"+":"");
  right(n,190,191,sm,132);
 }
}
// Platform clock: retain four 44-pixel digit blocks, active column elevation,
// coin-like collectible and floor/platform layout without copying game art.
static void merchantPlatform(int x,int y,int w,int h){
 const auto c=FOREGROUND_COLOR;
 mDisplay.drawRect(x,y,w,h,c);mDisplay.drawRect(x+3,y+3,w-6,h-6,c);
 for(int yy=y+5;yy<y+h-4;yy+=7)mDisplay.drawFastHLine(x+5,yy,w-10,c);
}
void merchantMario(const State&,const mite::Peripherals&,const Observations&,bool known){
 int digs[4]={-1,-1,-1,-1};int pos=3;
 if(known){const auto&t=MiteOS::currentTime;
  digs[0]=t.Hour/10;digs[1]=t.Hour%10;digs[2]=t.Minute/10;digs[3]=t.Minute%10;
  if(digs[1]==0&&digs[2]==0&&digs[3]==0)pos=0;
  else if(digs[2]==0&&digs[3]==0)pos=1;
  else if(digs[3]==0)pos=2;
 }
 const auto c=FOREGROUND_COLOR;
 for(int i=0;i<4;++i){int x=6+48*i,y=i==pos?38:58;
  mDisplay.drawRect(x,y,44,44,c);mDisplay.drawRect(x+2,y+2,40,40,c);
  for(int j=0;j<3;++j)mDisplay.drawPixel(x+4+j*17,y+4,c);
  merchantDigit(digs[i],x+9,y+4,5,false);
 }
 const int cx=28+48*pos;
 // Diamond collectible, not a proprietary coin sprite.
 for(int j=0;j<2;++j){
  mDisplay.drawLine(cx,5+j,cx+11-j,17,c);mDisplay.drawLine(cx+11-j,17,cx,30-j,c);
  mDisplay.drawLine(cx,30-j,cx-11+j,17,c);mDisplay.drawLine(cx-11+j,17,cx,5+j,c);
 }
 mDisplay.drawFastVLine(cx,13,9,c);
 // Pixel astronaut leaping toward the changing digit.
 static const char*const jumper[]={
 ".....###.....","....#####....","...#######...","...#....##...",
 "...#....##...","....#####....","......#......","...#######...",
 "..#.#.#.#.##.","..#.#.#.#.#..","....#####....",".....#.#.....",
 "....##.##....","...##...##...","..##.....##.."
 };
 int jx=cx-20;if(jx<2)jx=2;if(jx>159)jx=159;
 merchantSprite(jumper,13,15,jx,88,3);
 // Platforms alternate with digit progress, and stay inside the panel.
 if(pos==0)merchantPlatform(116,134,42,47);
 else if(pos==1||pos==2){merchantPlatform(6,134,42,47);merchantPlatform(152,134,42,47);}
 else merchantPlatform(84,134,42,47);
 mDisplay.fillRect(0,181,200,3,c);
 for(int y=185;y<200;y+=7){
  mDisplay.drawFastHLine(0,y,200,c);
  for(int x=(y==192?7:0);x<200;x+=14)mDisplay.drawFastVLine(x,y,200-y<7?200-y:7,c);
 }
}
// Block clock: retain two vertically stacked pairs (40x60) and a right status
// column. Individually authored square mosaics, not the upstream game bitmap.
void merchantTetris(const State&s,const mite::Peripherals&p,const Observations&,bool known){
 const auto c=FOREGROUND_COLOR;
 mDisplay.drawFastVLine(0,0,200,c);mDisplay.drawFastVLine(131,0,200,c);
 for(int y=0;y<200;y+=5){mDisplay.drawRect(1,y,4,5,c);mDisplay.drawRect(127,y,4,5,c);}
 for(int y=0;y<200;y+=10)for(int x=7;x<126;x+=10)mDisplay.drawPixel(x,y,c);
 int digs[4]={-1,-1,-1,-1};
 if(known){const auto&t=MiteOS::currentTime;digs[0]=t.Hour/10;digs[1]=t.Hour%10;digs[2]=t.Minute/10;digs[3]=t.Minute%10;}
 merchantDigit(digs[0],25,20,8,true);merchantDigit(digs[1],75,20,8,true);
 merchantDigit(digs[2],25,110,8,true);merchantDigit(digs[3],75,110,8,true);
 mDisplay.fillRect(63,88,5,5,c);mDisplay.fillRect(63,96,5,5,c);
 mDisplay.drawRect(135,14,64,42,c);centerInk(p.steps.synthetic&&stepsValid(p.steps)?"步数模拟":merchantPartial(p.steps)&&stepsValid(p.steps)?"步数~":"步数",167,29,sm,58);
 char count[16];merchantStepsText(p.steps,count,sizeof count);
 center(count,167,46,sm,62);

 mDisplay.drawRect(135,59,64,37,c);centerInk("电量",167,74,sm,58);merchantBattery(s,145,82,42);
 mDisplay.drawRect(135,100,64,35,c);centerInk("日期",167,114,sm,58);
 char date[10];merchantShortDate(known,date,sizeof date);center(date,167,128,sm,58);
 mDisplay.drawRect(140,145,54,48,c);mDisplay.drawRect(142,147,50,44,c);
 // Original-style preview panel, static decorative non-commercial mosaic.
 for(int y=0;y<3;++y)for(int x=0;x<3;++x)if((x+y)%2==0){mDisplay.fillRect(155+x*8,157+y*8,8,8,c);mDisplay.drawRect(156+x*8,158+y*8,6,6,BACKGROUND_COLOR);}
}
