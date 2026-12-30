# iPhone 快捷指令 → Watchy-S3（ANCS 数据同步候选）

此功能不需要 PC 软件、MQTT、中转服务器或额外 iPhone App。iPhone 的「快捷指令」产生本地系统通知，经现有已认证 BLE/ANCS 链路发送。保留原三种通知（微信/QQ/GPT），天气唯一来源为认证 iPhone 快捷指令，Wi-Fi/USB 天气入口与网络工作任务已取消。不会直接读取手机的日历数据库。固件只在 `--ble-runtime --weather-runtime` 同时编译时包含这条数据路由；默认构建不带它。

## 使用（首次先手动测试）
1. 先使手表时间有效，关闭手表 Wi-Fi，打开设置→蓝牙，按原流程比对两端六位码并物理确认，iPhone 允许共享系统通知。成功订阅 ANCS 后，手表显示已连接。
2. 蓝牙设置「天气同步」默认开启，但必须仍通过原认证配对、ANCS Ready 和来源/标题/长度保护。左下键可关闭天气并立即清除明细和摘要。「日历位置」为独立开关，默认关闭，须明确物理确认才能接收日历/位置。普通通知预览独立；断链清除全部详细数据，可信RTC深睡或支持的暖复位保留天气开关；完全掉电/无可信RTC恢复天气开、日历位置关。完整BLE停止/忘记设备清除私人授权，同一受信RAM重连可保留。
3. 从官方 [Bangle.js iOS integration README](https://github.com/espruino/BangleApps/blob/master/apps/ios/README.md) 获取：
   - [天气 BangleDumpWeather](https://www.icloud.com/shortcuts/73be0ce1076446f3bdc45a5707de5c4d)
   - [日历 BangleDumpCalendar](https://www.icloud.com/shortcuts/4eac12548b4c424dbcdb1bd58cff338f)
   - [位置 BangleDumpLocation](https://www.icloud.com/shortcuts/853c41e09a8e491f893a63b464d73ea1)
   检查动作和所需权限，再导入。不要改名。只在用户愿意提供相应信息时运行，日历与定位需要在 iPhone 上明确授权；测试使用自己创建的无敏感信息示例，禁止记录真实位置/日历内容。
4. 运行天气快捷指令并允许系统通知送到 ANCS。数据走独立键值解析，不会出现在普通通知列表、增加通知数、震动或执行删除手机通知。表盘以既有刷新策略在下一次分钟刷新/正常页面重绘显示；不会主动点亮或新增唤醒。
5. 成功后可按需用 iPhone 「快捷指令→自动化」定时运行（天气每60分钟、日历或位置按实际需要）。手表仍须保持受信 BLE 链路。iOS 自动化调度、天气联网、定位许可、通知权限与 MessageSize/ANCS AppIdentifier 实际行为需真机确认，不保证所有锁屏情形运行。

## 协议、缓存与边界
- Apple 官方 [ANCS规范](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleNotificationCenterServiceSpecification/Specification/Specification.html) 和 [属性编号](https://developer.apple.com/library/archive/documentation/CoreBluetooth/Reference/AppleNotificationCenterServiceSpecification/Appendix/Appendix.html)，以及 [系统 App Bundle ID](https://support.apple.com/guide/deployment/depece748c41/web)（Shortcuts = `com.apple.shortcuts`）。实际设备收到 AppIdentifier 仍须核实，未知或不匹配来源 fail closed；不通过显示名称/前缀猜来源。
- 只接受该类别已授权、ANCS Ready 状态、新增非 PreExisting 的同会话通知：首先取 AppIdentifier 0（6-byte request）；仅精确 Shortcuts 取 Title 1 (48-byte limit) + MessageSize 4（9-byte request），标题严格为三个 BangleDump 名称之一、该类别授权开启且十进制 size 在 1–768，方请求 Message 3（8-byte request，最大长度就是 size）。将完整分片收齐并验证消息字节长度一致，再执行严格扁平 JSON 解析。未知、截断或格式错误均不更新缓存；旧会话、撤销、断链、重复 UID 不加入新数据。预览关闭仍不请求普通应用正文，原普通 ANCS Title48/Message160 及8条通知缓存完全保留。没有 ANCS Action/Delete 调用；不执行快捷指令中任意任务。手机自带通知可能保留，用户自己处理。
- 消息没有原始采集时间字段：官方快捷指令现有格式用已可信手表 RTC 接收时间作为观测 timestamp（UTC Unix秒），不冒充真实天气观测时间，不补历史。手机天气摘要采用独立 RTC magic（0x49505732，拒绝一切旧版本缓存，包括可能由WiFi/USB写入的旧magic），TTL 5400s（90分钟）对每小时自动化有30分钟余量。收到更新的可信摘要才替换原摘要；时间回退/过期/坏CRC均拒绝。断链后最多保留温度、归类天空及接收时间到TTL，详细数据（城市/文本等）清RAM。天气关闭时立即清RTC摘要及明细；旧 USB `WEATHER` 命令明确拒绝，现有WiFi连接和其他USB诊断不受影响。
- `temp, feels, hi, lo` 官方明确转换为 Kelvin，100% 保持转换为摄氏值；`hum` 湿度%，`rain` 降水概率%，`uv` 指数，`wind` km/h，`wdir` 度或常见方位；校验上下界、错误单位、溢出，不猜。非必须字段缺失则详细显示未知。
- 天空类型：官方现版快捷指令英文规则输出 800 晴、801–804 云、741 雾霾、212/301/501/521/601 降水，兼容旧示例 `01d` 等 OpenWeather 图标代码。中文 iOS 的 Condition 文本可能未被官方英文 if/contains 识别而使 code 空白；固件次选英文/简体中文晴、云、阴、雨、雪、雷、雾、霾等可识别条件。若仍未知，保留合法摄氏温度，显示页无天空图标，可写独立手机RTC摘要并显示未知图标状态（不虚构天象）。可在 iPhone 编辑该快捷指令 Condition→转小写后的 if/contains 路径，增补本地语言分支（如晴→800，多云/阴→802，雾/霾→741，雨→501，雪→601，雷暴→212），保持最后 JSON 中 code 数值，未识别时留空；不要把摄氏数值改填 temp。
- Calendar 官方查询未来7天，逐事件生成通知，`start_time` ISO8601 必须带 Z 或 ±HH:MM 时区，解析到UTC；`duration` HH:MM:SS，最长31天。只留最多6条最近未来/进行中过期可剔除事件（最长缓存24h），按UTC时间排序，以官方标题哈希ID+开始时间+日历名称去重（官方ID只由标题导出，不是唯一日历事件UID）。不同开始时间的同名事件不合并；修改/删除不实时双向同步，自然过期或重新执行。标题/备注/地点/日历名固定长度 UTF8 安全截断，字段解析上限255B，单条通知768B，超长/坏JSON拒绝，不会保留原始正文。若备注/标题有双引号、未转义换行导致官方直接文字插值生成非法 JSON，应把最后文字模板改为快捷指令字典/JSON序列化或先转义这些值，并保持字段键与精确标题。
- Location 只接受 lat∈[-90,90]、lon∈[-180,180] 十进制度，乘10^6固定整数，city可空。最多1条、1h TTL，不读取连续GPS、不生成地图或跟踪位置，断开/关闭清RAM。所有日历、位置和天气详情只在本机 RAM 中，不写NVS/TF/RTC，不写串口或网络；断链/禁用及必要的实屏清理仍遵守原隐私策略。墨水屏断电时不能保证立即擦除已显示像素。
- 上游参考 [boot.js](https://github.com/espruino/BangleApps/blob/master/apps/ios/boot.js#L172-L274)，已下载并解析公开 iCloud unsigned Shortcut action plist（非用户内容）。SHA256 weather f92041b9d2fd3cb48d2bc4426028917b36808f3b10f724a1a25b429378d58535，calendar de65ac41b7b78cbbbf1e84fbd9c45589d36f8b5c87fbdd250a32b75221af322d，location 19882401d0526251c115024bfc4ee94b1cdf0f65ee63a0840af3ada47849bde6。未复制或执行上游快捷指令，固件解析独立实现。

## 实机检查
- 建议先执行天气，确认单位、结果与手机天气显示一致、已缓存天气照常更新。中文 iOS 仅保留温度是未知天空安全态。以合成固定数据测试缺字段、错单位、截断、重复和未知 title/来源。
- 检查普通微信/QQ/GPT 通知仍能接收、预览关闭后不请求其正文；数据同步不出现在通知列表，不震动，不触发额外主动刷新。关闭天气清除摘要和详情、关闭私人同步仅清除日历位置、断链清所有详情，重连接后仅新执行数据有效；天气保持启用时断链仅保留摘要到90分钟TTL。
- 默认不要授权日历位置；先验证只取标题/长度、不会请求私人正文。再开启私人授权，用合成无隐私日历、位置测试时区、排序、范围、断链/重连，确认假通知或同标题异App绝不触发。超过队列容量不重试，用户可重新运行；官方日历一次发送大量通知时可能舍弃部分，最多6条近期开端事件。
- 无电脑、手表Wi-Fi关闭、iPhone锁屏运行自动化测试仍需验证，比较既有BLE电流和屏幕刷新 trace。禁止打印、提交或上传真实通知正文、日历、位置、用户设备ID；仅记录合成结果、类别、计数、是否通过。App-only部署前后原NVS哈希一致。

主机：`sh handoff/v013/tests/test_shortcut_sync.sh <pinned-watchy-firmware>`。源代码可运行及模拟不代表 iPhone 已真实测通；未烧录。
