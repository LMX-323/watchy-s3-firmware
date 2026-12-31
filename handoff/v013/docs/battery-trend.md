# Watchy-S3 TF 只读探测、独立写入证明和限时 ADC 趋势

这是 PR12 的独立候选，**不是日用固件，也不是自动完整放电**。尚无真机 TF、分压、充电极性、截止电压或保护验证。不修改分区、NVS、bootloader 或充电电路；不允许内部 SPIFFS、FFat 或尾区作趋势备用。已观测 USB 下 45 个 raw=4095、对应 mV=3134、GPIO46=1，仅为输入饱和及原始状态；不认定满电百分比/电芯端电压/充电极性。GPIO40 商家示例拉低、用途说明 SD 使能，但实际供电范围仍不明，**本代码从不驱动 GPIO40**。GPIO3 是启动绑带；仅启动后明确串口请求才按已知 SDMMC 1-bit CLK4/CMD3/D0 5 配置，不猜供电脚。

## 编译与配置信息

原 CLI 1.3.1/core 3.3.5、16MB DIO HWCDC 无PSRAM，app0 0x10000/0x300000；本地冻结依赖、原 flags/link guards 不变。

|构建|参数|
|---|---|
|日用基线|无 battery flag|
|旧限时诊断|`--battery-log`|
|旧持久化候选|`--battery-log --battery-persist`|
|旧完整测试锁定候选|`--battery-log --battery-persist --battery-full`，所有 FULL gates=0|
|新诊断/趋势锁定候选|`--battery-log --battery-persist --battery-trend`，FULL gates=0、FILE gate=0、TF 写入/趋势 gates=0|

新 profile 与 `--battery-full` 互斥；编译时拒绝任何内部 FAT 或非零 FULL gates。默认只开放原始只读探测，不开放 TF 写入和趋势。旧完整模式低压停机锁、异步期限、ACK 期限、无周期深睡兜底和终止画面不变。新 profile 也复用无周期睡眠兜底处理存储超时/故障；正常短时完成恢复普通表盘，而不是声称耗尽关机。

### A. 首次只读探测（单独现场授权后）

默认 gates 为0，USB本地、健康Home、原睡眠/板型守卫符合：
- `BAT TF INFO` / `BAT TF STATUS`：引脚、状态、上次物理容量/FS候选、gate。
- `BAT TF PROBE`：独立 worker 调 SDMMC host/card_init，1-bit 400kHz，**无文件系统挂载**，只读 LBA0，若是有效 MBR 最多再读取一个 FAT/exFAT候选分区的 boot sector；不读目录、不输出文件名及文件内容、不格式化、不修复。卡类型和字节容量来自 CSD，FS 为可信程度有限的 boot-sector 候选（不是实际挂载成功），FS total是 BPB 卷字节数（0=unknown）；剩余空间无法严格只读取得，明确 unknown。stage 1=host/slot/DMA配置、2=card_init、3=LBA0读、4=MBR候选boot读、5=释放，返回原SDK错误码与ms。`card=1` 与 FS识别/可写是不同证据。初始化会有 SD 协议瞬态配置，但无用户扇区写命令，并非取证硬件写保护器。
- `BAT TF UNMOUNT`：取消一次性写授权；raw probe及每次任务都自行释放host/挂载，未保留挂载；忙时拒绝，绝不强制关闭另一个任务。无卡/坏卡返回错误；若驱动12秒未返回，禁止后续卡操作，USB在场时不自动复位；需人工安全恢复。不能在当前已插卡而缺乏供电证据时自行拉低GPIO40。如果默认电路未供电、不能识别，停止，向商家确认而不探脚。不因识别失败而启用内部Flash。

### B. 单独明确授权的新文件写入证明（不是上一步的一部分）

