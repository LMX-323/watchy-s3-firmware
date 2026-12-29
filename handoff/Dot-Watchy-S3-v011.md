Dot，用户明确委托你继续开发智鱼物联改版 Watchy-S3。请现在接手实现，完成后直接回传给原本地 Codex 会话进行真机验证。用户原话「将这些报告和问题交给dot，让他继续适配，优先解决低功耗深睡、按键唤醒、墨水屏局刷和 RTC 保时问题，完成后交给你真机验证。」请通过 send_message_to_thread 发回 hostId=local，threadId=01a2c183-6558-7061-b71f-2964b5c5d744，沿用原私有交接仓库 LMX-323/watchy-s3-firmware 新分支或直接回传源码补丁、版本、哈希、构建和测试记录、真机验收步骤。请勿另开本地会话，烧录由本地 Codex 负责。

基线为你交接的 handoff/watchy-s3-v011，edb65396a2a1f5deedd2fd90dd874d1e86067145，工坊像素黑体+原版数字。请基于下附真机运行入口开发，保留 UI、HAL 保护与可恢复的 USB 调试窗口。不要从锁定演示入口或微雪 Watch206 起步。

本地真机报告
- ESP32-S3 v0.2，40MHz，16MiB Quad 3.3V，内置8MiB PSRAM 引脚复用，必须禁用。原厂整片双读逐字节哈希相同，恢复文件已与实物核对，保存在本地。仅一个 ota_0 app0，偏移 0x10000 容量 0x300000，SPIFFS 0x310000。原厂 boot、分区表、OTA 均保留验证通过。只交付 app，勿改布局、写 NVS、全擦或强开其他外设。
- 本地最终镜像 738864 B SHA256 b7d2e3f7c990413cb22823ad2ac657f4d9ebbdedd75dc1ccb33ae0b057bf3f01，已写入并逐字节读回。实屏中文日期、大数字、菜单和四键经用户确认，键值与串口吻合。自动启动版串口 page=0 render=1 forbidden=0 clip=0 missing=0，BUSY 高低正常、跨分钟全刷通过。GPIO7/6/0/45 分别菜单/返回/上/下，低有效，空闲1111。商家确认 GDEH0154D67 200×200，非示例 T8。GPIO46充电、40 SD使能极性待证，禁止驱动。保持健康、音频、TF、BLE 等锁定。
- 当前 loop 每5ms轮询，MCU 不睡，更新后仅屏休眠。全刷同步阻塞会漏短按。重启实测 epoch=0，CDC 115200 发 T+十位 UTC 秒授时后正常走时，UTC+8。SDK RTC+HRT 内部RC，外置32k未验证。原厂休眠后 USB 短暂枚举，菜单唤醒抓取 USB-Serial/JTAG 可重进 ROM；普通 RTS 可能停留 DOWNLOAD，esptool S3 watchdog_reset 可启动。

优先实现并提供可分阶段验证的版本
1. 空闲深睡、按下分钟边界定时唤醒，保留接线维护/安全退出模式，阻止按住键时反复唤醒，错误安全回退。禁止盲改电源轨。功耗待实测。
2. 7/6/0 的 RTC 低电平唤醒、去抖和唤醒键只派发一次。GPIO45 非 RTC，保留清醒时下键，说明深睡限制，别伪造四键唤醒。
3. D67 局刷，处理字节对齐、前后帧、休眠丢控制器 RAM、BUSY 超时、残影和定期全刷。冷启动或状态不可信回全刷，避免未经证实的波形。
4. 深睡保时、漂移观测、跨日和复位原因，区分深睡与断电，时间失效明确显示未同步，保留串口校时。提供可核验日志与主机测试，区分已测和待真机。

