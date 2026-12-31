# PR17 final compact typography follow-up — 200×200 source renderer and ESP32-S3

Previous PR17 commit: b9d85b11548a19660aeb87e798ec68223e49c822.
- Clean all-runtime staging PASS, pinned dependency manifest remains 112 files (2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851).
- Native 16/28px CJK subsets (199/200 including question mark), 48px temperature digits (11 glyphs), optical small footer/header (20 glyphs, 13px Chinese/15px Latin/11px slash, measured 12px Chinese and 11px digit ink height; footer-only 11px Chinese/13px Latin (13 glyphs, 10px CJK/9px digits)). Font provenance and SIL OFL 1.1 supplied. No full TTF or global font-map change. Generated bitmap file SHA256 E4474571B85DA2B121537CF43846A622987618B6F8AF489CC2BDB002F010C03C.
- 27 source-rendered synthetic frames PASS: no clips, missing static glyphs or forbidden calls. Temperature right edge 138, unit at upper right and text at lower right; weather title and Home/Previous navigation measured 12px ink height; fraction 11px; shared bottom row y=20; slash does not protrude; footer update compacted independently to 10px CJK/9px digits, fixed calendar table columns, enlarged question mark, consistent calendar time baseline. 280 cross-Info partial updates and previous Settings/transport/gray/deep guards PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5 target compile/link PASS, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- Application 1,694,351 B (53%, unchanged versus previous typography version); app binary 1,694,656 B; static RAM 101,508 B (unchanged), 226,172 B available.
- Local build SHA256 3CC09504BBC5D3B222F8C40D66DAE1F6CCFA96C61EB30D3C5297CF45BDE4E700. No flash or device access.

Physical-device legibility, actual iPhone synchronization and refresh latency remain to be tested. Synthetic examples only; no private data uploaded.
