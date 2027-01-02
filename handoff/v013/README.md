# Watchy-S3 v0.13 — Dot → 真机验收

**默认整合版**　无参数（或 `--face integrated`）包含原版及可选 D 版圆体表盘，冷启动使用原表盘、灰阶及局刷关闭。明确指定 `--face stock` 构建旧基线对照，`--face d` 构建历史 PR #1 四灰阶实验版。详见本文下方显示设置说明及 [D 版历史验收和回退](docs/face-d.md)。

基于真机 v0.12 报告 f07b2a4abf25d40fde7e9b1ec0b16ed228247ac6（A/B 通过、C1 残影失败、C2 未做）。本目录是可复现的增量源码及测试，不是完整发行固件。保留 v0.11/v0.12 恢复镜像、工厂备份、旧分区表。禁止擦除整片、改分区、启用 PSRAM、写 NVS 或探测未确认电源 GPIO。
 
- 时间：通过 CRC 校验 RTC_NOINIT 和 SDK 实际连续时钟，在软件/看门狗复位及有效深睡唤醒时恢复；全失电不能凭空授时。USB 主机工具仅在时间失效且操作者明确指定可信 PC 时钟时自动校时。
- 休眠：把用户明确偏好与实际生效门槛分开，保留暖复位及深睡偏好，USB、故障、时间无效等条件仍阻止深睡。冷启动未知偏好默认不休眠，可由用户明确允许主机恢复。
- D67：默认全刷；实验性 C1 双 RAM 同步；应用同一页面及设置同族子页间使用局刷，跨应用/表盘页面切换时完整刷新一次；表盘及测试图保留原窗口、计数与时间门槛。C2 强制关闭，深睡唤醒必全刷。提供 PATTERN 和逐帧 trace，玻璃残影必须人工观察。
- 设置页增加“电脑连接”，显示 USB、时间来源、深睡偏好和唤醒原因；支持 60s 维护、明确开启/关闭深睡。串口 RESTART 在健康静止帧时才执行软件复位。物理 MENU+BACK 长按退出自动深睡。
 
## 重建
1. 使用之前已经 SHA256 验证的 v0.11 完整包（08241ef49f601ea4cc0a2391d6d15619fbad943cd60c886402e15d971401a372），解压到 watchy-firmware。
2. 保持 MiteOS c133347aef9448abefb2ef005d660e6592de02c3 和 Adafruit GFX d4720987895bc49bdb38beb9d3e288de8bd59078，不变更字体或其它依赖。用现有本地工具链/短 ASCII 路径运行：
```
python stage_v013.py --base <watchy-firmware> --mite <MiteOS> --gfx <Adafruit-GFX> --work <new-empty-path>
```
脚本输出 TARGET、FLAGS；复用 Arduino CLI 1.3.1 / esp32 3.3.5。FQBN: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio`，build property `compiler.cpp.extra_flags=<include_flags.txt>`、`compiler.c.extra_flags=<include_flags.txt>` 和 `compiler.c.elf.extra_flags=<link_flags.txt>`（无 Wi-Fi 是既有 NVS init wrapper；有 Wi-Fi 时等于必须原样使用的 `wifi_link_flags.txt`，包含全部8个链接保护项）。由于编译路径/SDK环境会影响字节，Windows 重新编译不要求与 Linux app hash 相同；必须比较本地待写 app 和烧录回读。只允许 app0 0x10000、cap 0x300000，启动后核实实际 app/flash/PSRAM。保留工厂备份和旧 app-only 方案。
 
参见 docs/ACCEPTANCE.md、docs/sleep-v013.md、docs/d67-v013.md、docs/usb-sync.md 和 evidence。云端已编译、主机模拟通过；不是物理验收。


## 可选圆体表盘及显示设置（PR #1 整合）
默认构建包括原版与圆体表盘，冷启动仍默认原版、灰阶关闭、局刷关闭。通过菜单 → 设置，以右上/右下移动反白选中行、左下选择、左上返回。显示子页可分别切换表盘、灰阶、局刷；电脑连接原有功能保留在同一列表交互中。详见 [设置列表操作](docs/settings-list.md)。
- 圆体表盘可仅以黑白显示，其时间/日期/符号为 PR #1 的字体覆盖，其他原有界面不变。
- 灰阶与局刷均为未通过真机验收的实验选项；原版时灰阶暂停，灰阶有效时局刷暂停；恢复黑白后可按原 C1 流程选择局刷。禁止 C2 跨深睡局刷及四灰阶局刷，任何模式转换强制全刷。详见 [按页面刷新策略](docs/refresh-policy.md)。
- 显示偏好在有校验的 RTC 保留区保存，可跨深睡及支持的暖复位；完全掉电或不安全复位恢复默认。不写工厂 NVS，不修改分区。
- USB 命令 FACE STOCK / FACE D / GRAY ON / GRAY OFF / GRAY TEST / PARTIAL ON / PARTIAL OFF 保留测试入口，GRAY TEST 退出后不改变用户选择。原有 STATUS、校时及深睡控制仍有效。
- 旧版对照构建可选 `--face stock`；旧 PR #1 独立实验构建可选 `--face d`（默认灰阶，非日常推荐）。详见 [D版历史实验记录](docs/face-d.md)。
- 主机测试 `bash tests/test_face_d.sh <base> <integrated-stage>`；原版相同像素回归 `bash tests/test_stock_default.sh <base> <stock-stage> <integrated-stage>`。编译及真机验收说明以当前证据为准，旧证据不可当作本次真机结果。


## 真机候选：可选 Wi-Fi 与 BLE（未验收）
默认集成构建不包含真实无线模块，电池默认在离线健康静止帧低频估算三格电压档位，非SOC；超量程、USB连接或已知充电时显示未知。需要真实无线时显式开启编译选项，运行时仍冷启动关闭；无线互斥、保持原深睡门槛。电池详见 [安全诊断与校准](docs/battery-diagnostic.md)，BLE [配对流程](docs/ble-runtime.md)，Wi-Fi [本地 USB 凭据输入及守卫](docs/wifi-runtime.md)。不得将凭据交给聊天、GitHub、日志或命令参数。电池假测参数仅用于主机/编译覆盖，禁止作为真实设备参数。

以下是组合候选 Linux/Bash 示例（Windows 同样使用生成的两份 flags，不手工省略链接项；工作目录须短 ASCII 路径且不存在）：

```bash
python stage_v013.py --base "$BASE" --mite "$MITE" --gfx "$GFX" --work "$WORK" --ble-runtime --wifi-runtime
arduino-cli compile --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio' \
  --build-property "compiler.cpp.extra_flags=$(cat "$WORK/include_flags.txt")" \
  --build-property "compiler.c.elf.extra_flags=$(cat "$WORK/wifi_link_flags.txt")" "$WORK/Zhiyu"