构建为 Arduino CLI 1.3.1，Arduino-ESP32 3.3.5，esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio（仅容量模板）。compiler.c.elf.extra_flags=-Wl,--wrap=nvs_flash_init。使用原 simulator/native_windows_zlabs/native_build.py portable_stage 在 interactive/patch_stage.py 之前停止，Windows soft stage 按 as_posix 大小写敏感排序。112文件清单 2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851。include 路径相对 staged/miteos_dependency_locked_zlabs/src 为 .、bridge/include、mite_dep/src、mite_dep/gfx、mite_dep/shim、ui/mite_theme_v2/upstream、ui/mite_theme_zh、ui/mite_theme_stockface。以下每行独立一个 src/*.cpp 包装文件，不要合并。
```cpp
#include "mite_dep/gfx/Adafruit_GFX.cpp"
#include "ui/mite_inspired/navigation.cpp"
#include "ui/mite_theme_stockface/home.cpp"
#include "ui/mite_theme_v2/navigation.cpp"
#include "ui/mite_theme_zh/adapter.cpp"
#include "ui/mite_theme_zh/zh_text.cpp"
#include "portable/firmware_core.cpp"
#include "portable/view_model.cpp"
#include "mite_dep/shim/host_globals.cpp"
#include "mite_dep/src/UI/AppPage.cpp"
#include "mite_dep/src/UI/Page.cpp"
#include "mite_dep/src/UI/TimerPage.cpp"
#include "mite_dep/src/UI/Watchfaces/SEG7Watchface.cpp"

```
当前 Zhiyu/Zhiyu.ino 完整内容如下
```cpp
#include "ui/mite_theme_zh/adapter.hpp"
#include <sys/time.h>
#include <esp_timer.h>
#include <esp_ota_ops.h>
#include <SPI.h>
#if !CONFIG_IDF_TARGET_ESP32S3 || defined(BOARD_HAS_PSRAM) || CONFIG_SPIRAM_BOOT_INIT || !ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error Incorrect board configuration
#endif
// Prevent Arduino startup from formatting an incompatible factory NVS.
extern "C" esp_err_t __wrap_nvs_flash_init(){ return ESP_ERR_NOT_SUPPORTED; }
namespace lab {
using namespace watchy;
State state{};
mite2::Navigator nav;
mite::Peripherals peripherals;
hal::Frame frame;
constexpr int cs=33,dc=34,rst=35,busy=36;
constexpr int keys[]={7,6,0,45};
bool enabled=false,fault=false,dirty=true;
int64_t nextDraw=0;
void command(uint8_t cmd,std::initializer_list<uint8_t> data={}){
  digitalWrite(dc,LOW); digitalWrite(cs,LOW); SPI.transfer(cmd); digitalWrite(dc,HIGH);
  for(auto b:data) SPI.transfer(b);
  digitalWrite(cs,HIGH);
}
bool waitLevel(int level,uint32_t limit){
  auto t=millis();
  while(digitalRead(busy)!=level){if(millis()-t>=limit)return false;delay(1);}
  return true;
}
bool full(){
  digitalWrite(rst,LOW);delay(10);digitalWrite(rst,HIGH);delay(30);
  if(!waitLevel(LOW,500))return false;
  command(0x12);delay(15);
  if(!waitLevel(LOW,500))return false;
  command(1,{199,0,0});command(0x11,{3});
  command(0x44,{0,24});command(0x45,{0,0,199,0});
  command(0x3c,{5});command(0x18,{0x80});
  command(0x4e,{0});command(0x4f,{0,0});
  command(0x24);digitalWrite(cs,LOW);
  for(auto b:frame.data)SPI.transfer(uint8_t(~b));
  digitalWrite(cs,HIGH);
  command(0x22,{0xf7});command(0x20);
  if(!waitLevel(HIGH,180)||!waitLevel(LOW,6000))return false;
  command(0x10,{1});
  return true;
}
void arm(){
  if(enabled||fault||ESP.getPsramSize()||ESP.getFlashChipSize()!=16777216)return;
  pinMode(busy,INPUT);
  for(int pin:{cs,dc,rst}){pinMode(pin,OUTPUT);digitalWrite(pin,HIGH);}
  SPI.begin(47,-1,48,-1);
  enabled=dirty=true;
}
void show(){
  auto r=mite_zh::render(state,false,peripherals,nav,frame);
  Serial.printf("page=%u render=%d forbidden=%u clip=%u missing=%u\n",unsigned(nav.state().page),r.rendered,r.forbiddenCalls,r.clippedPixels,r.missingStaticGlyphs);
  if(!r.rendered){fault=true;return;}
  SPI.beginTransaction(SPISettings(100000,MSBFIRST,SPI_MODE0));
  bool ok=full();SPI.endTransaction();
  Serial.println(ok?"BUSY high-low; inspect glass":"BUSY fault; halted");
  fault=!ok;
}
void status(){
  Serial.printf("Zhiyu v011 lab app=%lx flash=%u psram=%u epoch=%lld uptime_us=%lld panel=%d fault=%d keys=%d%d%d%d\n",
    (unsigned long)esp_ota_get_running_partition()->address,ESP.getFlashChipSize(),ESP.getPsramSize(),
    (long long)time(nullptr),esp_timer_get_time(),enabled,fault,digitalRead(7),digitalRead(6),digitalRead(0),digitalRead(45));
}
void input(){
  static char buf[20];static unsigned n=0;
  while(Serial.available()){
    int c=Serial.read();if(c=='\r')continue;
    if(c!='\n'){if(n<sizeof buf-1)buf[n++]=c;else n=sizeof buf;continue;}
    if(n>=sizeof buf){n=0;continue;}
    buf[n]=0;n=0;
    if(!strcmp(buf,"D67"))arm();
    if(!strcmp(buf,"REFRESH"))dirty=true;
    if(buf[0]=='T'&&strlen(buf)==11&&strspn(buf+1,"0123456789")==10){
      timeval t{strtoll(buf+1,nullptr,10),0};
      if(t.tv_sec>=1735689600&&t.tv_sec<4102444800LL && !settimeofday(&t,nullptr))dirty=true;
    }
    status();
  }
}
void poll(){
  static uint8_t raw=0,last=0;static uint32_t changed=0;static bool released=false;
  uint8_t mask=0;for(int i=0;i<4;i++)if(!digitalRead(keys[i]))mask|=1<<i;
  if(raw!=mask){raw=mask;changed=millis();return;}
  if(millis()-changed<40)return;
  if(!mask)released=true;
  if(last==mask)return;
  last=mask;Serial.printf("key mask=%u\n",mask);
  if(!mask||!released)return;
  released=false;if(mask&(mask-1))return;
  auto a=nav.dispatch(Button(__builtin_ctz(unsigned(mask))),state,peripherals);
  if(a.intent!=mite::Intent::None)Serial.println("intent locked");
  dirty=true;
}
void tick(){
  input();poll();
  auto t=time(nullptr);uint64_t epoch=t>=1735689600?t:0;
  if(epoch/60!=state.nowEpochSeconds/60 && nav.state().page==mite::Page::Home)dirty=true;
  state.nowEpochSeconds=epoch;
  if(enabled&&!fault&&dirty&&esp_timer_get_time()>=nextDraw){
    dirty=false;show();nextDraw=esp_timer_get_time()+2000000;
  }
  delay(5);
}
}
void setup(){
  Serial.begin(115200);
  for(int k:lab::keys)pinMode(k,INPUT);
  // D67 full refresh confirmed on this board. Allow a CDC time sync before the first draw.
  lab::arm();
  lab::nextDraw=esp_timer_get_time()+3000000;
  lab::status();
}
void loop(){lab::tick();}


```
