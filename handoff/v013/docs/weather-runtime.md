# Watchy-S3 天气：USB / Wi-Fi 候选

> **当前PR11第二版说明：** 本文记录旧版 Wi-Fi/USB 天气流程，不再执行其中天气注入/HTTP任务验证；旧来源已退役。当前天气验收请参照 [shortcut-sync.md](shortcut-sync.md)，其他无关验收项继续有效。

## 与 Watch206 对齐

参考用户的 Watch206 main commit `3bf28066b657bb7ec96ed2e25b497aaf6966ed37`:
[mcpwatch/weather.inc](https://github.com/LMX-323/ESP32-S3-Watch206/blob/3bf28066b657bb7ec96ed2e25b497aaf6966ed37/mcpwatch/weather.inc),
[weather_data.h](https://github.com/LMX-323/ESP32-S3-Watch206/blob/3bf28066b657bb7ec96ed2e25b497aaf6966ed37/mcpwatch/weather_data.h),
[desktop/sources.py](https://github.com/LMX-323/ESP32-S3-Watch206/blob/3bf28066b657bb7ec96ed2e25b497aaf6966ed37/desktop/sources.py).
同一 TLS URL `https://wttr.in/?format=j2`，无 API key、GPS 或地点参数。
按 [wttr.in 官方说明](https://github.com/chubin/wttr.in#different-output-formats)，j2 为适合低内存设备的缩减 JSON，缺少地点时按请求出口 IP 定位。PC 代理、校园网或 VPN 可能返回出口地天气而非实际所在地；本轮不传手表用户位置。
PC 与手表同样读取 current_condition[0] 的 temp_C 和 weatherCode 字符串；温度 -90 至 60°C；WWO weatherCode 113..395，113 晴，<176 或 248/260 多云/雾，其余降水（含雪）。有效期 1 小时，自动成功间隔 30 分钟，失败 5 分钟重试。Watch206 原 PC 下发用 MQTT；本版专门新增 USB 直接更新，不接 MQTT/BLE 天气。
仅 RTC 有校验小缓存，不写 flash/NVS，不记录地点/IP/原始 JSON。网络失败保留尚未过期的上次成功数据，超过 TTL、坏时间、冷启或坏记录则显示 `--`，不以芯片温度冒充气温。沿用主表盘普通分钟更新和显示策略、无额外屏幕刷新或唤醒定时器。

## 构建与使用

以原有 integrated 构建附加 `--weather-runtime`；加 `--wifi-runtime` 才编译 HTTPS 路径。
不加入 `--weather-runtime` 时显示和原固件行为不变。通过原有物理设置 Wi-Fi 选择和 USB 配网连接，天气 worker 只在连接和时间可信、没有其他活跃传感器/BLE 时启动，不会开启 Wi-Fi、不自动重连。失败或低内存等待 5min；最多一个 8KiB 栈任务，在 SDK HTTPS 异步模式下执行，接收上限 8192 字节，校验 CA 套件和主机名，不接受重定向，15 秒总体截止（单 SDK I/O 超时 6 秒）。任务结束释放内存。若计步持续采集或 PPG 正运行，直接 Wi-Fi 天气延迟至安全空闲，不中断健康测量；USB 路径始终可用。本机可能无网络/证书/服务额度，须实际测量。
Wi-Fi 断开后旧请求结果丢弃，工作结束前阻止开启其他无线、深睡、软件重启和主动实验请求。没有修改 Wi-Fi/NVS 原保护规则或刷新规则。

PC 一次更新：
```powershell
python -m pip install pyserial
python tools/watchy_weather_usb.py COM3
```
COM3 只是示例，以设备管理器为准；先关闭其他串口程序避免冲突，使用已有时钟同步命令使表端时间可信。工具访问同一地址，使用系统信任根，限制响应体 128KiB、拒绝重定向；不输出地点、凭据和完整响应，只发送有界短行 `WEATHER <10位UTC秒> <sky 1..3> <摄氏整数>`，只有 WATCHY 收到有效物理 USB Host 和可信时间的非过期记录才返回 `WEATHER OK`；失败返回 `WEATHER REJECTED`。PC 与手表时间需一致，不能接收未来数据或覆盖更晚缓存。成功后下次正常主表盘绘制才显示。
`--json fixture.json` 只作离线真机/主机诊断，必须提供测试数据且不假称实时。

## 测试

```
g++ -std=c++17 -O2 tests/test_weather.cpp -o /tmp/weather && /tmp/weather
python tests/test_weather_usb.py
# 使用共享 ESP SDK 中 cJSON 头及主机 libcjson (或安装 lib cjson-dev)
g++ -std=c++17 -O2 -I <cJSON-header-directory> tests/test_weather_json.cpp -Wl,-l:libcjson.so.1 -o /tmp/weather_json && /tmp/weather_json
```
主机覆盖参数/时间/CRC/TTL/错误 JSON/完整文档/递归深度、USB发送与回执。真机需用现有 USB 配网及实际网络，确认 Wi-Fi 联网后不冻结 UI、30 min 频度/5 min 重试/1 h TTL、非法响应拒绝/断网返回旧有效值/到期未知、冷启/深睡/蓝牙/传感器/局刷回归，测量实时 heap 与 HTTPS 耗时；USB 注入样例验收，验证圆体/原版字体图标均不重叠。模拟不等于联网或真机实测。

## USB 真机发现：安全打开串口及可信时钟等待

本地真机记录原直接 `serial.Serial` 打开后天气下发被拒，随后发生 USB reset（ESP_RST_USB，reset=11），时间和偏好失效；因果尚未完全独立确认。使用共享 `watchy_usb_sync.open_serial()` 在打开端口前关闭 DTR/RTS，并等待可信表端时间不早于真实天气时间戳，本地 Codex 两次同步成功。正式工具已复用这一入口，不硬编码端口，不切换 Boot/Reset，不重新设置时钟/睡眠偏好。

`python tools/watchy_weather_usb.py COMx` 验证唯一请求端口 VID/PID 303A:1001 后再获取数据、复核端口身份、按顺序安全打开。最多7秒只读轮询完整 v013 `STATUS`（每轮0.55秒），要求 app0/容量/Flash/no-PSRAM 正确、可信时间、USB host、健康静止且真实 D67 ACK、非测试图、无活跃计步/PPG/天气 worker、无未确认停止。只有表端时间在数据时间戳至+10秒内才发一次 WEATHER，严格等有界的 `WEATHER OK`，拒绝、丢失ACK或异常重置不盲目重试。未编译传感器的明确 `--weather-runtime` 单独构建可用 `--weather-only`；仍检查已出现的所有传感器状态。若时间失效，关闭其他串口程序，用原 `watchy_usb_sync.py --port COMx --trust-pc-clock` 在用户确认PC时钟后恢复，睡眠偏好只有独立明确授权 `--restore-sleep on/off` 才可恢复；然后重新获取真实天气再运行；不要让天气工具隐式改时钟/偏好。若设备仍拒绝旧时间戳，检查缓存是否已有更新值，不重复发送过期数据。USB host/RX不是物理线/充电证明。本地天气更新成功后仍等正常表盘刷新。
