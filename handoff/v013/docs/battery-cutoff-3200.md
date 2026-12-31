# 3.2 V 电芯端软件停止候选（锁定测试版）

用户选定 **3.20 V（3200 mV）作为候选软件停止阈值**。这是待验收的实验停止策略，不是实际电芯BMS切断电压、充电截止电压或商家确认的低压保护，也不是原三格电池图标的3200mV显示阈值。商家称电路未改、仅更换电池；原设计分压/TP4054信息只能辅助核对，不能代替实机分压、充电极性、校准覆盖与保护余量测量。不得从4095/3134mV饱和读数推算电芯电压或SOC。

## 准备编译（不刷机）

沿用原 Arduino CLI 1.3.1 / core 3.3.5、冻结资源、16MB DIO HWCDC 无PSRAM、原app0 0x10000/0x300000、原构建flags/link guards。

```
python stage_v013.py --base <frozen-base> --mite <frozen-mite> --gfx <frozen-gfx> --work <new-path> --battery-log --battery-persist --battery-full --battery-cutoff-3200
```

新参数只在完整测试profile允许，实际生成 `-DWATCHY_BAT_FULL_CUTOFF_PRESET_3200=1`，将完整测试的停止参数定义为3200mV；手动指定不同 `WATCHY_BAT_FULL_STOP_MV` 编译失败。它不改日用固件、短时趋势模式或图标算法，不改分区/NVS/bootloader/OTA/任何供电硬件。`BAT FULL STATUS` 显示候选阈值、start、两门槛、校准覆盖、存储配置（不是实际卡已证实）与参数就绪状态。

所有原锁定条件不变：`WATCHY_BAT_FULL_VERIFIED=0`、`WATCHY_BAT_FULL_PLATFORM_VERIFIED=0`、存储验证gate=0，未提供真实校准点/充电极性/start，不添加任何猜测参数。锁定版 `BAT FULL ARM VERIFIED` 应明确拒绝，不能建立日志或自动运行。当前完整放电没有真实保护证据，不解除gate。

## 真实验收前置条件（目前缺失）

- 必须通过独立、可靠的三点校准并可用ADC量程覆盖实际开始电压及3.20V候选停止点；确认真实电芯端读数、充电极性、正常充电结束，且3.20V在本板经实测的保护截止之前并留足余量。若3.20V余量不足，必须选择更高软件停止点，绝不能绕过硬件保护或尝试耗至断路。用户当前无量具，不自动视为通过。
- TF实际探测、独立新测试文件写读/CRC/深睡/正常重启证明、文件系统故障、真实看门狗与板级保护及深睡/唤醒故障验收仍是独立门槛。不得仅以编译通过/模拟通过/商家口述作为物理证明。
- 在可信的有效校准电芯端样本、非充电、无USB和无饱和条件下，完整模式后续样本 **<=3200mV** 才触发正常候选截止→原停机锁→异步有界终止日志→面板ACK→无周期深睡。首点未达真实start、读数/极性无效、饱和或USB/存储等异常仍按故障停止，不以虚假数值宣称正常截止，原故障睡眠兜底保留。软件仍非硬件断电保证，底层跨核阻塞/深睡API故障需要实物证明。
- 若缺少上述证据，只考虑独立的有人监督 `--battery-log --battery-persist --battery-trend` 10–15分钟短试（须先完成TF写证明并获得实际操作授权）。短试不读取/应用本候选截止值、不运行至电池用尽。参考 [TF和ADC趋势](battery-trend.md)。

## 主机回归

```
g++ -std=c++17 -Wall -Wextra -Werror -I Zhiyu tests/test_battery_full.cpp -o test-full
./test-full
g++ -std=c++17 -Wall -Wextra -Werror -I Zhiyu -DWATCHY_BAT_FULL_CUTOFF_PRESET_3200=1 tests/test_battery_cutoff3200.cpp -o test-3200
./test-3200
```

后者覆盖默认仍锁、合成3201/3200/3199mV边界、首次低点故障、未校准/饱和/充电/未知极性故障。合成数值仅主机测试，不是实机参数。额外测试 preset + `STOP_MV=3100` 必须编译失败，preset未加full必须拒绝。Arduino实际目标编译由本地冻结工具链执行；未经明确实际操作授权不刷机、不写TF、不进行实际放电。
