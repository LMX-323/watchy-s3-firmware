# 持久化放电候选（默认锁定）

`--battery-log` 保留 PR12 原短时自然与有人监督的15分钟清醒模式。`--battery-persist` 另加已验证既有 FAT 文件记录；`--battery-full` 另加受严格门槛保护的自然负载完整可用放电方案。没有现场确证时两者不能开启。日用构建没有这些入口。禁止改变分区、格式化、清除旧文件或尝试电池保护断路点；不等到电芯耗尽。

## 本地证据门槛

- 实际完整只读分区表、运行 app0 0x10000/0x300000、工厂和用户数据备份，实际 FAT 类型、标签、起始地址和大小。确定该已存在且可安全写入的 FAT 文件系统归属及足够剩余空间；仅使用新建日志文件，不格式化、不删除、不能证明就关闭。不能以 FQBN 默认参数推断实机分区，也不能拿未分配区域/厂商数据、NVS/OTA/APP 裸写。当前硬件实际原厂表不存在FFat，内部FFat门槛必锁；不能借用SPIFFS、coredump或尾部地址。优先使用用户明确提供的可专用、已备份空TF卡。商家示例SDMMC 1-bit CLK/CMD/D0=4/3/5，GPIO3启动绑带需核实；不主动驱动GPIO40或任何电源脚（如果因此无法挂载就停止）。TF后端 `SD_MMC.begin("/batlog",true,false)` 禁止格式化，只有现场确认引脚、插卡/拔卡、挂载、实际精确 cardSize()，以及完整掉电读回后编译 `-DWATCHY_BAT_TF_VERIFIED=1 -DWATCHY_BAT_TF_BYTES=<actual exact cardSize>`（不要同时开启FFat），否则默认锁定。TF卡容量校验不是卡身份认证，测试期间不得换卡。
- 文件写入候选需验证 `FFat.begin(false,...)` 不格式化，以及 O_EXCL、fsync、读回、断电/重启后读完有效前缀。先由用户知情允许创建128 KiB 文件；实际无证据时 `WATCHY_BAT_FILE_VERIFIED=0` 保持默认。
- 完整放电需实际电芯的正常充电终点、三点独立校准及已核实正常低压关机点和足够安全余量（软件截止应早于低压保护断开），以及确认GPIO46极性。不能使用模拟测试的数值。低/高两个校准点必须覆盖真实开始/截止端电压，ADC不饱和，第三点验证；使用实际测量数据编译。仅普通分钟表盘、无线/传感器关闭，无外部电源，首个点须证明已达到验证的开始电压，任何充电、饱和、不稳定、时钟/负载/USB异常、文件写入失败、容量上限或用户停止均终止而不宣称完整放电。

## 构建（原CLI、core、flags、分区、app-only约束不变）

使用原固定依赖、`stage_v013.py --battery-log --battery-persist --battery-full`。其 flags 额外追加如下项目（尖括号均为**本地已验证值**，不是可复制的默认数值；将 label 按构建工具正确转义为C字符串）：
```
-DWATCHY_BAT_FILE_VERIFIED=1 -DWATCHY_BAT_FILE_LABEL=\"<actual FAT label>\" -DWATCHY_BAT_FILE_ADDRESS=<verified> -DWATCHY_BAT_FILE_SIZE=<verified>
-DWATCHY_BAT_ADC_LOW_MV=<measured> -DWATCHY_BAT_CELL_LOW_MV=<measured> -DWATCHY_BAT_ADC_HIGH_MV=<measured> -DWATCHY_BAT_CELL_HIGH_MV=<measured> -DWATCHY_BAT_CHARGE_ACTIVE=<verified 0 or 1>
-DWATCHY_BAT_FULL_VERIFIED=1 -DWATCHY_BAT_FULL_PLATFORM_VERIFIED=1 -DWATCHY_BAT_FULL_START_MV=<verified> -DWATCHY_BAT_FULL_STOP_MV=<safe verified cutoff>
```
`WATCHY_BAT_FULL_PLATFORM_VERIFIED` 是额外独立门槛：须有真实硬件看门狗/板级低压保护、SD/EPD双核阻塞、无周期清醒源和深睡失败的真实故障验收。软件的2.5/10秒期限只能保证主循环获得CPU时执行，不能证明底层I/O、IRQ或ESP睡眠API在所有物理故障下有界；清唤醒源失败可能反复安全重启，仍需独立硬件保护。因此未实证前此门槛必须为0，无实测证明时也不加任何其他 VERIFIED=1。先在本地编译锁定版和普通基线，不刷机。之后现场明确同意方可 app-only 写入。用原 `BAT CAL CHECK` 检查第三点，独立核实 CHARGE 状态和端电压。

