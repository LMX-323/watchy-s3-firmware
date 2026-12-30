# Watchy-S3 v0.12 · 真机迭代交接与验收

## 基线与边界
来源：`handoff/watchy-s3-v011-device-to-dot` @ 3f2e08e76037ef36bfe1c19c7d50714214097ebf，`handoff/Dot-Watchy-S3-v011.md` 中的真实烧录入口。原始项目 ZIP @ edb65396a2a1f5deedd2fd90dd874d1e86067145，SHA256 08241ef49f601ea4cc0a2391d6d15619fbad943cd60c886402e15d971401a372。新代码是原本地 `Zhiyu/Zhiyu.ino` 的替换和新增头文件，不是替换整套项目；保留旧源码和已验证原厂备份。ZLabs 112文件清单 SHA256 2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851；原始 UI、字库、页面和锁定的外设意图不改。

开发候选仅适用已确认智鱼改版 ESP32-S3、16 MiB Flash、PSRAM禁用，真实 app0 0x10000 / 0x300000。只允许原本地 Codex 核对原厂双份备份、设备/分区、回滚路径后写 app-only、读回验证，并保留原厂 bootloader/分区/NVS/OTA；**不得写 merged、不得全擦、不得改分区或 eFuse**。本轮没有测试真实手表，不自动刷机。所有音频、TF、健康、蓝牙、Wi-Fi、充电、SD轨仍锁定。固件中的 USB 连接检测只是 USB-Serial/JTAG 主机 SOF 的观测，不等于已经验证 VBUS。保留无条件冷启动串口维护及实体按键退出。

## 本轮候选的四个分阶段操作
1. **A：安全基线**。烧录后默认 SLEEP OFF，PARTIAL OFF；仅 D67 全刷使用旧验证命令序列，改为小块 SPI 传输和非阻塞 BUSY 状态机。先在 USB 接线时验证默认中文表盘、四键、菜单和短按。STATUS 输出完整刷新次数、故障、待提交/已确认帧编号。若 BUSY 超时，停止发送面板命令、保持维护串口、不允许深睡；记录具体 lastError、回退。不把 BUSY 完成等同于肉眼屏幕正确。
2. **B：离线深睡 + 保时**。保持 PARTIAL OFF，串口 115200、LF 终止：
   - `T<十位UTC Unix秒>`（不加空格，当前时间的实际 UTC epoch）后 STATUS；时区固定 UTC+8 显示。
   - `HOME` 回表盘；`SLEEP ON` 显式尝试。USB 插着时不得睡；检测到主机后有至少20s安全窗口。拔 USB 后单独观察跨分钟刷新。必须等待按键松开，并确认最新分钟的画面完成、面板休眠指令发送、无故障；仅主表盘允许深睡。
   - 菜单/返回/上键 IO7/6/0 低有效 EXT1 唤醒，每次只派发一次。IO45 下键只在清醒时可用，不属 RTC 唤醒脚。测试短按、长按、保持不放、两键、分钟边界；持续按住不得滚动反复睡醒。完全断电或非深睡复位后默认 OFF，epoch=0；深睡保时凭 SDK RTC+HRT 系统时钟、单用 CRC 记录和唤醒原因验证；失败明确显示日期未同步并保持唤醒。不能用软件伪造 RTC 或外部32k 时钟。
   - 维护：按菜单+返回约1.2秒取消自动深睡；如在睡眠中需先唤醒。连接 USB 后 `SLEEP OFF`，`STATUS`。若 native CDC 不可见，使用已在此板验证的 ROM 进入及 watchdog reset 路径，勿靠多次盲擦。
   - 比较1/10/60分钟和午夜跨日对照外部 UTC，记录 STATUS 的 reset/wake、seq、prev_start_us、prev_target_us、boot_us、correction_s；系统 RTC 与休眠定时器可能同源，内部相互符合不能证明绝对漂移低。记录外部时间参考与修正量。
3. **C1：清醒局刷**。先 SLEEP OFF，`PARTIAL ON`，按键切换并观测小脏区变化、BUSY高低、屏幕残影、边界。必须先有全刷确认。旧/新两完整银行都重新写入（因为每次 EPD hibernate/reset 丢 RAM），字节对齐的脏区与 OTP 0xFC 更新，0x83 独立关电后 Hibernate。仅使用精确 D67 上游技术依据，非 T8 驱动。5次间隔、5min或大脏区强制全刷。该波形仍须本板验证。若表现异常，`PARTIAL OFF` 后 REFRESH 或回滚；BUSY fault 则冷重启后默认关闭。
4. **C2：仅在 B 与 C1 均通过之后**，`PARTIAL RTC ON` 显式允许跨深睡局刷实验。使用 5028B RTC 记录，包含上次已确认帧、CRC、带同一睡眠序号、UTC时间、全刷年龄及连续局刷计数；深睡回归时先校验真实 deep-wake 睡眠记录与同一序号、CRC，再恢复前帧。控制器 RAM 仍视为未知，重新写两银行。没有可信基线、时间无效、CRC坏、冷启动、睡眠周期不可信、大面积变化或年龄/计数达阈值均全刷。唤醒后 record 一次性消费。禁止把“保存了缓存”表示为面板物理已正确显示。PARTIAL RTC OFF 停止跨睡实验，PARTIAL OFF 禁用所有局刷。再次 RETURN 或 REFRESH 仍应保守回全刷。

## 验收记录要求
- 每阶段保存 USB log、真实实屏及按键行为，未实测的项目明确写未验收。A通过再B，B通过再C1。失败立即停在前一已验证阶段。C2 非默认且有物理残影风险，先少量测试；用户现有备份可回滚。
- 先记录编译工具链、app-only 镜像 SHA256 与字节、原厂分区、读回一致证据。分区模板与原厂布局不同，禁止写生成的 bootloader/partitions/merged。
- 建议在没有USB且电池端接可靠功耗仪时记录：全刷能量/时长、局刷包含完整两银行写入的能量/时长、普通等待、深睡静态及平均每分钟能量。USB 供电或估算不算真实电池寿命。
- `STATUS` 的时间来自有效 RTC+HRT；未调整外部晶振/未知 GPIO40、46。实测漏按需提供时长与发生 BUSY 阶段，不能仅用模拟测试宣布解决。
