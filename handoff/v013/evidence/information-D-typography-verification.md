# PR17 final compact typography follow-up — 200×200 source renderer and ESP32-S3

Previous PR17 commit: 9a4e1c7963734ee816507f11f1eb91d489e2b9f6.
- Clean all-runtime staging PASS, pinned dependency manifest remains 112 files (2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851).
- Native 16/28px CJK subsets (199/200 including question mark), 48px temperature digits (11 glyphs), optical small footer/header (20 glyphs, 13px Chinese/15px Latin/11px slash, measured 12px Chinese and 11px digit ink height). Font provenance and SIL OFL 1.1 supplied. No full TTF or global font-map change. Generated bitmap file SHA256 13B816AE831EE7B74AF18364F55BD6FB1F0544149D382693E2ECF3A959B6ADD0.
- 27 source-rendered synthetic frames PASS: no clips, missing static glyphs or forbidden calls. Temperature right edge 138, unit at upper right and text at lower right; weather title, Home/Previous navigation and update timestamp Chinese measured 12px ink height; fraction and update digits measured 11px; shared bottom row y=20; slash does not protrude, fixed calendar table columns, enlarged question mark, consistent calendar time baseline. 280 cross-Info partial updates and previous Settings/transport/gray/deep guards PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5 target compile/link PASS, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- Application 1,693,983 B (53%, -16 B versus previous typography version); app binary 1,694,288 B; static RAM 101,508 B (unchanged), 226,172 B available.
- Local build SHA256 7F6C2B9767077D180B3936B731A5FA85E8A3646D0B823381DF35C90060FA7632. No flash or device access.

Physical-device legibility, actual iPhone synchronization and refresh latency remain to be tested. Synthetic examples only; no private data uploaded.