仅在用户明确允许实际写专用已备份空TF、只读物理证据可靠、引脚/供电确认后由本地重新构建 `-DWATCHY_BAT_TF_TEST_ALLOWED=1`；此 gate **不是** 持久化验证通过，也不需要提前将 `WATCHY_BAT_TF_VERIFIED` 置1。仍保持趋势 gate=0、FULL=0。在测试版重新 `BAT TF PROBE`。
1. `BAT TF TEST AUTHORIZE`：确认只允许新建一个测试文件，授权有效60秒、一次性；USB断开清除。不能通过PROBE或INFO写入。
2. `BAT TF TEST START`：预分配 128KiB `TST<UTC epoch>.BIN`，O_RDWR|O_CREAT|O_EXCL，不覆盖；填确定性模式、同步、关闭、重开、逐字节全量比较、CRC32。stage 1=挂载/独占建文件/预分配、2=模式写+sync、3=重开、4=逐字节及CRC验证；打印 stage、errno（0表示无具体 POSIX errno，例如CRC不匹配）、epoch/seed/crc（十进制）、reset/wake。文件留存，无自动删除。测试挂载正常 FAT RW，明确不是严格只读；formatOnFail=false。关闭/重开、短写或同步失败立即停止；30秒任务期限后不强杀/关闭驱动，只标记锁定并保留有效文件可能性。
3. 记录 epoch seed crc 与实际容量；按原 SLEEP ON/正常Home、USB拔除并等待一次自然深睡，普通USB重连后 `BAT TF PROBE`，再 `BAT TF TEST CHECK <epoch> <seed> <crc>`，核验真实深睡 wake reason。另做正常 RESTART（非下载模式）后重新 PROBE 和 CHECK，核验 reset reason 与逐字节/CRC复验。CHECK 只打开指定测试文件 O_RDONLY、无目录扫描，但挂载为普通非格式化 FAT，仍属于已授权测试范围。不能将只读 probe 宣称为已验证写入。
4. 所有真实测试通过后才可在趋势构建给 `-DWATCHY_BAT_TF_VERIFIED=1 -DWATCHY_BAT_TF_BYTES=<精确探测字节> -DWATCHY_BAT_TREND_VERIFIED=1 -DWATCHY_BAT_TREND_PROOF_EPOCH=<实际测试> -DWATCHY_BAT_TREND_PROOF_SEED=<实际测试> -DWATCHY_BAT_TREND_PROOF_CRC=<实际测试>`；保留 `TF_TEST_ALLOWED=1` 用于重开验证。不得用测试模拟值替代硬件证据。每次趋势启动前要求再次 PROBE + CHECK 与本地编译的真实证明匹配；容量相同不是卡身份认证，测试期间不换卡。现板无FFat，FILE gate必须0。

### C. 有监督的趋势操作（另行明确授权，首轮 10–15 分钟）

使用原已验证的正常充电方式结束充电，确认常温、设备无异常、有人在场；不要强制充至4.45V，不需要/也不能凭猜测设分压或截止阈值。校准和充电极性未知仍可保留 ADC 观测，但不允许无人实验、更不能到耗尽。上述真实TF写证明全部通过、GPIO无冲突、SLEEP ON，关闭 Wi-Fi/BLE/PPG/计步/天气/维护等负载，清空RTC旧日志前先导出（`BAT LOG CLEAR` 由操作者明确执行）。原TF测试文件永久保留。然后：
1. `BAT TF PROBE`，`BAT TF TEST CHECK <epoch> <seed> <crc>`（与编译证明匹配）。`BAT TREND SUPERVISE` 明确监督确认，60秒一次性授权。
2. `BAT TREND ARM` 默认5分钟间隔；或 `BAT TREND ARM 1/5/10/15`。新建 `TRD<UTC epoch>.BIN`，128KiB预分配并存 Begin，成功才 ARMED，立即物理拔掉所有充电线。现有 USB 断开20秒稳定守卫，2分钟内首采，实测从ARM时间开始最多900秒（跨可信深睡每次保守加60s+独立 awake monotonic；壁钟跳变/停滞拒绝），深睡正常按原分钟唤醒。首轮推荐1或5分钟，10/15分钟在短窗口内可能仅1–2点，**不能延长到额外采样**。由900s与间隔计算样本最大数16/4/2/2，日志固定容量128KiB且严格执行逻辑上限，不覆盖。9次raw与9次mV独立批次，不声称成对时刻。
3. 正常Home、普通深睡，无人为加速负载、无线/马达/健康采样；任何实体键、USB重连、主动 `BAT TREND STOP`、负载/时钟异常、超时、实际存储失败/充电已知停止，End 持久化可用才写明原因。发生不良现象人工中止并正常接电。普通/异常复位不再启动会话；若文件没有 End，明确显示不完整，不能猜终止原因。`BAT TREND STATUS` 查看状态，`BAT TREND EXPORT <epoch>` 输出 CSV（BATTREND_BEGIN/END）和 End 摘要，仅指定文件，不扫描。短试结束正常睡眠，不再自动重复；只有新人工明确授权才能新建独立实验。
4. worker样本/End期限2.5秒，异常不强行close/kill后台、不自动重试，使用无周期深睡兜底；若 SDK 卡住双核/IRQ/睡眠 API 本身，主任务期限无法保证硬件实时停机，仍需独立真实安全证据。该限制对完整模式仍是绝对锁定。趋势的安全性来自短时有人监督，不能依赖软件模仿电池保护。原全放电的 WATCHY_BAT_FULL_VERIFIED 与 PLATFORM_VERIFIED 均为0。

