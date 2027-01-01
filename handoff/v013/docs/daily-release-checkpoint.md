# 日用固件整理 / Daily release checkpoint

本候选以 GitHub 日用功能分支 `88ac998796074264c4ca89916c6b3f5a357491e1`
（主线 `4ce3927f66bf32ab6f0a51c148bafa4af9114cae`）为唯一输入版本。
本次整理只增加复现构建、日用守卫检查与统一主机回归，不修改传感器算法、
硬件控制、分区、休眠策略或用户数据。

## 分支边界

| 内容 | 日用候选 |
|---|---|
| 11 个表盘、左上长按预览、通知、设置、局刷 | 保留 |
| iPhone 快捷指令天气/日历/定位、CTS 时间同步、Wi-Fi/BLE | 保留；CTS 真实手机兼容待验 |
| 条状估计电量、USB 状态标记、未知省略号 | 保留 88ac998 版本；更晚局部像素修改需核对原稿 |
| sole prominence 计步、现有日用 PPG | 保留；不把个人读数当算法准确性证据 |
| 计时/秒表/闹钟、TF 音乐入口、M3U8、MP3、录音 | 保留；录音、播放、马达硬件验证锁不打开 |
| 30 轮原始采样、夜间采集、离线拟合、PR12 电池测试 | 不包含，不合并，不默认运行 |
| 最新 200 Hz 低量程双算法和参考血氧 | 本地开发验证尚待回传，留待夜间独立数据和真机验收 |

诊断模式与日用的证据不能混用。ADC 估计电量不是物理 SOC 或安全截止电压；
血氧未经本机独立校准仍不能当作实际 SpO₂。禁止上传用户个人健康数据、原始采样、
私人诊断、设备标识或私人电池记录。没有新增后台采样频率或外设唤醒。

## 从固定输入准备日用版

以本目录为工作目录，使用 Python 3；已签入的 v0.11 完整 ZIP 会自动校验 SHA256。
MiteOS 和 GFX 保持历史锁定提交，使用本地干净 checkout。

```sh
python3 prepare_daily.py --mite /path/to/MiteOS --gfx /path/to/Adafruit-GFX-Library --work /tmp/watchy-daily-rc
bash tests/run_daily_host.sh /tmp/watchy-daily-rc/inputs/watchy-firmware /tmp/watchy-daily-rc/stage
```

`prepare_daily.py` 只允许日用组装，输出独立 `daily-manifest.json` 文件及每个阶段源码
SHA256。另可加 `--arduino-cli /path/to/arduino-cli --config-file /path/to/arduino-cli.yaml`
进行 Arduino CLI 1.3.1、ESP32 3.3.5 的实际目标编译；必须已安装工具链。无需为此连接手表。
构建时必须使用生成的 C/C++ flags 与全部八项 NVS 链接保护。生成的 `compiled/Zhiyu.ino.bin`
才是 app0 候选，禁止写入 bootloader、NVS、分区表、整片镜像或 TF。

注意：历史文档中的三格电量、旧表盘快捷键或旧天气来源是早期记录，以
[jan01-picker-cts-music.md](jan01-picker-cts-music.md) 和本检查点为准。
测试编译与实际外设验证是两个阶段。正常日用构建保持所有硬件锁定。

## 云端回归结果（2027-01-02）

- 两次独立 `--daily` staging 共 200 个生成源码文件 SHA256 逐一相同；原始 canonical manifest 112 文件一致。
- 统一回归完整退出码 0：10 项静态检查脚本、31 项单独 C++ 测试入口，另含 MP3 18 组合、PC 歌单 5 项、PPG 时序/预热/后台和 BLE/ANCS/快捷指令联合回归。11 表盘及 1038 设置帧、刷新安全和现有电源守卫通过。
- 本次没有修改目标固件运行源码；云端 Arduino CLI 1.3.1 已下载并确认版本，但 SDK 索引下载受网络限制，未完成 ESP32 core 3.3.5 安装，因此没有新增实际目标二进制。既有 88ac998 的目标编译证据见前述 Jan01 文档，不能冒充本次独立重编译。
- 后续先回收本地最新电池图标源码和独立夜间数据，完成健康算法验证与日用回归，再另行决定主线合并、实际编译和刷机。
