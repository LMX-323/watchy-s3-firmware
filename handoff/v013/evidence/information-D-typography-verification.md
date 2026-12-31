# PR17 final compact typography follow-up — 200×200 source renderer and ESP32-S3

Previous PR17 commit: d8bfd76fa4b1dbd894b64468afec2db77b1e82db.
- Clean all-runtime staging PASS, pinned dependency manifest remains 112 files (2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851).
- Native 16/28px CJK subsets (199/200 including question mark), 48px temperature digits (11 glyphs), optical small footer/header (20 glyphs, 13px Chinese/16px Latin/12px slash, measured 12px ink height). Font provenance and SIL OFL 1.1 supplied. No full TTF or global font-map change. Generated bitmap file SHA256 65475FA6D5B175FC228DDA0FBC0925A103FEFFEB1557515FE04A3635FE21B13D.
- 27 source-rendered synthetic frames PASS: no clips, missing static glyphs or forbidden calls. Temperature right edge 138, unit at upper right and text at lower right; weather title, page fraction, Home/Previous navigation and update timestamp all measured 12px ink height; top row ink y=9..20; slash does not protrude, fixed calendar table columns, enlarged question mark, consistent calendar time baseline. 280 cross-Info partial updates and previous Settings/transport/gray/deep guards PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5 target compile/link PASS, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- Application 1,693,999 B (53%, -48 B versus previous typography version); app binary 1,694,304 B; static RAM 101,508 B (unchanged), 226,172 B available.
- Local build SHA256 57A0B61E7AFE63A716322E2F5ECDF707C8DA5CB5E4F6666996F41376D790E840. No flash or device access.

Physical-device legibility, actual iPhone synchronization and refresh latency remain to be tested. Synthetic examples only; no private data uploaded.
