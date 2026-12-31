#pragma once
#include <stdint.h>
namespace watchy { namespace faultui {
// UI-only classification. No driver writes, recovery retries, voltage
// calibration, safety thresholds, permissions or resource scheduling changes.
enum class Battery:uint8_t { Waiting,Disabled,UsbGuard,Charging,ChargeUnstable,AdcOverRange,AdcUnderRange,AdcSpread,Invalid,CalibrationRange,CalibrationIncomplete,Estimated,Calibrated,Cached,ClockInvalid };
inline const char* batteryStatus(Battery b,bool known,unsigned bars){
 if(known&&bars<=3){
   // Zero bars denotes existing low voltage band, NOT an independently
   // verified low-voltage limit or physical state-of-charge.
   if(b==Battery::Estimated)return bars?"估算分档":"估算较低";
   if(b==Battery::Calibrated)return bars?"校准分档":"电量偏低";
   if(b==Battery::Cached)return bars?"缓存分档":"缓存偏低";
 }
 switch(b){
 case Battery::Disabled:return "采样关闭";
 case Battery::UsbGuard:return "USB 保护";
 case Battery::Charging:return "充电中";
 case Battery::ChargeUnstable:return "状态不稳";
 case Battery::AdcOverRange:return "ADC 超范围";
 case Battery::AdcUnderRange:return "读数过低";
 case Battery::AdcSpread:return "读数不稳";
 case Battery::CalibrationRange:return "超出校准";
 case Battery::CalibrationIncomplete:return "参数不全";
 case Battery::ClockInvalid:return "时间异常";
 case Battery::Invalid:return "读数异常";
 default:return "等待采样";
 }
}
inline const char* batteryHint(Battery b,bool known,unsigned bars){
 if(known&&bars==0&&(b==Battery::Estimated||b==Battery::Calibrated||b==Battery::Cached))return "建议充电";
 switch(b){
 case Battery::UsbGuard:return "拔线后重测";
 case Battery::AdcOverRange:case Battery::AdcUnderRange:case Battery::CalibrationRange:case Battery::CalibrationIncomplete:return "检查校准";
 case Battery::AdcSpread:case Battery::ChargeUnstable:return "等待稳定";
 case Battery::ClockInvalid:return "同步时间";
 case Battery::Estimated:return "未校准";
 case Battery::Cached:return "等待更新";
 default:return "--";
 }
}
// Matches stable wire/diagnostic PPG failure values; static assertion in
// staged bridge verifies that enum values have not changed.
enum class Health:uint8_t { None,Unavailable,SafetyStop,Motion,Driver,Contact,Signal,Timing,Timeout,Cancelled,Shutdown };
inline const char* healthStatus(Health h){
 switch(h){
 case Health::Unavailable:return "传感器未就绪";
 case Health::SafetyStop:return "安全停止";
 case Health::Motion:return "运动干扰";
 case Health::Driver:return "传感器异常";
 case Health::Contact:return "接触不良";
 case Health::Signal:return "信号异常";
 case Health::Timing:return "采样异常";
 case Health::Timeout:return "测量超时";
 case Health::Cancelled:return "已取消";
 case Health::Shutdown:return "停止未确认";
 default:return "测量失败";
 }
}
inline const char* healthHint(Health h){
 switch(h){
 case Health::Motion:return "保持静止";
 case Health::Signal:case Health::Contact:case Health::Timeout:return "检查佩戴后重试";
 case Health::SafetyStop:return "检查电量和状态";
 case Health::Shutdown:return "检查硬件状态";
 default:return "检查后重试";
 }
}
// Use original Mount enumeration; unknown is not evidence of absent media.
enum class Storage:uint8_t {Unknown,Absent,Unmounted,ReadOnly,ReadWrite,Fault};
inline const char* storageHint(Storage s,bool checkAllowed){
 switch(s){
 case Storage::Absent:case Storage::Fault:return "请检查TF卡";
 case Storage::Unknown:return checkAllowed?"可手动检测":"未启用检测";
 case Storage::Unmounted:return "未挂载";
 default:return "无自动写入";
 }
}
}}
