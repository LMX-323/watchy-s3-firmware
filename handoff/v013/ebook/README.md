# TXT 电子书候选（独立 --ebook 构建）

适用于 Watchy-S3 的 200×200 单色电子纸，基于日用固件应用中心、刷新和 TF/audio 互斥。默认日用构建不变，本候选额外使用 --daily --ebook。不操作真机，不自动烧录，不改变分区、PSRAM、音频门槛或电池算法。

## 使用

1. TF 建立 Books 目录，复制有权使用的 UTF-8 TXT。每个文件最大 64 MiB，文件名最多 95 UTF-8 字节；书架最多列出 32 本、扫描 256 个目录项。
2. 应用菜单第三页选择“阅读”。书架书名不显示 .txt，第二行显示已读到章名，无可靠目录时显示当前位置的前几个字。左下短按直接续读，长按进入书籍详情（标题、章节数、非空白字符数、继续阅读、章节选择、书签、删除）；右上/右下移动选择，左上短按返回父级、长按直接回书架。阅读时隐藏导航提示，物理键：左下短按保存进度、长按添加独立书签，左上短按保存返回父级；右上/右下前后翻页。底部仅进度与保存/异常提示。
3. 正常退出再次打开，会恢复保存的字节位置和最近 64 页的精确前翻历史。超过保留历史提示“已到历史起点”；章节跳转会清空前翻栈，后续翻页重建历史。本布局版本使用独立书签身份，避免旧布局的前翻位置错乱。末页显示 100%。
4. 五分钟无按键自动尝试保存，关闭文件并卸载 TF，返回主表盘，由原有睡眠逻辑处理。电量、面板或其他所有者不满足条件时停止 I/O，不绕过原有保护。

### PC 文本转换

已有合法 TXT 若采用 GBK/GB18030 或 UTF-16 BOM，可先通过以下命令转换；不下载、不覆盖已有文件：

    python handoff/v013/ebook/prepare_book.py 原文件.txt 电子书.txt

然后自行将转换后的文件复制到 TF 的 Books 目录。当前不支持 EPUB/PDF、网上下载、DRM。

建立章节目录（在UTF-8转换后执行）：

    python handoff/v013/ebook/index_book.py 电子书.txt

生成电子书.txt.wci，与原UTF8书一起放在TF的 Books 目录，名称必须相同且再加 .wci。检测独立行中“第…章/回/节”等标题；对于不符合该模式的作品建立零章但仍记录非空白字符数，任意正文位置显示短摘要。目录由 WCI1 固定小端头部及定长逐条 CRC 记录组成，保存UTF8字节偏移、原标题（最大95 UTF8字节）、书籍大小、首尾64字节指纹及字符数；固件读取时校验文件大小、指纹、CRC、相邻偏移顺序、UTF8边界及标题与原书字节匹配。此轻量指纹不是整书加密哈希；修改书籍后重新生成目录。支持1–100、101–200…再分组10章及章列表，最多9999章。没有目录时不猜测章数/字数，显示未知。

## 存储与渲染

- 逐页流式读取 256 字节缓冲；UTF-8 BOM/CRLF/混合中英文、非法序列替换字符。分行不切断合法码点，首行连续 ASCII/全角空格或制表符最多保留一个全角汉字宽度（不改变源 TXT），11 行×12 个汉字（或 24 个半宽字符）；每页最多处理 4096 个码点，不全载入超长书。
- 正文直接使用已批准原生 Z 工坊像素黑体 12px（Z Labs Pixel 12px M CN，Build_20260519），保持 16px 字格与 11 行排版；复用现有 7,541 个 UI 字形，再补齐 7,880 个精确像素字形。仅对像素字库没有的罕见字符保留非重叠 Noto 15,066 个字形，未覆盖字符显示统一替代符。无字体切换选项，不附完整 Noto 字库。授权、固定源版本及 SHA 见 FONT_LICENSE.txt。
- 使用现有 Card 和 AudioLease 的新 Ebook owner；明确进入应用、当前帧 ACK 后才挂载。不自动格式化，不扫描其他目录，不覆盖书文件。
- /WatchyBookState 只新建版本快照（O_EXCL），最多每书 128 个进度快照；独立手动书签最多32个，使用独立 .usr CRC 快照且只新建不覆盖。身份使用书名、大小、首尾各 64 字节散列；CRC、序号、偏移、历史验证。同步并回读验证后才认可新进度。坏快照保留，读取时跳过；写错停止该次会话写入，不删除用户文件或用内部 Flash 备用。满 128 版本后提示保存失败，仍可阅读；未实现快照压缩。
- 阅读翻页、书架和目录选项同页采用原有局刷；切换应用与主界面按已有刷新策略。删除仅可由书籍详情明确选择，再进入默认取消的二次确认界面，确认时重检书名和内容指纹，只删除当前选中的TXT，不删除目录、书签、其他文件。

