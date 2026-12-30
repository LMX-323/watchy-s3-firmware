# BMA422 实际计步候选（实验计步，非全天监测）

基线 `2328496301c70456fa870afd14a149fbab581a46`。生产候选必须先通过真机验收；未烧录或操作本地设备。独立编译 `stage_v013.py ... --steps-runtime`，可与 BLE、Wi-Fi、健康 overlay 后续整合。默认关，不增加后台唤醒；既有计步应用的菜单键开启**最多 60 秒**的一次计步实验，菜单键停止，离开应用即停，串口 `STEP PROBE`/`STEP ON`/`STEP OFF`/`STEP STATUS` 同样支持明确用户操作。健康已运行时由整合层互斥，若同时占用底层 motion lease 则不能提前断电。时钟未同步、屏幕未真实确认、I2C/ID不符或故障拒绝启动。起测后需至少80个有效样本才显示0；之后每5秒最多发布一次更新（不是25Hz刷屏），结束立即发布；没有有效读数时显示 `--`。只累计实际开启实验的同日结果，UTC+8跨日清空，RTC受信任恢复同日记录，断电/未验证时钟无可信计数。两种主表盘保持 `--`，避免把片段实验误当成全天步数，设置中的其他功能不变。

## 证据和驱动选择

- 商家提供的私有源码包 SHA256 `a304a58618d8b787256dab0554fdb1c7ac5554fc7e1ada0db396f0f797929186`。原例锁 SDA12、SCL11；代码及注释 I2C 地址0x18/0x19不一致，BMA423-only 配置/计步，禁止直接复用其 ROM blob 或其他变体。商家口述板上 BMA422，缺少具体丝印/原理图。原始商家资料不进入公开补丁。
- Bosch 官方 [BMA422 flyer](https://www.bosch-sensortec.com/media/boschsensortec/downloads/product_flyer/bst-bma422-fl000.pdf)：12位、±2/4/8/16g；1KB FIFO；标称低功耗硬件计步约25µA（仅芯片，非此板实测）。BMA422 专用 step feature 固件未找到可靠公开授权来源；不等于芯片不能硬件计步。
- Bosch BSD-3-Clause BMA422_AN driver（SensorLib `93d109d330a3b212b0a61236bbfcb1959df66f06`，[bma422_an.h](https://github.com/lewisxhe/SensorLib/blob/93d109d330a3b212b0a61236bbfcb1959df66f06/src/bosch/bma4xx/bma422_an.h)）ID=0x12，只有任意/静止运动等接口，未提供专用 step counter；公共 BMA4 寄存器头用于核对0x03 DRDY、0x12 XYZ、0x40配置、0x41量程、0x7c APS、0x7d加速度使能。0x12 仅确认兼容原始 XYZ 寄存器，不宣称区分同 ID 子型号。先读两遍固定0x18与0x19身份，要求恰好一个匹配0x12才写；无全总线扫描、不碰GPIO14/13中断、不写外设电源。临时25Hz/CIC AVG4/±4g，只改4寄存器并读回校验；退出恢复原4字节及读回，异常/失败保留RTC事务快照，受信任软件/WDT/deep reset 恢复快照且再次核对型号和地址。未受信冷启动不写陈旧快照；如保留供电而异常断电/棕断状态不确定，必须实测确认。未确认关闭禁止深睡和重启，显式 STEP OFF 可重试，损坏快照必须物理断电后检查。共享 `sensor_i2c.hpp` 单 Arduino UI task、固定地址，100kHz/15ms超时，不从 BLE 回调访问；MAX30102 motion lease 仅在明确手动健康测量期间启动，可读取带时间戳鲜度≤100ms 的原始加速度，不混用 step 计数。
- 计步算法直接复用用户微雪项目固定分支 [4ec91453](https://github.com/LMX-323/ESP32-S3-Watch206/tree/4ec91453baece8de235103f651d11409702a5b08/idf/main/motion)，完整 `aos_step_detect.c/.h` 原样，保留 Charlie Gallo MIT 许可、本项目 Apache-2.0 许可；适配层仅签名mg转模长g，拒绝饱和/不合理值、重复时间，原来的40ms插值、4.8s历史、自相关/5~10候选峰严格验证与采样缺口处理保持。限制：少于5步、固定手腕、非周期性或超慢步态可能漏计，规律手臂摆动等会误计。非医用、不宣称精确测步，无真实设备验证。

## 建议真机检查顺序

1. 编译后先确认固件正常、默认不触发I2C、原有BLE/WiFi/显示/睡眠回归通过；观察 STEP STATUS 未测=unknown。
2. USB 串口 `STEP PROBE` 只读身份，核对唯一0x12和地址（0x18或0x19）；不符立即停止。记录原寄存器、当前功耗。
3. 进入步数应用按菜单键，静止60秒应得到实际0；活动60秒人工真走计数，记录办公、短走、楼梯、手持物品等测试；模型为实验，需调参验证。
4. 运行中按返回，菜单停止，或60秒超时；核实停止并恢复原寄存器。确认异常复位恢复无误、不增加常态待机耗电。确认健康占用运动租约时不与计步抢总线。
5. 跨UTC+8午夜、受信任软件重启/深睡、无可信时间、关机后分别确认记录正确性。后续如需全天计步，必须获得精确BMA422 feature blob/有明确授权的驱动并真机验证跨深睡供电与计数器；不使用BMA423或BMA425 blob。可选的“清醒时自动累加但不阻止深睡”尚未实现；现有固件每分钟面临睡眠边界，连续节律数据难以保持，原厂 FIFO容量仅1KB（25Hz、6B/样本仅~6.8秒）不应靠频繁唤醒或推测补数。

## 主机 / 编译证据

- `test_step_runtime` 实际 runtime mock，确认ID/DRDY/未知与0、20秒周期步态36步、共享运动租约、跨日、异常RTC恢复、60秒停止、关闭失败锁睡以及不被动后台采样。
- `test_step_ui` 在真实 staged UI 编译运行：从主界面进入Steps、Start/Stop意图、0和未知、实际数字区别、圆体和原版均不把实验数据当全天数。
- [AmoledOS public accelerometer captures](https://github.com/charliejgallo/ESP32S3_AmoledOS/tree/9b36d59ed21c77ba48e49d490ea91812afabe2aa/tools/steps) 经过本项目实际mg适配层：办公口袋0，手腕100→94，口袋100→102，手腕约100→103。这些是上游记录，非本块BMA422、非独立验证集；未把用户私人办公CSV上传，不能称为这块手表准确率。
- Arduino CLI 1.3.1/core3.3.5，ESP32-S3 16MiB/no PSRAM/app3M_fat9M_16MB，独立 `--steps-runtime` 实编通过，程序839743字节，静态RAM54992字节。与其他传感器/无线组合编译由整合层再验证。未验证真机通信、实际采样率、功耗、准确性和跨断电状态。
