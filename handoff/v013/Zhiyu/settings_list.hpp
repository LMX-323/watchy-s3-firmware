#pragma once
#include <stdint.h>
#include <cstdio>
#include <cstring>
#include "display_preferences.hpp"
namespace lab {
// Physical button masks match SleepRuntime's {GPIO7,6,0,45} order.
enum class SettingsPage:uint8_t {Root,Computer,Display,Bluetooth,Wifi,Battery};
enum class SettingsIntent:uint8_t {None,Exit,OpenComputer,OpenDisplay,OpenBluetooth,OpenWifi,OpenBattery,
 SleepToggle,Hold,FaceToggle,GrayToggle,PartialToggle,BleToggle,BleConfirm,BleCancel,BleForget,BlePreview,WifiToggle,WeatherSyncToggle,PrivateSyncToggle};
struct SettingsCapabilities {bool bluetooth=false,wifi=false,battery=false,shortcuts=false;};
struct SettingsData {
 SettingsCapabilities caps;
 DisplayPreferences pref;
 bool usb=false,timeValid=false,sleepKnown=false,sleepEnabled=false,held=false,rtc=false;
 const char* wake="reset";
 bool bleEnabled=false,bleReady=false,bleFault=false,bleChallenge=false,blePreview=false;
 uint32_t bleNumber=0;bool weatherSyncEnabled=true,privateSyncEnabled=false;
 bool wifiOn=false,wifiConnected=false,wifiKnown=false,wifiAwake=false,wifiProvision=false,wifiError=false;
 bool batteryKnown=false;unsigned batteryBars=0;
};
struct SettingsRow {const char* label=nullptr;char value[24]{};SettingsIntent action=SettingsIntent::None;};
struct SettingsRows {
 SettingsRow row[8];uint8_t count=0;
 void add(const char* label,const char* value="",SettingsIntent action=SettingsIntent::None){
  if(count>=8)return;
  auto& r=row[count++];r.label=label;r.action=action;snprintf(r.value,sizeof r.value,"%s",value);
 }
};
inline const char* settingsTitle(SettingsPage page){
 switch(page){case SettingsPage::Computer:return "电脑连接";case SettingsPage::Display:return "显示";
 case SettingsPage::Bluetooth:return "蓝牙";case SettingsPage::Wifi:return "无线网";
 case SettingsPage::Battery:return "电池";default:return "设置";}
}
inline SettingsRows settingsRows(SettingsPage page,const SettingsData& d){
 SettingsRows r;using I=SettingsIntent;
 switch(page){
 case SettingsPage::Root:
  r.add("电脑连接","",I::OpenComputer);r.add("显示","",I::OpenDisplay);
  if(d.caps.bluetooth)r.add("蓝牙","",I::OpenBluetooth);
  if(d.caps.wifi)r.add("无线网","",I::OpenWifi);
  if(d.caps.battery)r.add("电池","",I::OpenBattery);
  break;
 case SettingsPage::Computer:
  r.add("USB",d.usb?"已连接":"未连接");r.add("时间来源",!d.timeValid?"未同步":d.rtc?"RTC":"USB");
  r.add("深睡",!d.sleepKnown?"未设置":d.sleepEnabled?"已开启":"已关闭",I::SleepToggle);
  r.add("唤醒",!strcmp(d.wake,"timer")?"定时":!strcmp(d.wake,"keys")?"按键":"重启");
  r.add("保持清醒",d.held?"已开启":"60s",I::Hold);break;
 case SettingsPage::Display:
  r.add("表盘",d.pref.round?"圆体":d.pref.original?"Watchy":"MiteOS",I::FaceToggle);
  r.add("灰阶",!d.pref.gray?"关闭":d.pref.round?"开启":"暂停",I::GrayToggle);
  r.add("局刷",!d.pref.partial?"关闭":d.pref.grayActive()?"暂停":"开启",I::PartialToggle);
  r.add("灰阶 局刷","实验");break;
 case SettingsPage::Bluetooth:
  if(!d.caps.bluetooth)break;
  if(d.bleChallenge){
   char code[8];snprintf(code,sizeof code,"%06lu",(unsigned long)(d.bleNumber%1000000u));
   r.add("配对码",code);r.add("确认配对","",I::BleConfirm);r.add("取消配对","",I::BleCancel);
  }else{
   r.add("蓝牙",d.bleFault?"状态未知":d.bleReady?"已连接":d.bleEnabled?(d.bleChallenge?"配对中":"连接中"):"关闭",I::BleToggle);
   r.add("通知内容",d.blePreview?"显示":"隐藏",I::BlePreview);
   r.add("清除配对","",I::BleForget);
   if(d.caps.shortcuts){
    r.add("天气同步",d.weatherSyncEnabled?"开启":"关闭",I::WeatherSyncToggle);
    r.add("日历位置",d.privateSyncEnabled?"开启":"关闭",I::PrivateSyncToggle);
   }
  }break;
 case SettingsPage::Wifi:
  if(!d.caps.wifi)break;
  r.add("无线网",d.wifiProvision?"USB 配网":d.wifiError?"状态未知":d.wifiConnected?"已连接":
      d.wifiOn||d.wifiAwake?"连接中":d.wifiKnown?"关闭":"状态未知",I::WifiToggle);
  if(d.wifiProvision)r.add("电脑连接","USB");break;
 case SettingsPage::Battery:
  if(d.caps.battery){
   char b[8];snprintf(b,sizeof b,"%u/3",d.batteryBars<=3?d.batteryBars:3);
   r.add("电量",d.batteryKnown?b:"状态未知");
  }break;
 }
 return r;
}
// Do not act on a newly moved focus until the screen has acknowledged it.
inline bool settingsKeyAllowed(uint8_t mask,bool dirty,bool busy,uint32_t drawn,uint32_t completed){
 return mask!=1||(!dirty&&!busy&&drawn!=0&&drawn==completed);
}
class SettingsList {
 SettingsPage page_=SettingsPage::Root;uint8_t focus_=0,rootFocus_=0;
 uint32_t revision_=0; // logical navigation, independent of screen refresh revisions
 void setFocus(uint8_t f){if(focus_!=f){focus_=f;++revision_;}}
 void setPage(SettingsPage p){if(page_!=p){page_=p;++revision_;}}
 static uint8_t clamp(uint8_t p,uint8_t count){return count?(p<count?p:count-1):0;}
 public:
 static constexpr uint8_t visible=4;
 SettingsPage page()const{return page_;}
 uint32_t revision()const{return revision_;}
 uint8_t focus(const SettingsRows&r)const{return clamp(focus_,r.count);}
 uint8_t first(const SettingsRows&r)const{const auto f=focus(r);return f>=visible?f-visible+1:0;}
 void reset(){setPage(SettingsPage::Root);setFocus(0);rootFocus_=0;}
 SettingsIntent press(uint8_t mask,const SettingsData& d){
  using I=SettingsIntent;const auto rows=settingsRows(page_,d);
  setFocus(focus(rows));
  if(mask==2){
   if(page_==SettingsPage::Root)return I::Exit;
   const bool cancel=page_==SettingsPage::Bluetooth&&d.bleChallenge;
   setPage(SettingsPage::Root);setFocus(rootFocus_);
   return cancel?I::BleCancel:I::None;
  }
  if(mask==4){if(focus_)setFocus(focus_-1);return I::None;}
  if(mask==8){if(focus_+1<rows.count)setFocus(focus_+1);return I::None;}
  if(mask!=1||!rows.count)return I::None;
  const auto a=rows.row[focus_].action;SettingsPage target=page_;
  switch(a){case I::OpenComputer:target=SettingsPage::Computer;break;case I::OpenDisplay:target=SettingsPage::Display;break;
   case I::OpenBluetooth:target=SettingsPage::Bluetooth;break;case I::OpenWifi:target=SettingsPage::Wifi;break;case I::OpenBattery:target=SettingsPage::Battery;break;default:return a;}
  if(target!=page_){rootFocus_=focus_;setFocus(0);setPage(target);}return I::None;
 }
};
// One stored physical confirm event. It may wait for the exact current logical
// row to be acknowledged, but never authorizes an unseen radio/privacy action.
class SettingsConfirmQueue {
 SettingsPage page_=SettingsPage::Root;uint8_t focus_=0;
 SettingsIntent action_=SettingsIntent::None;uint32_t revision_=0,at_=0;
 char value_[24]{};bool pending_=false;
 static bool ordinary(SettingsIntent a){
  using I=SettingsIntent;
  switch(a){
   case I::OpenComputer:case I::OpenDisplay:case I::OpenBluetooth:case I::OpenWifi:case I::OpenBattery:
   case I::SleepToggle:case I::Hold:case I::FaceToggle:case I::GrayToggle:case I::PartialToggle:return true;
   default:return false; // radio/credential/preview/forget actions require a new stable physical press
  }
 }
public:
 static constexpr uint32_t timeoutMs=8000; // above full-refresh BUSY, below a stale interaction
 enum class Result:uint8_t { Ignore,Execute,Deferred };
 bool pending()const{return pending_;}
 void cancel(){pending_=false;}
 Result request(const SettingsList& l,const SettingsData& d,bool ready,uint32_t now){
  if(pending_)return Result::Ignore; // coalesce repeated presses; never execute twice
  if(ready)return Result::Execute;
  const auto rows=settingsRows(l.page(),d);const auto f=l.focus(rows);
  if(!rows.count||!ordinary(rows.row[f].action))return Result::Ignore;
  page_=l.page();focus_=f;action_=rows.row[f].action;revision_=l.revision();at_=now;
  snprintf(value_,sizeof value_,"%s",rows.row[f].value);
  pending_=true;return Result::Deferred;
 }
 bool consume(const SettingsList& l,const SettingsData& d,bool ready,uint32_t now){
  if(!pending_)return false;
  const auto rows=settingsRows(l.page(),d);const auto f=l.focus(rows);
  if(uint32_t(now-at_)>=timeoutMs||l.page()!=page_||l.revision()!=revision_||
     f!=focus_||!rows.count||rows.row[f].action!=action_||strcmp(value_,rows.row[f].value)){
   cancel();return false;
  }
  if(!ready)return false;
  cancel();return true; // consume before dispatch to prevent reentry
 }
};
}