## 构建
使用固定基础 ZIP 与 MiteOS/GFX pinned commits：

    python handoff/v013/stage_v013.py --base <watchy-firmware> --mite <MiteOS> --gfx <Adafruit-GFX-Library> --work <new stage> --daily --ebook

Arduino CLI 1.3.1 / ESP32 core 3.3.5，FQBN：

    esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio

使用生成的 include_flags.txt / link_flags.txt，app0 不得超过 0x300000（3 MiB）。不要使用 merged.bin 烧录。

如需重生成新字库（正常构建直接使用已生成的 ebook_font.inc）：先从官方发布页获取已固定 SHA 的 ZLabsPixel_12px_M_CN.ttf，并用 git show 4048e0a564199c64037e333dd66164f810132818:handoff/v013/ebook/ebook_font.inc > previous-noto.inc 取得旧输入。然后运行 generate_pixel_font.py --base <watchy-firmware> --zlabs <ttf> --previous-noto <previous-noto.inc> --out <ebook_font.inc>。旧 Noto 的生成脚本 generate_font.py 仅用于历史源复现，不参与当前构建。

主机测试：

    g++ -std=c++17 -O2 handoff/v013/ebook/test_ebook.cpp -o test_ebook
    ./test_ebook /path/to/licensed-book.txt
    python handoff/v013/ebook/test_prepare_book.py

test_ebook_view.cpp 复用日用 staged host renderer 的 13 个单位及 portable UI planner，验证第三页应用入口、9 个应用循环、书架、阅读及四种操作提示的 clipping、missing static glyph 和副作用均为 0。可传入测试 TXT 路径逐页实际渲染和统计未知字符。

## 验证用书
未发现《斗破苍穹》正版免费全书 TXT 授权下载；本仓库不包含该小说或任何用户书籍。使用 Project Gutenberg 公版《西遊記》书籍页 https://www.gutenberg.org/ebooks/23962 及 UTF-8 纯文本 https://www.gutenberg.org/cache/epub/23962/pg23962.txt 离线验证，下载文件仅本地保留，不加入 Git；全书 2,263,209 字节，沉浸布局 6,290 页（旧 8 行布局 8,663 页），含最终 Gutenberg 结束标记，字库覆盖书内非换行文本全部字符。混合文本 390,003 字节、1,819 页（旧布局 2,500 页）；非法 UTF-8、故障读、续读历史、CRC、GB18030 转换及禁止覆盖测试均通过。新像素字体已逐页实际渲染全书 6,290 页，真实正文帧使用共享 574,443、补充原像素 159,439、罕见缺字回退 1,842 个字符，需未知替代符 0 个（缩进等不绘文字不计入）。用户已批准的同一正文帧与正式实现字节完全一致，翻页及书签恢复帧一致性通过；字形生成亦逐字节复现。字库额外只读数据 795,956 B，较原全部 Noto 数据 906,752 B 减少 110,796 B；实际固件 Flash 容量仍需目标构建确认。此布局与字体修改尚未重新编译 ESP32 目标；TF 介质、按键、阅读续存和功耗仍需真机验证。

## 目录功能回归
实际运行时使用主机专用模拟 TF（不是设备），测试目录层级、UTF8偏移、读书进度、独立书签、长短按、无目录摘要和坏索引拒绝，合成文件验证取消删除及确认后仅删除目标TXT；原书和用户私有目录不随代码提交。PC index_book.py 独占创建索引及CRC回归见 test_index_book.py。最新目录版本未实际编译 ESP32，仍须真机挂载/休眠/按键/写入与删除独立验收。
