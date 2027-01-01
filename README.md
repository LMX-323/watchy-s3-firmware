# Watchy-S3 Firmware

基于 v0.13 的改版 Watchy-S3 墨水屏手表固件。日用候选统一使用 `--daily`；独立诊断/电池测试使用各自分支，不应混入日用版本。

- 硬件：ESP32-S3、16 MiB Flash、无可用 PSRAM、200×200 GDEH0154D67 屏幕。
- 当前正式基线保留原表盘、现有菜单、USB 授时、显示及休眠逻辑；未验证的外设和局刷不默认开启。
- [日用候选整理与一键复现](handoff/v013/docs/daily-release-checkpoint.md)
- [构建与硬件验收说明](handoff/v013/README.md)；[完整既有源码包](handoff/Watchy-S3-v011-full.zip) 及增量源码在 handoff 目录。
- 不要全片擦除、修改原分区、启用 PSRAM 或写入工厂 NVS。真机测试和恢复请遵守验收文档。

历史交接分支保持原样；上游字体、MiteOS、Adafruit GFX 等依赖许可随对应源码保留。