# Watchy-S3 专用电池电压记录固件（独立实验，未真机校准）

基于 c5f20267aa13ba342486d1796a0d904cb510f9fc。只在构建时显式加入 --battery-log 才生成日志全局、命令和调用；日用固件不加此参数，普通电量算法、分区、NVS、RTC睡眠控制、充电电路均不变。不启用 PSRAM，不擦除整片，不操作未知 GPIO。首轮推荐不添加可选无线/健康编译参数，使用专用低载测试版；全功能诊断版仅用于核对组合守卫。

## 明确限制

目前 GPIO9 的九次 3134mV 可能是 ADC 量程饱和，原商家倍率 (360+100)/360 未经本板实测，GPIO46 原始充电状态极性未知。PL502025 铭牌 3.87V、300mAh、4.45V 是额定资料，4.45V 是上限而非本机已证实的充电终止电压。不要套用4.2V电池SOC曲线、不要把3134mV当成真实满电、不要向ADC施加外部高电压或修改充电IC/低压保护。

[Arduino ESP32 ADC官方API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html) 说明 S3 11dB 约0–3100mV；[ESP-IDF S3 ADC校准](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/adc/adc_calibration.html) 说明片上校准并不等于校准板外分压；[Espressif ADC Range Extension Solution](https://docs.espressif.com/projects/esp-iot-solution/en/latest/others/adc_range.html) 可扩展至3.3V，但假设1.278分压时4.45V对应约3.48V，还是无法覆盖，因此本轮不实施扩展、寄存器调整或衰减更改。Bangle.js [Setting README](https://github.com/espruino/BangleApps/blob/master/apps/setting/README.md) 有充满后做满电参考读数的用户入口，[Recorder](https://banglejs.com/apps/?id=recorder&readme=) 可选间隔记录电池；这是设计参考，不照搬其电芯、三小时充电或放至关机的策略。

当前无可信TF驱动/安全写入验证。日志为约1572B RTC RAM，最多48行、校验并匹配真实深睡序号；正常验证深睡保留，可信暖复位停止实验但保留，异常复位/断电/刷机可能丢失。**不能等电池耗尽关机才导出。** USB 数据主机退出20秒守卫不是物理拔线检测；墙充/未枚举电缆不能识别。用户须物理拔掉所有充电线。不能无人监督越过正常低电压保护、故意加热、禁止充电保护或强制深度放电。

## 准备及建议操作（本地Codex协助）
1. 保留已验收日用app和工厂备份，按原 app-only 0x10000/0x300000流程编译专用版，核实分区、哈希、无PSRAM和NVS保护；不要整片擦除。不启用Wi-Fi/蓝牙/健康/计步，健康表盘无故障，屏幕刷新ACK正常。原编译和flags见README，只加 --battery-log。
2. 按正常使用规则充电到本机正常认为结束的状态，非强制充到4.45V。记录实际充电结束的外部证据和温度环境；接USB数据线，必要时正常唤醒，按现有 T<10-digit UTC> 校时、HOME、SLEEP ON、BAT ON；等待表盘ACK。如编译了全部功能，设置关闭Wi-Fi/BLE、STEP BG OFF、HEALTH BG OFF、无天气任务/维护hold。用 STATUS、BAT RAW、BAT CAL INFO 先检查原始码/校准mV/充电原始GPIO状态。USB上的读数仅诊断，不能作为放电曲线。
3. 首轮推荐 BAT LOG ARM 1，收到 ARMED 后物理拔掉所有线、保持常温和普通表盘，不按键、不佩戴活动，等20秒USB守卫开并在普通健康Home空闲采集首批。先做约10–15分钟，按时重新连接导出，不需要耗尽。若电池无法可靠确认充足，不开始；温升、异常、低电量、任何不安即停止。若只能读取3134mV/4095码，不能据此拟合上段电压。
4. 若第一轮安全、需要较大稳定负载对照，可选择 BAT LOG ARM AWAKE 1（或5）。它仅在明确的短实验期间保持现有CPU正常awake-loop、无线/传感器关闭、仍正常每分钟表盘；无额外刷新、忙循环、心率LED、马达或强制任务，不宣称具体电流或恒定功率。最迟15分钟（UTC及millis双限）解除deep veto，恢复原SLEEP ON。需要人工全程在场并先从短时观察开始。不建议使用没有可信低压测量的更长或高耗能实验。
5. 结束时任何实体键会立即解除纪录和awake veto，正常按键继续工作；重新接USB主机也会终止运行，USB期间无放电样本。若USB未被识别，按正常唤醒流程；不要通过下载模式/复位强行取日志。串口 BAT LOG STOP、BAT LOG STATUS、BAT LOG EXPORT；复制 BATLOG_CSV_BEGIN 至 BATLOG_CSV_END 完整输出（或保存中间纯CSV）；先保存在电脑本地确认完整，再 BAT LOG CLEAR。没有导出/清除便无法覆盖旧记录。若自然睡眠版尚未开始，15分钟等待超时终止。自然低载最长120分钟或48样本先到即止；1分钟模式最多约47分钟有效跨度。较低频5/15min只能延长样本间隔，不延长2小时安全界限。不要混合不同负载会话作为单条放电曲线。
6. 若需测真实分压/电量曲线，由合格人员使用厂商确认的安全端子、正常放电的不同稳定阶段取得三个独立端电压与对应ADC中值：低/高两点拟合，第三中间点验证，避免加载和充电状态混杂。不得自行拆密封电芯、探测未经确认焊盘、增加外部电压、强制过放。必须先验证GPIO46充电极性、满电与低压的真实测点以及正常电源保护，才可评价完整可用放电容量。

## 命令与记录内容
- BAT LOG ARM 1 / 5 / 15：自然、正常分钟表盘和已有深睡唤醒；不额外唤醒，不改变正常睡眠偏好。每次九个校准GPIO9 mV及九个独立12位原始码，保守量程150–3000mV/跨度<=80mV，诊断原始码0–4095。两批不是同步配对。GPIO46输入不加pull，不驱动。
- BAT LOG ARM AWAKE 1 / 5：在有监督的最多15分钟窗口阻止现有深睡门槛；按键、USB、无线/传感器/维护/时间异常、故障、BAT OFF、达到容量/时限、明确已知充电或已经校准且已证实低压都会结束。没有可信低压标定不猜测停止电压；人工安全观察是必要的，实验超时仅停止记录/解除awake，不代表电芯断电。
- BAT LOG STATUS / STOP / EXPORT / CLEAR：本地USB，状态、终止原因、CSV一次输出；不把实际日志传给GitHub/网络。普通固件无这些入口。
- CSV带epoch、两批min/median/max、有效性及rail疑点、GPIO46原始值(-1表示不稳定)、充电已知/充电标志、USB blocked（合法放电记录永远0，仅指host守卫）、已校准才有端电压、现有ledger累计awake/deep窗口秒、owner mask、负载profile、interval_min。Ledger的deep窗口包含进入/启动开销且不测实际电流；计时可在异常复位后重置。正常BAT OBS和用户电量显示规则没有被日志改变。

## 电脑离线分析
使用 Python3 标准库，无网络：
    python tools/batlog_analyze.py experiment.csv
独立安全测量三个ADC/端电压点（下式仅为参数格式，绝不能用假设值当测量）：
    python tools/batlog_analyze.py experiment.csv --cal-points ADC_LOW CELL_LOW ADC_HIGH CELL_HIGH ADC_CHECK CELL_CHECK --charge-level -1
其输出只是候选线性拟合、第三点残差<=50mV门槛、可用范围及UI候选判断；不写固件，不自动应用。原 BAT CAL INFO/CHECK 仍可做相同独立核验。所有高位剪裁/原始轨迹饱和不可外推；不要由电压随时间线性拟合伪造SOC。分析器识别平坦饱和、坏值、充电、异常负载和有效段缺失，输出最长有效段实际时间坐标（不是SOC）。可选 --current-csv current.csv 仅接受外部真实电池放电电流 epoch,battery_ma（非USB功率计），1分钟或更密的覆盖，积分仅为有效部分通过电荷mAh，不是全容量或剩余SOC。准确电量百分比最终仍需独立容量/库仑参考及可信电压数据。

## 验证边界
本轮实际无板接入，无物理测试、无烧录、无真实电流/温度/充电状态/安全低压或容量证明。仅在完成真实app编译、真机串口/时间/睡眠安全、10–15分钟导出与原有控制回归后，才继续下一阶段；任何异常保留/恢复原app。无TF持久化，因此不是能够安全自动记录到断电的全放电程序。
