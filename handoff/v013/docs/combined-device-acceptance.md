# 联合真机验收：PR5 → PR6 → 通知及设备问题修复

云端编译和模拟不等于真机验收。不提供现成二进制；必须从本次精确合并源码（PR6 949938877da7b37cfad626ee9139481518aeb150 加本次增量；PR5 8f9d50a10b94560ccbfb0c855e2d8b77984c7f27 已在 PR6 内）在本地重建，记录本地编译 app SHA。先读 [ACCEPTANCE](ACCEPTANCE.md)、[steps](steps-runtime.md)、[health](health-runtime.md)、[weather](weather-runtime.md)、[battery](battery-diagnostic.md)、[WiFi](wifi-runtime.md)。不得擦除整片、写 NVS、修改分区/PSRAM 或猜测 GPIO；使用既有工厂恢复备份和可核对上一版 app，仅在确认设备为 ESP32-S3 16 MiB、app0 0x10000 / cap 0x300000 且备份可用时按批准的 app-only 流程执行。烧前后验证分区/NVS 不变，核对本地 app 字节与回读。任何挂起、识别失败或未确认异常停止立刻停止进一步试验，恢复已知上一版；不降低安全门槛。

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


## 本轮新增的验收矩阵（待真机，分阶段不强制同时启用）

- **设置延迟及残影**：先确认黑白局刷可用，不改现有100kHz SPI、LUT或四灰阶保护。分别测同一设置页小移动、翻页、设置族主/子菜单往返和BUSY期间的单次确认；每种同等条件多次，记录按键接受 → 0x20 激活 → 刷新 BUSY 下降 → 最终ACK的各阶段和总时延、dirty bytes 与 ram_bytes、median/P95。既往约395ms仅指BUSY高电平，不等于总响应。单次确认必须等显示目标状态后仅执行一次，取消/超时/焦点移位/安全擦除不能误执行。跨应用、四灰阶/深睡/安全模式的必要全刷和故障门仍保留。只有实际证明SPI传输是瓶颈，才另建400kHz实验，不直接调快量产候选。
- **通知和无线**：由用户本人在 iPhone 确认配对；原白名单、受信且加密、真实状态判断不变。已授权本机预览默认开启（未认证不取正文），设置中可关闭；测试关闭后仅请求来源、晚到片段/旧代次不可泄出，断连/撤销清理缓存及必要一次擦除。使用合成通知验证三行列表、最多八条、真实8+溢出、详情分页、UID移动/删除、Back和断连。两款表盘测试四种 WiFi/BLE 状态（禁用/已开启未连接/连接/未知）；通知只替换天气图标，温度/°C原像素不变，清空/断连恢复天气或功能未编译时原chip图标。普通通知同页更新不额外全刷，只有实际已显示内容风险触发擦除。无正文、设备ID、真实通知截图或凭据发布。
- **计步诊断**：先静止60秒和停止回读，再进行30/100步各三次、正常及快慢走/持物、办公误触、短走。记录 STEP DIAG 中真实样本数、间隔、超限、拒绝/确认候选统计与人工对照，短走/弱步态已知仍可能漏计，不按倍率补偿；原始个体轨迹和值留在本地，不入公开仓库。真实25Hz、总步数精度、全天硬件计数仍待验证。退出、后台采样、CONT→PPG暂停/恢复、低电量与重启守卫按上节。
- **腕部 PPG**：按 [候选复测说明](ppg-wrist-candidate.md) 分别无接触、移动、指尖及手腕普通静息复测（每类至少三次，停机后核实熄灯及寄存器回读），记录质量阶段/错误、仅成功率，不发布个人HR/R。新低幅滤波与条件ADC范围不增加LED电流/时间；不能把指尖成功视作腕部验证，未标定SpO2一直未知。出现发热不适或停机不确认，立即停止实验。禁止故意改变血氧、猜测校准系数。
- **USB天气**：正式工具通过共享open_serial先禁DTR/RTS再开端口，独立可信时钟恢复后重新fetch；只读STATUS等待完整健康ACK和时间戳，推送一次并确认WEATHER OK。验证时间无效/旧时间戳/断开/ACK丢失均不修改时钟、深睡偏好或重复写入。未开通真实无线则仍验证USB单独路径；不在活跃PPG、STEP、天气worker时尝试注入。实际本地安全临时流程的成功不等于本次正式脚本已真机验收。
- **电量**：先测试USB接入不自动采样、短暂断开与拔线静置20秒、深睡恢复，无新增唤醒。BAT RAW 仅在健康确认空闲时显式读取；独立安全已校准电表的电芯端电压/真实分压/ADC上下范围和实际充电极性须经合格人员在厂家确认安全测点核实，不能拆封电芯或在未知焊盘尝试。高于量程仍为问号，电芯额定4.45V不是本机充电终止读数，不用4.2V百分比表。核实零至三格和未知区别；不强行伪造三格，若量程不足须记录硬件限制。BLE、深睡、低频/持续采样耗电分项测量，并核实停机后恢复；后台功能须已知非0电量且手动成功与停机确认，未知覆盖仅本人明确授权的低频条件，不能同时打开所有高耗电模式作为首测。
- **发布与恢复**：本次云端真正默认及五个运行时组合编译、主机回归、NVS八链接保护项、五运行时符号检查通过；不替代真机屏幕、无线、电量、传感器与功耗验证。出现未确认停机等异常停止并执行既有恢复方案，保留可追溯上一次app和工厂备份，不擦除整片、不修改分区或NVS。个人现场日志仅本地存档，不上传公共仓库。