```

如编译不含 Wi-Fi，用生成的 `link_flags.txt` 即可。Wi-Fi 版 `link_flags.txt` 与 `wifi_link_flags.txt` 逐字相同；后者是强制完整保护标志，缺项必须失败。设置 overlay 在 BLE → Wi-Fi 后，刷新策略 overlay 最后执行；原先的 v0.11 112-file canonical manifest 在 overlay 前验证，原始 ZIP、旧交接分支保持不变。

本候选需由本地 Codex 完成验收后再决定是否合入 main：遵守 [app-only 验收](docs/ACCEPTANCE.md)，禁止写入整片合并镜像、NVS、分区；刷入前后核对实际 app 和 NVS 哈希；遇到驱动状态不明、屏幕异常或连接失败，不降低安全门槛。无真实权限、连接、功耗、校准或残影的物理验证，不应当作正式通过。

BLE 仍必须先确认配对和认证连接；按用户要求，本机通知正文预览默认开启，仅允许原有三种应用正文，关闭预览时只读取应用标识符。关闭、断连或清除配对会立即清除缓存并拒收旧请求的响应。仅当已提交/显示的私密正文或配对码需要消除时额外触发一次安全全刷；常规同页更新仍保持局刷。完整云端验证见 [最终候选证据](evidence/integrated-candidate.txt)，真机仍需验收。

通知中心采用三行反白列表、上/下选择、确认进入详情分页、返回保留选中UID。最多缓存8条，若确认发生容量淘汰显示8+；本地默认显示正文，仍可在设置中关闭。原版/圆体表盘有真实通知时仅替换天气图标位置为信封+数量，温度与单位不变，清空后自动恢复原缓存天气图标。电池图标采用紧凑三格，保留原有电压档位观测与未知问号。Wi-Fi 与 BLE 的关闭斜杠共用45°、双像素线和一致端点。详见 [通知界面说明](docs/notice-list.md)。


### 最终整合与设备待核实

本次以 PR6（含 PR5）为底整合通知/天气图标、无线/电池图标、计步时序、腕部PPG质量、USB天气与ADC诊断。默认构建也保留通知图标覆盖逻辑与旧chip图标，只有明确传全部五个运行时参数才编译实际五模块。使用新的 docs/combined-device-acceptance.md 逐项真机复测，云端构建/主机模拟结果见 evidence/pr6-final-integration.txt。不以合成测试替代真实测量，不发布个人设备/健康/通知日志。

BLE 已认证会话增加有限可信自动重连（初次仍需物理配对、两次尝试上限、短连不清零预算、耗尽主动关闭），保留微信/QQ/GPT 精确允许列表与断开清屏，减少无变化通知的主机复制及空闲轮询。连接参数为一次建议、iPhone 实际采用与耗电须真机验收；不启用未经证实的浅睡或新增唤醒。见 [BLE 真机验收](docs/ble-runtime.md)。


### 装机后的四项候选优化

基于 49f67662c6f45818358220f45c1cb625ff790f73（已装机基准），本轮增加限USB的SPI/局刷传输试验、BMA422只读硬件计步可行性探针、电源状态时间与独立标定复核、可信BLE重连及缓存/轮询优化。实际五运行时和默认编译使用既有参数、保留NVS保护。新命令说明与验收见 docs/d67-transport-speed.md、docs/bma-hardware-steps.md、docs/power-review.md、docs/ble-runtime.md、docs/combined-device-acceptance.md。所有新增真实功耗、屏幕时延和连接表现待设备验证。不把原始计步寄存器当有效硬件步数，不把时间记账当电流，不把20ms轮询当浅睡。


### PR8 真机问题补充候选

以实际合并后的PR8为基准增加保守HR-only光学路径；SpO2未经标定仍未知。计步现仅使用原PROMINENCE方案（无切换入口），第一次升级时旧计步累计和后台授权不继承；后台仍默认关闭，新算法实机手动采样与安全停机验证后方可显式开启。操作与待核实清单见 docs/steps-profiles.md、docs/ppg-vendor-recheck.md、docs/combined-device-acceptance.md。实机性能和健康读数仍需独立参考验证。

### iPhone 快捷指令天气 / 日历 / 位置
在 BLE 与天气运行模块同时编译的候选中，经原有手机配对和系统通知授权后，默认接收已认证 iPhone 的 BangleDumpWeather（蓝牙设置可单独关闭「天气同步」）；日历/位置仍需启用独立「日历位置」授权。保留精确 ANCS AppID / 标题 / MessageSize 三阶段校验，不扩大普通通知缓存，不需要 PC/MQTT，不添加唤醒或网络任务。旧 Wi-Fi/USB 天气源及 USB天气工具已退役。手机天气摘要使用独立RTC版本与90分钟TTL，天气详情、日历和位置仅当前受信会话RAM。实际手机兼容与耗电见 [操作与验收](docs/shortcut-sync.md)。

右上快捷进入三种信息；右上/右下环切天气、日历、定位；左上首页，左下按界面逐页查看天气概况/风向/文字、日历列表/事件详情/备注。原 Codex 网格任务入口仍在。详见 [界面说明](docs/information-ui.md)。


### PR14–17 日用主线联合更新
本次整合 PR14 佩戴光学稳定窗口与漂移诊断、PR15/16 的显式工程采集/离线拟合工具及 PR17 最终 D 信息界面。默认/正常五运行时构建不包含原始波形采集或离线捕获命令，仅另行明确指定 `--ppg-capture` 的独立工程构建可使用；不能作为日用健康性能或医疗验证。PR12 独立电池测试不纳入本次主线。见 [联合构建和验收说明](docs/main-integration-pr14-17.md)。

### Experimental media and timing candidate

Add --media-apps to the combined --ble-runtime --wifi-runtime --steps-runtime
--health-runtime --weather-runtime build (see docs/media-timing.md). Without the
extra flag, normal builds retain prior behavior. Recording, speaker and vibration
hardware remain locked pending independent device acceptance.

## Full daily release

当前日用候选的分支边界、统一构建/回归入口见 [日用检查点](docs/daily-release-checkpoint.md)。
历史章节仅用于追溯，不代表当前日用默认。

Use stage_v013.py --daily for all daily runtimes, 11 watchfaces,
timing/media, the empirical battery estimate and physical face picker.
The legacy minimal build and separately requested --ppg-capture
diagnostic mode remain available. See [daily build and acceptance](docs/daily-estimate-picker.md).

### Integrated daily profile (2027-01-02)

Use `prepare_daily.py --mite ... --gfx ... --work ... --native422-blob /private/bma422_config` for the full reader, verified native step runtime, USB TF maintenance, and health-history candidate. Reader is enabled by this helper. The native BMA422 configuration is not distributed here; its digest is checked by the stage. Omitting the blob does not activate the native driver. The exact D8B teacher remains research-only. Daily uses D8B-lite Q11 for background wrist estimates with a 500-sample valid optical window, independent R reference gate, and quarter-hour scheduling. Target resources and on-device accuracy remain acceptance items, not medical claims. Audio hardware interlocks are unchanged. PR12 discharge/test firmware is excluded.
