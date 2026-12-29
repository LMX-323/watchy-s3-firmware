# Watchy-S3 v0.12 休眠、三键唤醒与保时候选

本模块接入已真机验证的智鱼改版 Watchy-S3 入口（不是模拟器、非微雪）。已知
GPIO7 / GPIO6 / GPIO0 / GPIO45 对应菜单、返回、上、下，低有效，空闲 1111。
仅使用 7/6/0 的 RTC EXT1 低电平唤醒以及 RTC 定时器；GPIO45 不是 RTC IO，
只能在 MCU 醒着时用于下键导航。GPIO0 是启动绑带脚，必须遵守原厂正常启动
配置；在冷上电或硬复位时按住 BOOT(GPIO0) 可能进入下载模式，不得以该状态
宣称按键唤醒成功。没有改动 GPIO45/46 的电源绑带、未确认的 GPIO40、PSRAM、
充电电路、NVS、eFuse、无线、TF、健康或其他外设。

## 策略及接口

- **首次刷入/冷启动/非深睡复位默认维护模式**（深睡 OFF），系统时间显示
  未同步；使用串口 `T<10位UTC秒>` 校时。即使 SDK 在非深睡复位后残留一个
  合理的日期，也不把它当作已验证日期。 `SLEEP ON` 明确启用试验；必须先
  校时。 `SLEEP OFF` 禁用；在清醒时也可以同时长按菜单+返回 >1.2s 进入
  保持清醒的维护模式，不需要碰 BOOT/PWR。
- 只有用户启用、时间可信、Home、当前分钟的实屏已经完成且控制器已获得
  休眠确认、全部按键稳定释放、没有串口待处理数据及 USB 防护窗口通过，才会
  提交睡眠。要求真实显示完成时刻对应的帧 epoch（`trySleep(..., renderedEpoch)`），
  不使用将来/旧的刷新请求冒充完成。仅在下一 UTC 分钟边界距当前≥250ms时
  进入睡眠，边界不足就先等待下一次正常绘制。
- 按键变化/交互/串口会把活动窗口延长到20s；三键唤醒之后保留至少20s维护
  窗口；纯定时唤醒至少3s。呈现可能延长等待。Home之外不主动深睡（菜单、业务
  若需未来增加闲置退出，另做明确状态恢复）。USB-Serial/JTAG host SOF 检测
  或串口有待处理数据时保持清醒；最近一次正检测后还需连续≥20s无host。
  但该 USB API 不是物理 VBUS 检测，存在丢失/主机休眠假阴性。首次验证请
  用手动 OFF 保持维护；在 ON 中插线不一定单独唤醒，先唤醒菜单键再连接。
  GPIO21 插线检测极性和实物走线未验证，故不驱动也不依赖。
- 所有 RTC 唤醒键使用 INPUT_ONLY + RTC pull-up，检查启动前空闲电平，任一键
  仍按住或 USB/时间状态改变便回到数字输入并延期。采用 ESP-IDF
  `esp_deep_sleep_try_to_start()`，可在唤醒源已经触发时拒绝入睡；失败后关
  策略、撤销本模块的唤醒源及 RTC mux，保留 USB 调试入口，避免反复重启。
  按键硬件防抖为40ms软件稳定确认；EXT1锁存的**单一**有效位至多派发一次
  （即使唤醒短按在 setup 前已释放），若仍按住则必须全释放稳定后才能再次
  派发；多键歧义/未知 GPIO 按谨慎策略不派发。清醒时 GPIO45 正常工作。
- RTC 存储仅 48B CRC32 意向记录：版本、序号、入睡/定时目标和最近明确校时。
  只有 ESP_RST_DEEPSLEEP、已验证 TIMER 或 EXT1 原因、有效 CRC/时间范围/时序
  一致，才继续信任 SDK RTC+HRT 的系统时间并恢复用户睡眠许可。硬复位或
  断电不会用这个记录自行造一个时间；若醒来 RTC 时钟未保留（读到0等）、
  超范围、倒退或异常提前/晚醒，返回epoch=0、关闭深睡并等待串口重新校时。
  `restored()/sleepSequence()` 为可选上一屏 RTC 记录提供序号校验依据，
  CPU 重启不代表屏幕控制器 RAM 保留。可选 `beforeEnter(seq)` 回调只写已确认
  屏幕保留记录，不改变 IO，回调后仍复核时间与睡眠条件。
