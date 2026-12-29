# 智鱼 Watchy-S3 v0.12 实机回传

本地 Windows，2026-12-29。基线 2b244fb01adb263bc9fcb40193ebf1badd77540a。复用 v0.11 实物验证的 13 个独立包装单元，核对 SHA256SUMS 全部 12 项和 ZLabs 112 个文件（清单 2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851）。独立目录构建，入口与三个头文件未经改动。本分支继承这套源码，原厂备份、设备标识、串口原始日志和私用依赖均不随报告上传。

## 构建与写入

Arduino CLI 1.3.1、ESP32 3.3.5、原 FQBN、原 NVS wrap。16 MB DIO，PSRAM disabled。nm 有 __wrap_nvs_flash_init，无 esp_psram_init。静态 DRAM 37464 B，.rtc.data 5080 B，未实测空闲堆。Windows 应用 771792 B，比云端少 48 B，SHA256 1e80442756c3fe002455966a6dfbe9b267853b3168485efd1c388a9d7f989c29。esptool image_info 校验和与镜像哈希均有效。
原厂双备份和 v0.11 镜像保留。写前核对同一芯片、安全配置和原始分区。实物单 app0 0x10000 / 0x300000。仅写 0x10000–0xccfff，189 扇区，共 774144 B 含 FF 填充，逐字节读回匹配。写前和写后 boot、分区表、OTA 都经 verify-flash 匹配。NVS 未写，未全擦。保留当前范围回退到 v0.11 与原厂的两套镜像，均仅保存在本地。

## A 通过

- 冷启动 epoch=0，valid=0，fault=cold-needs-sync，sleep=0，requested_partial=0，rtc_partial=0，panel=1，full=1，frame=1/1。实测 CDC 授时后时间、中文表盘与四键由用户目检正常。未做物理断电。
- 菜单、下、上、返回键掩码依次 1、8、4、2。mask=4 在第 5 帧 ACK 前收到，ACK 5 后再渲染，随后 ACK 6；返回后 page=0、frame=7/7。另一次 REFRESH 期间 STATUS 读出 busy=1、frame=11/12，之后 busy=0、frame=12/12，fault=0。未人为注入 BUSY 故障。
- Windows COM4，USB Serial/JTAG 303A:1001。运行 v0.12 正常维护状态下 esptool 5.1.0 -p COM4 --before usb-reset --after no-reset --connect-attempts 2 --no-stub flash-id 成功，未按 BOOT，未增加写入。用 esptool 4.14.0 ESP32S3ROM.watchdog_reset() 后重新识别 COM4，正常启动 v0.12，需重新校时。不能由此断定原厂应用的 USB 问题在所有电源状态均解决。

## B 核心流程通过，长时测试待补

串口 T 授时、HOME、SLEEP ON。插线状态释放串口 26 s，超过 20 s 保护窗口，uptime 从 134.23 s 增至 160.80 s，sleep=1 valid=1 usb_host=1 seq=0，无复位，跨分钟 ACK。未配置 GPIO21，未把 SOF 当作 VBUS 检测。
- 第一次离线，用户确认自动走了两分钟。Windows 记录端口离线约 195 s，21:05 分钟边界重新枚举。reset=8 wake=4 ext1=0 wake_record=1 seq=3 valid=1，prev_start_us=1798549460044799 prev_target_us=1798549500000000 boot_us=1798549500043489，usb_host=1。开机 1.02s 时 busy=1，5.50s 时 ACK 1/1。外部参考 1798549500.361 s 时设备秒数 1798549501，随后整秒校时 correction_s=0。没有捕获物理插头插入时刻，不能保证深睡中插线立即唤醒；已确认定时唤醒可重新识别主机。
- 第二轮用户按引导检查 GPIO45 深睡无响应、GPIO7 长按进一次菜单、6 返回唤醒通知、0 短按唤醒任务、菜单+返回 1.2s 退出，用户反馈全部符合。最后一次保留的原因 reset=8 wake=3 ext1=1 wake_record=1 seq=7，GPIO0 唤醒后派发 mask=4，page=4。USB 回接时已经 sleep=0 valid=1 fault=maintenance-chord，设备 epoch=1798549787，PC=1798549787.532。IO7/6 仅有用户行为观察，固件仅保留末次唤醒原因。组合键附近另有一次 mask=1，未改变任务页；不能据此保证组合键完全无单键副作用。建议下一版延迟裁决组合键，增加短环形唤醒记录，逐次记录原因及派发。
- 短时睡眠和分钟唤醒可用。未做 10/60 分钟独立漂移、过午夜、断电、外部 32 kHz 或仪表电流测量。不以共享慢时钟的内部差值推算精度和续航。

## C1 实屏失败，C2 未执行

清醒，SLEEP OFF，授时、HOME，确认全刷和面板无故障后 PARTIAL ON。下表为同一启动周期内的实际累计计数。

| 动作 | frame | full | partial |
| --- | ---: | ---: | ---: |
| 21:10 建立全刷基线 | 4 | 3 | 0 |
| 21:11 跳分 | 5 | 3 | 1 |
| 菜单 mask=1 | 6 | 4 | 1 |
| 上 mask=4 | 7 | 4 | 2 |
| 下 mask=8 | 8 | 4 | 3 |
| 返回 mask=2 | 9 | 5 | 3 |
| 21:12 跳分 | 10 | 5 | 4 |
| PARTIAL OFF 强制全刷 | 11 | 6 | 4 |
| REFRESH | 12 | 7 | 4 |

用户明确确认分钟数字和菜单两处都有残影，恢复全刷后两处均正常。未确认黑块。收到反馈后立即关闭局刷并恢复全刷。面板 BUSY 未超时，渲染器无裁切缺字，frame=12/12 busy=0 fault=0 requested_partial=0 rtc_partial=0。ACK 不能证明画面正确。未继续 5 次/5 分钟周期测试，未启用 PARTIAL RTC ON。0x26/0x24 全帧写入、0xFC/0x83 序列来自源码和执行分支，未用逻辑分析仪测 SPI，不声称已确认具体窗口电气行为或故障根因。

最终恢复 B 配置 HOME、SLEEP ON、PARTIAL OFF、PARTIAL RTC OFF。串口 frame=17/17 full=11 partial=4 sleep=1 valid=1 usb_host=1 fault=none。冷重启后仍默认关闭深睡，需再次授时并显式开启。

## 建议下一轮

1. 继续默认仅全刷。D67 先补日志，输出 lastWindow 字节和像素范围、前后帧摘要、波形与 BUSY 上下沿时长。用可控黑白块、数字和选中框单步测试，逐项核对上电初始化、两银行极性和写入次序、局刷窗口和休眠恢复。经用户确认画面正常才推进跨睡局刷。
2. 建议增加“电脑连接/维护模式”菜单，显示是否已检测 USB 主机、当前深睡开关和最近一次唤醒原因。支持限时保持清醒，保留菜单+返回退出深睡及原生自动下载。主机已识别时无需手动进 BOOT。离线深睡期间先用菜单唤醒或等下一分钟，不能保证插线立即醒。没有验证 GPIO21，不要增加未确认的 VBUS 唤醒。
3. 继续保留冷启动默认 OFF 与 UTC 校时。明确指示时间无效，不将深睡保时宣传为掉电保时。健康、录音、TF、BLE、Wi-Fi、GPIO40/46 和其他未知电源控制均未启用。
