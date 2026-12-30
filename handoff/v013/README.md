# Watchy-S3 v0.13 — Dot → 真机验收

**默认整合版**　无参数（或 `--face integrated`）包含原版及可选 D 版圆体表盘，冷启动使用原表盘、灰阶及局刷关闭。明确指定 `--face stock` 构建旧基线对照，`--face d` 构建历史 PR #1 四灰阶实验版。详见本文下方显示设置说明及 [D 版历史验收和回退](docs/face-d.md)。

基于真机 v0.12 报告 f07b2a4abf25d40fde7e9b1ec0b16ed228247ac6（A/B 通过、C1 残影失败、C2 未做）。本目录是可复现的增量源码及测试，不是完整发行固件。保留 v0.11/v0.12 恢复镜像、工厂备份、旧分区表。禁止擦除整片、改分区、启用 PSRAM、写 NVS 或探测未确认电源 GPIO。
 
- 时间：通过 CRC 校验 RTC_NOINIT 和 SDK 实际连续时钟，在软件/看门狗复位及有效深睡唤醒时恢复；全失电不能凭空授时。USB 主机工具仅在时间失效且操作者明确指定可信 PC 时钟时自动校时。
- 休眠：把用户明确偏好与实际生效门槛分开，保留暖复位及深睡偏好，USB、故障、时间无效等条件仍阻止深睡。冷启动未知偏好默认不休眠，可由用户明确允许主机恢复。
- D67：默认全刷；实验性 C1 双 RAM 同步/限定局刷窗口/定期全刷。C2 强制关闭，深睡唤醒必全刷。提供 PATTERN 和逐帧 trace，玻璃残影必须人工观察。
- 设置页增加“电脑连接”，显示 USB、时间来源、深睡偏好和唤醒原因；支持 60s 维护、明确开启/关闭深睡。串口 RESTART 在健康静止帧时才执行软件复位。物理 MENU+BACK 长按退出自动深睡。
 
## 重建
1. 使用之前已经 SHA256 验证的 v0.11 完整包（08241ef49f601ea4cc0a2391d6d15619fbad943cd60c886402e15d971401a372），解压到 watchy-firmware。
2. 保持 MiteOS c133347aef9448abefb2ef005d660e6592de02c3 和 Adafruit GFX d4720987895bc49bdb38beb9d3e288de8bd59078，不变更字体或其它依赖。用现有本地工具链/短 ASCII 路径运行：
```
python stage_v013.py --base <watchy-firmware> --mite <MiteOS> --gfx <Adafruit-GFX> --work <new-empty-path>
```
脚本输出 TARGET、FLAGS；复用 Arduino CLI 1.3.1 / esp32 3.3.5。FQBN: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio`，build property `compiler.cpp.extra_flags=<include_flags.txt>` 和 `compiler.c.elf.extra_flags=-Wl,--wrap=nvs_flash_init`。由于编译路径/SDK环境会影响字节，Windows 重新编译不要求与 Linux app hash 相同；必须比较本地待写 app 和烧录回读。只允许 app0 0x10000、cap 0x300000，启动后核实实际 app/flash/PSRAM。保留工厂备份和旧 app-only 方案。
 
参见 docs/ACCEPTANCE.md、docs/sleep-v013.md、docs/d67-v013.md、docs/usb-sync.md 和 evidence。云端已编译、主机模拟通过；不是物理验收。


## 可选圆体表盘及显示设置（PR #1 整合）
默认构建包括原版与圆体表盘，冷启动仍默认原版、灰阶关闭、局刷关闭。通过菜单 → 设置 → 显示，按右上切换原版/圆体，左下切换灰阶，右下切换局刷，左上返回。电脑连接原有功能在设置 → 电脑连接中保留。
- 圆体表盘可仅以黑白显示，其时间/日期/符号为 PR #1 的字体覆盖，其他原有界面不变。
- 灰阶与局刷均为未通过真机验收的实验选项；原版时灰阶暂停，灰阶有效时局刷暂停；恢复黑白后可按原 C1 流程选择局刷。禁止 C2 跨深睡局刷及四灰阶局刷，任何模式转换强制全刷。
- 显示偏好在有校验的 RTC 保留区保存，可跨深睡及支持的暖复位；完全掉电或不安全复位恢复默认。不写工厂 NVS，不修改分区。
- USB 命令 FACE STOCK / FACE D / GRAY ON / GRAY OFF / GRAY TEST / PARTIAL ON / PARTIAL OFF 保留测试入口，GRAY TEST 退出后不改变用户选择。原有 STATUS、校时及深睡控制仍有效。
- 旧版对照构建可选 `--face stock`；旧 PR #1 独立实验构建可选 `--face d`（默认灰阶，非日常推荐）。详见 [D版历史实验记录](docs/face-d.md)。
- 主机测试 `bash tests/test_face_d.sh <base> <integrated-stage>`；原版相同像素回归 `bash tests/test_stock_default.sh <base> <stock-stage> <integrated-stage>`。编译及真机验收说明以当前证据为准，旧证据不可当作本次真机结果。
