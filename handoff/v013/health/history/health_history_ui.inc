// Included inside the actual adapter.cpp anonymous namespace.
// Application-header standard: same top row and Small pixel CJK face as
// the Back/Up labels. Page numbers use the existing optical-size matching
// Information digit run, the same baseline and the same fixed center lanes.
void healthHeader(bool synthetic,unsigned page){
 right(synthetic?"模拟":"健康",102,21,sm,66);
 infoNativeLine(page==1?"1/2":"2/2",4,106,139,21,InfoFace::OpticalSmall,InfoAlign::Left);
}
// Plot isolated points only; no connecting lines or synthetic gaps.
void healthHistory(const HealthView& h,const lab::healthhist::View& history){
 healthHeader(h.synthetic,2);
 const int x0=29,x1=192,top1=55,bottom1=97,top2=119,bottom2=157;
 unsigned hrMax=120,hrMin=40,oxMin=90,nh=0,no=0;
 for(auto p:history.points){if(p.hr){++nh;if(p.hr>hrMax)hrMax=((unsigned(p.hr)+19)/20)*20;if(p.hr<hrMin)hrMin=20;}if(p.oxygen){++no;if(p.oxygen<90)oxMin=70;}}
 left("心率",6,49,sm,78);right("次/分",192,49,sm,82);
 left("血氧参考",6,113,sm,90);right("%",192,113,sm,30);
 auto axes=[&](int top,int bottom,unsigned lo,unsigned hi){
  mDisplay.drawFastVLine(x0,top,bottom-top+1,FOREGROUND_COLOR);
  mDisplay.drawFastHLine(x0,bottom,x1-x0+1,FOREGROUND_COLOR);
  char b[12];snprintf(b,sizeof b,"%u",hi);right(b,x0-3,top+4,sm,0);
  snprintf(b,sizeof b,"%u",lo);right(b,x0-3,bottom,sm,0);
  for(unsigned i=0;i<5;++i){const int x=x0+int(i)*(x1-x0)/4;
   mDisplay.drawFastVLine(x,bottom+1,3,FOREGROUND_COLOR);
  }
 };
 axes(top1,bottom1,hrMin,hrMax);axes(top2,bottom2,oxMin,100);
 for(unsigned i=0;i<lab::healthhist::Slots;++i){
  const auto p=history.points[i];const int x=x0+1+int(i)*(x1-x0-2)/(lab::healthhist::Slots-1);
  if(p.hr&&p.hr>=hrMin&&p.hr<=hrMax){const int y=bottom1-1-int(p.hr-hrMin)*(bottom1-top1-2)/(hrMax-hrMin);mDisplay.drawFastVLine(x,y,2,FOREGROUND_COLOR);}
  if(p.oxygen&&p.oxygen>=oxMin&&p.oxygen<=100){const int y=bottom2-1-int(p.oxygen-oxMin)*(bottom2-top2-2)/(100-oxMin);mDisplay.drawFastVLine(x,y,2,FOREGROUND_COLOR);}
 }
 const char* empty=history.clockKnown?"暂无数据":"时间未知";
 if(!nh)center(empty,111,(top1+bottom1)/2+4,sm,140);
 if(!no)center(empty,111,(top2+bottom2)/2+4,sm,140);
 left("-24h",x0-3,172,sm,72);center("-12h",(x0+x1)/2,172,sm,42);right("现在",x1,172,sm,148);
}