## 文件格式与离线分析

`TRD...BIN` 2048×64B，原日志 magic/sequence/kind/len/CRC32/反码/最后独立commit，预分配未写slot为0xff。Begin 6个 little-endian uint32：epoch, interval_min, duration_s=900, sample_capacity, nonce1, nonce2。Row 40B：epoch u32, elapsed u32, sample sequence u16, raw min/median/max u16×3, mV min/median/max u16×3, flags u8 (1 mv-valid/2 raw-valid/4 rail-suspect/8 charge-known/16 charging/32 USB-blocked/64 calibrated), GPIO46 signed i8, cell_mv u16（0=未知）, awake_s/deep_window_s u32×2, owner_mask u16, USB u8, quality u8（0 in-range/1 high rail/2 low rail/3 raw invalid/4 mV overrange/5 charge unstable/6 mV underrange/7 spread/8 invalid）, reserved2。End epoch/reason u32×2。每次重开验证完整 Begin 随机nonce、预期slot序号；坏尾不复用。

电脑只读：`python tools/battrend_analyze.py TRD<epoch>.BIN --csv output.csv`（CSV用独占创建，新文件；不修改输入）。报告CRC有效前缀、结束/坏尾、饱和点数、相邻饱和样本间观察时间跨度（不是连续饱和证明）、首次饱和后脱离时间、有效比例、仅可测样本端点ADC mV/h和真实校准电芯mV/h（没有实测校准即unknown）。饱和期间不拟合真实电芯、不虚构SOC或mAh；深睡时间是现有ledger窗口，不是精确实际电流。无网络上传。

## 回归

云端严格主机测试：旧 CRC、TF底层读写故障、完整模式保护与时限；新增 `test_battery_trend.cpp` 原始探测/字节CRC/4095+3134保留/脱离饱和/跨深睡时限；`test_battery_tf_auth.cpp` 单独授权门槛；`test_battrend_analyze.py` 损坏恢复、饱和分析。构建用 `g++ -std=c++17 -Wall -Wextra -Werror -I Zhiyu`；TF模拟附 `-I tests/tf_stubs`，旧TF故障注入另加 `-Wl,--wrap=read,--wrap=write,--wrap=fsync`。新 staging composition fixture 检查前置声明及实际 overlay 注入。真实 Arduino target 编译须由本地冻结工具链完成，未操作设备/TF、未刷机；不能将主机通过当现场证据。六组旧本地回归原样保留，建议本地完整重跑。新profile禁用旧legacy持久化自动同步（保留RTC旧记录供用户明确导出/清除，不自动写入旧文件）；旧 PR12 其他 profile 中 legacy ARM 的同步预分配/短日志同步路径仍有底层I/O卡死待实证限制；本趋势profile的新TF验证/Begin/Row/End使用独立worker及监督期限，但不能用软件期限证明物理硬件安全，也不能将TF写证明当作完整放电平台证明。


### 独立验收反馈修复

Begin 建档任务有独立代次取消锁：无论仍pending或已成功但主循环尚未消费，STOP/任意键先保留首次原因与时间；成功仅异步尝试写取消End，绝不打印ARMED或采样，失败/超时只保留可能有效的前缀且不自动重启。首次采样前也独立记录已观察USB离线状态（纳入RTC校验）；只有本次本地USB ARM后观察离线才置位，可信深睡需保留该状态，唤醒时暂未枚举不重新授予授权，已离线后任何正向host连接观察保守终止。底层瞬态未被主循环观察的连接无法保证检测。Row在途重连先锁存停止，完成后仅写End，不采新样本。原首点120秒/总900秒不变。

PROBE/TEST要求实际Home、sleep.enabled与健康帧；PROBE/CHECK成功需同一不中断USB会话，ARM消耗本次证明，断连/新probe/unmount/重新测试即失效。负载、时钟及总期限分别记录原因。TF测试、趋势读写/导出显式检查POSIX close，库的卸载API本身无可核验返回值；旧legacy EXPORT在趋势profile走独立只读文件句柄+12s worker，其他旧profile采用O_RDONLY但同步I/O阻塞仍待实证。USB及离线输出拒绝间隔小于配置值的CRC正确记录，标注异常有效前缀，不能称正常closed。

`python tests/test_trend_entry.py` 用真实生成的 trendStop、trendService、STOP/键入口编译host mock，注入pending、完成未消费、失败、超时、首点前重连、Row在途重连、可信deep恢复等场景；无设备或TF操作。
