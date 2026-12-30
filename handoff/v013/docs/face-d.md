> 这是 PR #1 原始独立实验构建（--face d）历史说明。日常整合版默认原表盘、灰阶及局刷关闭；请参阅 [整合版 README](../README.md)。

# D 版圆体表盘与 SSD1681 四灰阶全刷

![D 版 200 × 200 数字样张，取自模拟 SPI 输出](face-d.png)

图中时间为 UTC+8 的 2026-12-29 23:46。样张与模拟驱动输出逐像素一致。**GDEH0154D67 真机的灰阶分离、墨色、残影、耗时和电流待测。**

## 构建与回退

使用 [v0.13 原有的 ZIP、依赖、板型、分区和编译参数](../README.md)，从 `handoff/v013` 运行。每次组装使用新的输出目录。示例为 Bash，Windows 组装同样支持 `--face d`。

```bash
python3 stage_v013.py --base "$BASE" --mite "$MITE" --gfx "$GFX" --work "$WORK" --face d
arduino-cli compile --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio' \
  --build-property "compiler.cpp.extra_flags=$(cat "$WORK/include_flags.txt")" \
  --build-property 'compiler.c.elf.extra_flags=-Wl,--wrap=nvs_flash_init' "$WORK/Zhiyu"
```

- 完整保留本次生成的编译参数，其中有 `-DWATCHY_D67_FACE_D=1`。核对原始 112 文件清单和首页哈希后，仅在临时工程替换首页绘制。保留已验证的原 app 和工厂备份，遵循 [原有 app-only 验收流程](ACCEPTANCE.md)。
- 暂时切换同字体的黑白模式用 `GRAY OFF`。重启或深睡唤醒会回到 D 版默认四灰阶。需要长期回退时用原 app，或不带 `--face d` 重新组装原版。没有新增 NVS 写入。

## 请在手表上实测

全程先保持 USB 连接。串口 115200，每条命令以换行结束，等待本次新帧的 `D67 ACK` 和 trace 再判断。命令后立即打印的 STATUS 可能仍是上一帧。

1. `STATUS` 应见 `face=D gray=1`。先发送 `GRAY TEST`，从左到右应为黑、深灰、浅灰、白四块，白块有黑框。观察两种灰是否可分、有无反序、底灰、斑点。无有效时间也可做此测试。
2. `GRAY ON` 回到首页。若时间尚未同步，沿用 [USB 校时](usb-sync.md)。灰阶帧应见 `mode=gray4 waveform=0xc7 ack=1`、`ram_bytes=10000` 和 `lut_bytes=153`。记录两平面 CRC 与 `refresh_high_ms`。ACK 只确认 BUSY 时序。
3. 在同一分钟里切换 `GRAY OFF`、`GRAY ON`，让两张照片的距离和光线一致，比较大钟曲线、日期和星期。再进菜单、返回首页，观察分钟跳变和重新唤醒后的残影。菜单和维护页仍走黑白模式。
4. 有异常先停止反复刷新。若面板仍健康，用 `GRAY OFF` 走 0xF7 全刷。若已报 `D67 fault`，保留日志，沿用既有恢复流程回退 app。请附屏幕型号、室温、四色块及表盘近照、对应 trace。

## 实现依据

[Good Display 的 GDEH0154D67 规格](https://www.good-display.com/product/208.html)列出 200 × 200、SSD1681 和四灰阶。153 字节波形、RAM 极性和 0xC7 更新依据 [Adafruit SSD1681 驱动](https://github.com/adafruit/Adafruit_CircuitPython_EPD/blob/6d4f5a9213382c7599650593fe16879188d9c787/adafruit_epd/ssd1681.py)（[MIT 许可](Adafruit-MIT.txt)）。该参考驱动实际验证的是后继型号 **GDEY0154D67**，因此仅在显式选择 D 版时启用。沿用屏内电压配置，波形写入易失性寄存器 0x32。没有编程 OTP 或覆盖 VCOM。

| 墨色 | 字形覆盖率 | 0x26 | 0x24 |
| --- | --- | --- | --- |
| 白 | 0 | 1 | 1 |
| 浅灰 | 1 | 1 | 0 |
| 深灰 | 2 | 0 | 1 |
| 黑 | 3 | 0 | 0 |

原帧存覆盖率高位，边缘掩码存高低位之异或。提交时快照两个位平面，纯黑白图标保持原值。每个灰阶像素由两位直接选择驱动波形，无空间抖动。每 tick 最多传 128 字节数据，整帧提交后等待 BUSY 起落并休眠。首次退出灰阶时重置控制器并重写两块 RAM。灰阶期间拒绝 `PARTIAL ON`，进入灰阶先关闭 C1，C2 继续禁用。

字形子集包含 [Nunito](https://github.com/google/fonts/tree/main/ofl/nunito) 与 [更纱黑体 UI SC](https://github.com/be5invis/Sarasa-Gothic/releases/tag/v1.0.43)，共 33 个字形、5,633 字节覆盖率。时间使用 70 px 字号、690 字重，日期和星期使用 20/18 px。编译不依赖字体文件。需重做时使用 FreeType 2.13.2 和 freetype-py 2.5.1，运行 `python3 face_d/generate.py --nunito <变量字体> --sarasa <SarasaUiSC-SemiBold.ttf>`。脚本校验原字体 SHA-256。保留 [Nunito](../face_d/Nunito-OFL.txt) 与 [更纱](../face_d/Sarasa-OFL.txt) 的 OFL 许可。

## 验证

在 Linux 上使用 g++、Python 3 和已组装的 D 版目录运行以下命令。最后一个参数可选，输出从模拟 SPI 数据解码的 PGM。

```bash
bash tests/test_face_d.sh "$BASE" "$WORK" face-d.pgm
g++ -std=c++17 tests/test_sleep.cpp -o "$WORK/test_sleep" && "$WORK/test_sleep"
python3 -B -m unittest discover -s tests -p 'test_*.py'
```

构建用量、像素统计和主机测试结果见 [本次记录](../evidence/face-d.txt)。原有 target-build.txt 和 host-tests.txt 保留的是 v0.13 原始记录。