## Post-install optimization acceptance (hardware pending)

Keep baseline commit 49f67662c6f45818358220f45c1cb625ff790f73 recoverable. Build exact pinned v011 archive, MiteOS/GFX commits, Arduino CLI 1.3.1/core3.3.5 using the generated flags and full five-runtime option set. Confirm 16MiB, app0 address/cap, no PSRAM, no partition/NVS changes and previous app-only recovery available; verify actual local app by readback. No full erase, no unapproved device writes, no unsupported GPIO/feature blobs.

- Interaction: A/B baseline at 100kHz versus candidate setting; record key accepted, first transfer, last transfer, activation 0x20, BUSY rise/fall, final ACK; per-panel fixed fixture and environment. Small/large same page, page navigation, settings family and coalesced confirm; record actual RAM bytes/dirty window/chunks, median/P95. Compare handling during BUSY and faults, gray/full/partial, sleep/retained frame and private-content erasure. A faster clock must be explicit experiment with immediate fallback; ordinary full LUT / unproved four-gray partial not silently altered.
- Power: capture baseline and candidate under comparable known voltage and stable radio conditions. Measure current externally at approved safe points only by qualified person; report averages and intervals (idle, screen update, BLE connected idle/reconnect, WiFi weather, step periodic/continuous, PPG, deep sleep) over repeated runs. Software state time/energy estimates are not calibrated mA/percent without actual terminal voltage and external measurement, not proof of charge level. Check logging overhead, reset/RTC rollover, ADC invalid/rail/USB host guard and no additional wakes. Preserve no false bar or charge indication and stop uncertainty blocks sleep.
- BLE: user personally authenticates. Test reconnect after screen off, phone sleep, short/long loss, invalid/forgot peer, timeout, numeric confirm, no automatic unauthorized bonding, default off until requested. Live authorized in-session preview behavior retained. Verify clear on disconnect/stop/preview opt-out (late response generation rejected), eight entry cache and detail navigation, no personal text stored or uploaded. Measure internal memory before/init/connected/disconnect and during burst of synthetic notifications, minimum free/largest block and stack high water if provided; check legacy bridge baseline changed capacity against explicit bounded structure sizes, no heap trend across cycles. Do not weaken NVS guard or substitute unverified trusted peer.
- BMA422: begin read-only identity/status verification only. Hardware feature-engine/FIFO/IRQ behavior remains unsupported until exact variant, manufacturer authorized firmware/config blob, wiring, interrupt routing/power rail and retained counter verified. Do not attempt blind register/feature blob injection. Existing software runtime test 30/100 normal counts, short walks, nonwalking office, continuity / stop readbacks and ownership with PPG. Report genuine sampled counts vs unknown; private personal measurements stay local.
- Integration: run default + all owners, generated eight NVS wrappers and seven linked proof refs; confirm PPG after manual safe completion only, no unvalidated SpO2, weather worker deferral and USB timestamp handshake. Steps/PPG/WiFi shared arbitration, healthy ACK requirement, existing wake owner; stale cached data cleared. Background result must not add ordinary display refresh and no new wake source. Any failure stop further device experimentation rather than weaken guard.


Command-specific follow-up: D67 SPI 100 / 400 and D67 SPARSE ON / OFF are deliberately USB-only, volatile trials; test each independently before testing jointly. Confirm profile reverts after a completed in-flight refresh when the USB host is lost, not during a BUSY write; fault lock remains. The candidate never claims new LUT or four-gray partial support. Record actual timing before evaluating whether to adopt a faster daily profile.

Power commands PWR RESET and PWR STATUS collect observed owner-state time, categories overlap and current_measurement_available=0. BAT CAL INFO and BAT CAL CHECK are read-only review of independent three-point terminal/ADC data; do not automatically apply calibration, insert simulated measurement numbers or raise charge limit. The ordinary 3134mV over-range case must remain unknown. See docs/power-review.md. BMA family probe uses STEP HW PROBE explicitly only with STEP BG OFF, local USB, idle/healthy and no sensor owner; count_valid=0 is intentional. Do not upload feature blobs or activate unverified interrupts. See docs/bma-hardware-steps.md.

BLE reconnect after trusted session is RAM-only, bounded without silent new pairing, stops and clears cache on revoked permission, host failure, timeout or explicit user action. USB, active screen/probes/sensor tasks retain fast normal loop cadence; 20ms authenticated quiet Home polling is not light sleep and not a measured current reduction. Actual SoC power management / BLE controller modem-sleep build flags are not enabled in this SDK configuration. No real iPhone validation or current test performed by cloud. See docs/ble-runtime.md.
