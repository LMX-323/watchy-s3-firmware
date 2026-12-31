# PR17 third typography iteration — 200×200 source renderer and ESP32-S3

Previous PR17 commit: 1c961eca3bd47445fcfaff8703be21d74d2d6ccf.
- Clean all-runtime staging PASS, pinned dependency manifest remains 112 files (2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851).
- Native 16/28px CJK subsets (199/200 including question mark), 48px temperature digits (11 glyphs), optical small footer/header (20 glyphs, 14px Chinese/17px Latin/12px slash, matched visual height). Font provenance and SIL OFL 1.1 supplied. No full TTF or global font-map change. Generated bitmap file SHA256 87491E016C4166CC45EADF36A95C3A2AD59F7779419791CBC6C2767A36FD77CB.
- 27 source-rendered synthetic frames PASS: no clips, missing static glyphs or forbidden calls. Temperature right edge 138, unit at upper right and text at lower right; header slash does not protrude, fixed calendar table columns, enlarged question mark, consistent calendar time baseline. 280 cross-Info partial updates and previous Settings/transport/gray/deep guards PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5 target compile/link PASS, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- Application 1,694,047 B (53%, +2,144 B versus previous typography version); app binary 1,694,352 B; static RAM 101,508 B (unchanged), 226,172 B available.
- Local build SHA256 33F3EC83FA5152A382C2AEB4DF2FD1E2D5BC0C3974D2C2B1C2A65E4D8D8E906A. No flash or device access.

Physical-device legibility, actual iPhone synchronization and refresh latency remain to be tested. Synthetic examples only; no private data uploaded.
