#include "ui/mite_theme_zh/adapter.hpp"
#include "ui/mite_theme_stockface/watch_original.hpp"
#include "face_picker_view.hpp"
#include "settings_view.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace watchy;
int main(){
 State s{};s.nowEpochSeconds=1798559160;mite::Peripherals p{};mite2::Navigator nav;mite::Options o;o.utcOffsetSeconds=8*3600;nav.home(s,p);
 mite_stockface::Observations obs{};obs.wifi={true,true,true,true};obs.ble={true,false,true,false};obs.weatherSky=1;obs.weatherC=-7;
 auto draw=[&](int toast){hal::Frame f;watch_round::coverage().clear();auto report=mite_zh::render(s,false,p,nav,f,mite2::Gate::Interactive,o,mite_zh::PairingObservation::Unknown,obs);if(toast)lab::facePickerToast(f,report,toast==2);
  if(!report.rendered)printf("render failure clip %u missing %u forbidden %u\n",report.clippedPixels,report.missingStaticGlyphs,report.forbiddenCalls);
  assert(report.rendered&&!report.clippedPixels&&!report.missingStaticGlyphs&&!report.forbiddenCalls);return f;};
 for(unsigned mode=0;mode<11;++mode){
  watch_round::enabled()=mode==1;watch_original::enabled()=mode==2;watch_original::merchant()=mode>=3?mode-2:0;
  s.batteryEstimateKnown=false;s.batteryUsbHost=false;auto unknown=draw(false);
  s.batteryUsbHost=true;auto usb=draw(false);s.batteryEstimateKnown=true;s.batteryEstimatePct=50;auto usbWithEstimate=draw(false);assert(!memcmp(usb.data,usbWithEstimate.data,sizeof usb.data));s.batteryUsbHost=false;
  if(mode<3||mode==10){
   const bool classic=mode==2||mode==10,inverted=mode==2;const int x=classic?163:158,y=classic?78:80,w=classic?27:25,h=classic?11:10;
   const int dx=x+(w-13)/2,dy=y+(h-3)/2;
   for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx){bool dot=yy>=dy&&yy<dy+3&&((xx>=dx&&xx<dx+3)||(xx>=dx+5&&xx<dx+8)||(xx>=dx+10&&xx<dx+13));assert(unknown.ink(xx,yy)==(inverted?!dot:dot));}
   assert(memcmp(unknown.data,usb.data,sizeof usb.data));
   for(int yy=0;yy<200;++yy)for(int xx=0;xx<200;++xx)if(xx<x||xx>=x+w||yy<y||yy>=y+h)assert(unknown.ink(xx,yy)==usb.ink(xx,yy));
  }
  if(mode<2){
   assert(unknown.ink(154,84)&&unknown.ink(155,84)&&!unknown.ink(156,84));
   assert(unknown.ink(186,84)&&unknown.ink(185,84)&&!unknown.ink(184,84));
   assert(unknown.ink(170,77)&&unknown.ink(170,78)&&!unknown.ink(170,79));
   assert(unknown.ink(170,92)&&unknown.ink(170,91)&&!unknown.ink(170,90));
  }
#ifdef WATCHY_NATIVE422_DAILY
  p.steps.stepsValid=p.steps.stepsFresh=p.steps.backgroundFace=true;p.steps.steps=106;
  p.steps.partialOnly=true;auto partial=draw(false);p.steps.partialOnly=false;auto complete=draw(false);
  assert(!memcmp(partial.data,complete.data,sizeof partial.data));
  p.steps.stepsValid=p.steps.stepsFresh=p.steps.backgroundFace=false;
#endif
  s.batteryEstimateKnown=true;
  for(auto pct:{0u,1u,20u,50u,82u,99u,100u}){s.batteryEstimatePct=pct;auto face=draw(false);auto applied=draw(1);auto entering=draw(2);assert(memcmp(face.data,applied.data,sizeof face.data));assert(memcmp(face.data,entering.data,sizeof face.data));assert(memcmp(entering.data,applied.data,sizeof face.data));
   for(int y=0;y<200;++y)for(int x=0;x<200;++x)if(x<54||x>=146||y<81||y>=119)assert(face.ink(x,y)==applied.ink(x,y)&&face.ink(x,y)==entering.ink(x,y));
   if(mode<3||mode==10){
    assert(memcmp(unknown.data,face.data,sizeof face.data));
    const bool classic=mode==2||mode==10, inverted=mode==2;
    const int left=classic?163:158,top=classic?78:80,width=classic?27:25,height=classic?11:10;
    const int w=(int(pct)*width+50)/100,fill=pct&&!w?1:w;
    for(int y=top;y<top+height;++y)for(int x=left;x<left+width;++x)
     assert(face.ink(x,y)==(inverted?x>=left+fill:x<left+fill));
    if(mode<2&&pct==100){
     assert(!face.ink(156,84)&&!face.ink(157,84)&&face.ink(158,84));
     assert(face.ink(182,84)&&!face.ink(183,84)&&!face.ink(184,84));
    }
    // No percent glyph, no changed pixels anywhere outside the battery.
    for(int y=0;y<200;++y)for(int x=0;x<200;++x)
     if(x<left||x>=left+width||y<top||y>=top+height)assert(face.ink(x,y)==unknown.ink(x,y));
   }
  }
 }
 lab::SettingsData d;d.caps.battery=true;lab::SettingsList list;list.press(8,d);list.press(8,d);list.press(1,d);assert(list.page()==lab::SettingsPage::Battery);d.estimateKnown=true;
 for(auto pct:{0u,10u,50u,82u,100u}){d.estimatePct=pct;d.batteryReason=pct==100?faultui::Battery::Saturated:faultui::Battery::Estimated;char b[8];snprintf(b,sizeof b,"%u%%",pct);assert(!strcmp(lab::settingsRows(list.page(),d).row[0].value,b));hal::Frame f;auto rep=lab::renderSettingsList(list,d,f);if(!rep.rendered)printf("settings pct %u missing %u clip %u\n",pct,rep.missingStaticGlyphs,rep.clippedPixels);assert(rep.rendered);}
 puts("PASS 11 faces, 7 continuous-fill states, exact popup bounds, 5 Settings percentage states + USB bolt/unknown ellipsis");
}
