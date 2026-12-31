# PR17 typography follow-up — verified on 200x200 source renderer and ESP32-S3

Previous PR17 commit: bb2b1f3bab897068e21b875149864cef4b2afe93.
- Clean all-runtime staging PASS, pinned dependency manifest remains 112 files (2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851).
- Native 16px / 28px InfoD CJK subsets: 199 glyphs each, 5,724 + 18,963 bitmap bytes. Font provenance and SIL OFL 1.1 supplied. Existing Noto CJK numeral assets reused; no full TTF, no global font map change.
- 27 source-rendered synthetic frames PASS: no clips, missing static glyphs or forbidden calls. Geometry assertions cover weather number/condition common optical left edge, upper unit, raised empty weather mark, equal calendar time baselines, dashed separators and non-reversed page fraction. 280 cross-Info partial updates and previous Settings/transport/gray/deep guards PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5 target compile/link PASS, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- Application 1,691,903 B (53%, +80,800 B versus initial D PR candidate); app binary 1,692,208 B; static RAM 101,508 B (unchanged), 226,172 B available.
- Local build SHA256 283DDD620ECC46BEA71DAC083E27D6E67BDDC1ACB4B520A2B0336BFADD051948. No flash or device access.

Physical device test remains pending: display legibility, actual time/temperature and missing/long data, iPhone synchronization, key→ACK and Information-family refresh. No private data uploaded.