## 操作

`BAT LOG PERSIST STATUS` 检查已配置存储门槛（TF实际插卡、容量、挂载及文件新建仍在ARM时核实），`BAT LOG PERSIST ARM 1/5/15` 使用短时自然模式，仍有 2h/48 行安全限制。在USB下新建 `BAT<UTC epoch>.BIN` 文件，128 KiB预分配、无空闲空间或文件名已存在失败即停止，旧文件不覆盖。拔除所有充电线。短时模式结束后导出原RTC CSV，同时文件可在重启后 `BAT LOG PERSIST EXPORT <epoch>` 导出有效 64B 槽的十六进制行。`BAT LOG CLEAR` 只清RTC，不清除文件。禁止使用恢复/格式化自动处理损坏文件。

完整模式仅解锁后 `BAT FULL ARM VERIFIED`（先导出并 `BAT LOG CLEAR` 旧RTC短日志；操作员已经核验正常充电结束、实际校准、截止和环境安全）；五分钟采样，正常分钟表盘/正常 deep sleep，无强制清醒、马达、BMA/PPG、Wi-Fi或外部负载。持久化每点定长记录，最多2046样本，预留结束槽（另有7天总上限；首点900秒、后续漏采420秒硬逻辑上限，容量耗尽属于异常停止）。日志有 Begin/Row/End，完整断电后可导出有效前缀，不能据此测瞬时电流、mAh或SOC。真实完整可用放电只到安全软件截止点，不到电池保护断路。完成时必须先写有效持久化 End，随后全刷显示「放电测试结束，手表已关机」，检查面板ACK及BUSY结束，再移除所有周期唤醒源，仅保留既有经验证RTC按键唤醒并进入非周期深睡；并非物理断开电池。低压、数据故障、人工取消、时间异常均先锁停机状态，再异步保存最终记录。写卡2.5秒未返回、显示/ACK/BUSY累计10秒未完成或面板故障时不强行关闭后台任务，不等待其文件系统锁，直接尝试无周期深睡，可能丢最后一条甚至损伤 FAT；尽量保留已提交前缀。成功文字只在持久化 End 核验与清醒源预检成功后请求。正常仅保留原 RTC 按键；若按住键/USB或休眠被拒绝，清除全部唤醒源并调用非周期深睡；若清除失败，保留 RTC 故障锁后重启，不回常规分钟表盘。实际恢复用原 RTC 按键或经实证物理复位，不将 USB 接入当唤醒保证。`BAT FULL STOP` 可终止但不能取消安全休眠锁。

## 格式及故障测试

64字节小端槽：magic、序号、类型和长度、40B载荷、CRC32、反码及独立末尾提交标记。每次写入先body/fsync，再commit/fsync，再读回；不复用坏槽，断电后有效前缀仍可读。底层 FAT 元数据/掉电原子性必须实机验证，不能由 CRC 宣称硬件掉电零损失。Row载荷为PR12 `batlog::Row` 原生ESP32-S3小端布局；Begin持有 epoch/间隔及64位随机会话nonce（full 另有start/stop mV），重新挂载时验证完整Begin和预期序号/短日志既有行前缀，卡容量不用于身份认证，End持有epoch/reason。字体位图由 Noto Sans CJK SC 生成，SIL OFL见 `font-license-noto.txt`。

主机 `g++ -std=c++17 -Wall -Wextra -Werror -I Zhiyu tests/test_battery_persist.cpp` 与 `tests/test_battery_full.cpp` 分别运行，校验CRC、断电中断及安全状态门槛。Python overlay锚点组合已核实。目标编译与实机均待本地工具链完成；不要把主机模型通过当实机验证。


新增回归：`g++ -std=c++17 -Wall -Wextra -Werror -I Zhiyu -I tests/tf_stubs tests/test_battery_tf.cpp -Wl,--wrap=write,--wrap=read,--wrap=fsync`，模拟缓存卡信息恒定时底层读写错误、短写、同步失败、预分配失败与有效前缀。完整模式单元测试覆盖独立 awake monotonic、跨可信深睡序号和保守 wake 预算、漏采/总期限、终止 I/O/BUSY/ACK 决策。



### 明确选择3.20V候选停止参数

另见 [3.2V候选保护方案（锁定版）](battery-cutoff-3200.md)。该preset既不确认硬件保护也不解除完整测试门槛。