- RTC 与硬件定时器都可能使用未经实测的内部RC慢时钟。当前不切换外置32k。
  状态行输出 reset/wake 原因、EXT1位图、上次提交的睡眠起止时间、开机采样
  时间、实际是否读取到可信时间、最近校时以及相对于校时前时钟的 correction_s。
  定时目标与 SDK 时间的差仅证明一致性，不是相对于现实 UTC 的漂移测量；
  必须以独立 PC/NTP 基准进行记录。跨分钟/跨日以 UTC 绝对秒处理，现有表盘
  仍按 UTC+8 显示，不在睡眠层另做时区补偿。

## Host 回归

```bash
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -O2 tests/test_sleep.cpp -o /tmp/watchy-sleep-test
/tmp/watchy-sleep-test
```

覆盖正常/短唤醒/持续按下/抖动/多键/冷启动持键、millis 回绕；EXT1 三键映射
与 GPIO45 排除；标准 CRC32 与篡改、冷复位拒绝、timer/按键唤醒时序、越界/
跨日/失效；USB、忙、按键、未校时、错误帧时间、最短睡眠窗等互锁。
这是纯策略验证，不代表真实 GPIO 低电平、板级漏电或 RTC 漂移已经验收。

## 实机分阶段验收（由原 Codex 会话进行）

1. 使用原 0x10000 / 3MB app0 布局，仅写验证好的应用镜像，不动整片已核对
   的原厂双备份、原 boot、partition、OTA、NVS。冷启动插 USB，确认默认 OFF，
   epoch=0/未同步；发送 T<10位UTC秒> 后逐秒读回及跨分钟，确认现有UI与四键。
2. 维护态测试 `SLEEP ON`：电脑连接期间观察USB保持至少 20s；未拔线不应
   入睡。 `SLEEP OFF`、菜单+返回长按均应停止自动睡眠；重复确认。测试
   USB host 检测、主机睡眠、串口窗口，不需拔插其他设备。
3. 首次纯定时试验：显式 ON、Home、实屏确认、拔USB。跨下一分钟后再短按菜单
   唤醒，抓取串口 status（如果菜单键导致导航，先返回 Home）。核对
   ESP_RST_DEEPSLEEP、TIMER/EXT1原因、wake_record=1、序号递增、RTC时间非零。
   校时失效/睡眠失败时应 OFF 并有诊断；不声称四键均唤醒。
4. 分别测试 GPIO7/6/0 短按唤醒；每次仅一个真实菜单/返回/上动作，持键 3秒不
   重复事件；直至释放后再按才有新事件。GPIO0 测试中若遇 ROM DOWNLOAD，
   记录独立结果，先按既有 esptool watchdog_reset 恢复正常 app，不要写 eFuse。
   GPIO45在深睡时不能承诺唤醒，仅验证清醒导航。按住键绝不允许循环深睡/唤醒。
5. RTC：PC事先校时，连续5、30、60分钟及过夜再读串口（重校时前）。记录真实
   UTC、表时、深睡次数、温度与 correction_s，计算实际漂移秒/小时或ppm；
   跨本地午夜也要确认日期。另测试非深睡复位与完全断电，未知时间明确显示，
   重校时前不进入深睡。若 RTC retention 不工作，保持OFF，核对 SDK RTC+HRT
   配置和外置时钟实际电路后另安排验证，不能以估算值补齐。
6. 功耗真实电池侧测量（USB 不接）；先做原 v0.11、v0.12 maintenance OFF、
   v0.12 deep ON同板对照。独立仪表记录整个一分钟周期（含刷屏和活动窗口），
   不从 ESP32 数据手册或 USB 供电推断整机续航。若USB维护窗口、任一键或 RTC
   不稳定，回到 OFF/上一已验证 app，留诊断而不继续强改电源轨。

## 官方接口依据

- [ESP-IDF 5.5.3 Sleep Modes](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/api-reference/system/sleep_modes.html)
- [ESP-IDF v5.5.2 esp_sleep.h](https://github.com/espressif/esp-idf/blob/v5.5.2/components/esp_hw_support/include/esp_sleep.h)
- [ESP-IDF v5.5.2 USB Serial/JTAG header](https://github.com/espressif/esp-idf/blob/v5.5.2/components/esp_driver_usb_serial_jtag/include/driver/usb_serial_jtag.h)
- [ESP32-S3 System Time](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/system_time.html)
- [ESP32-S3 boot mode selection](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html)

不修改原厂引脚电路；以上 API 能力不是本 PCB 真机行为证明。
