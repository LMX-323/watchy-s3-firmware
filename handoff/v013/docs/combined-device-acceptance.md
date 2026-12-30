# PR5 下一版联合真机验收（后台计步、健康、天气、USB 电量）

云端编译和模拟不等于真机验收。不提供现成二进制；必须从本次精确 PR5 head 与提交源码在本地重建，记录本地编译 app SHA。先读 [ACCEPTANCE](ACCEPTANCE.md)、[steps](steps-runtime.md)、[health](health-runtime.md)、[weather](weather-runtime.md)、[battery](battery-diagnostic.md)、[WiFi](wifi-runtime.md)。不得擦除整片、写 NVS、修改分区/PSRAM 或猜测 GPIO；使用既有工厂恢复备份和可核对上一版 app，仅在确认设备为 ESP32-S3 16 MiB、app0 0x10000 / cap 0x300000 且备份可用时按批准的 app-only 流程执行。烧前后验证分区/NVS 不变，核对本地 app 字节与回读。任何挂起、识别失败或未确认异常停止立刻停止进一步试验，恢复已知上一版；不降低安全门槛。

## 构建

先核对 v0.11 ZIP SHA、固定 MiteOS/GFX 和 Arduino CLI 1.3.1/ESP32 core 3.3.5。保留原版正常布局和无线/显示默认关闭偏好。用户本轮要的完整功能使用新空目录：

```
python stage_v013.py --base <watchy-firmware> --mite <MiteOS> --gfx <Adafruit-GFX> --work <new-dir> --ble-runtime --wifi-runtime --steps-runtime --health-runtime --weather-runtime
```

Arduino CLI FQBN: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio`。`compiler.cpp.extra_flags` 逐字使用生成的 `include_flags.txt`，`compiler.c.elf.extra_flags` 逐字使用 `link_flags.txt`；有 Wi-Fi 时后者必须与 `wifi_link_flags.txt` 相同（8 个链接保护项，不省略）。默认构建不加上述 5 项参数仍可作保守对照；只有 `--weather-runtime` 可 USB 天气但未编译 Wi-Fi HTTPS。保持 MiteOS 私用依赖不重新分发。

## 安全启用顺序（每步健康再继续）

1. 启动后核查时间、USB、屏幕真实 ACK、物理键、原版/圆体表盘、当前 BLE/Wi-Fi、局刷与全刷、RTC 深睡、`STATUS`。停机、恢复、断连后均检查 NVS 和现有安全保护。切勿把串口日志的真实用户通知、Wi-Fi 凭据、IP 或天气地区/原始响应贴上公开仓库。
2. 电量：在USB接入、主机间歇识别、拔线20秒窗口检查 `BAT OBS` 不发生；九个采样阶段内重连应拒绝发布并清缓存。实际电池过量程仍显示 `?`，不要伪造3格。物理线仅充电或未枚举无法凭USB host/RX判定。显式 `BAT RAW` 在健康空闲 ACK 可人工诊断，不是自动采样，不把GPIO46猜成充电状态。
3. 计步先手动：从计步页启动60秒观察，对照实际步数/静止，验证真实BMA地址/ID、DRDY、数据有效、可退出、原寄存器恢复；达到有效样本前 `--`，有效静止才显示0。物理验证通过后，按用户明确偏好用USB `STEP BG 5` 或 `STEP BG 15`（先保守低占空比，再视需要1），每次最多8秒，利用已有普通分钟唤醒，结果在下一次正常表盘刷新。主表盘 `~` 为实际已采样累计，不推测未采样时段，不代表全天。`STEP BG OFF` 关闭确认恢复；`STEP BG CONT` 明确持续25Hz实际采样但会阻止深睡，仅用户主动选择且电量条件符合。未知电量离线默认暂停；仅用户明确授权 `STEP BG 5 UNKNOWN` 或 `15 UNKNOWN`，禁用未知电量连续计步；已知0格始终暂停。
4. 健康先手动：在健康页按键开始，普通静息（不要故意改变氧饱和度），与可靠的普通脉搏读数对照；无接触/移动拒绝，取消、超时、正常完成、软件复位后均核实 MAX30102 的关断/LED为0以及BMA原寄存器；若停止未确认禁休眠并禁止重新测量。只有成功手动物理测量且关闭确认后，才允许健康页UP/DN或USB `HEALTH BG 15` 选择（支持5/10/15/30，优先15/30）。每次<=20秒，不新增Wake；结果下一分钟显示，缓存过期清除。未知电量例外仅在成功手动验证、15/30分钟模式且用户明确授权 `HEALTH BG UNKNOWN ON` 后允许，`HEALTH BG UNKNOWN OFF` 关闭；已知0、USB host/RX近期稳定窗口、活跃无线、手动计步/故障始终阻止。软件或冷复位关闭后台；可信深睡才保留设置。`HEALTH BG OFF` 清计划/缓存，`HEALTH OFF` 取消/关掉光学功能。血氧比例R仅诊断；无真实校准始终显示百分比未知，非医疗。
5. 仲裁：持续/间歇后台计步可在健康测量前暂停，恢复仅在PPG停机、BMA租约归还、其他正常门槛通过后；不能中断手动计步。任何关闭失败立即锁定休眠；不要重启绕过保护。天气请求不抢活跃传感器，健康/计步/电量/再配网等不抢天气 worker；持续计步和活跃无线状态可能令天气或健康跳过/延迟当前时段，不能假装已更新。不要以连续采样的续航估计替代实际电流测量。
6. 天气USB：可信PC时间同步，停止占用串口，运行 `python tools/watchy_weather_usb.py COMx`（真实端口替换COMx），等 `WEATHER OK`，下一次正常主表盘绘制才更新。Wi-Fi：通过已验证物理菜单及既有 USB 安全配网连接，使用同Watch206 `https://wttr.in/?format=j2`；不主动开网络，不记录地点或原始响应。成功30min、失败5min、TTL1h，IP出口可能不是实际位置，实际网络/CA/HTTP需验证。连续计步忙时Wi-Fi天气延后，USB同步可用，不强制停手动实验。`WEATHER REJECTED`、非法/未来时间、断网、过期/冷启动必须保持未知或有效旧值，不使用芯片温度伪装气温。
7. 核实没有单独后台正常完成刷屏、没有新 wake 定时；后台采样/网络可延长现有唤醒窗口，故实际功耗需测。用同一玻璃/温度、原有局刷启用及对照流程观察帧 trace，分钟画面保留已批准刷新策略；安全故障或用户导航仍可另刷，不把安全故障当常规后台完成。不得在无授权情况下长期启用后台或真实健康测量；示例测试只用模拟/正常静息数据，禁止故意改变血氧。
