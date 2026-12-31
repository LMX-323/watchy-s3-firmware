# Watchy-S3 information UI D — host/target verification

Base: 1b4cb2574dce3d95899ed14d048ea1aaed9354a8
Base tree: 23a880f14a4883984fddc203c2dc1ac3debbe439
Pinned MiteOS/GFX dependencies unchanged; clean stage canonical manifest: 112 files, 2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851.

- Clean stage (all five runtime flags): PASS; source-to-stage check: PASS.
- Host C++ renderer and navigation: 27 synthetic frames, zero forbidden operations, static missing glyphs or clipped pixels; physical-key navigation model and active-health/locked-state projection: PASS.
- D67 mock SPI: 280 full-area Information-family updates via partial waveform 0xfc; forced erase, home/app transitions, invalid IDs, disabled partial: PASS. Existing Settings, transport, page-aware, gray, deep-sleep, BUSY fault tests: PASS.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5: actual clean-stage target compile and link PASS; ESP32-S3, HWCDC, DIO, 16MB, app3M_fat9M_16MB, PSRAM disabled. Application 1,611,103 B; binary 1,611,408 B. Global RAM 101,508 B (same as baseline); toolchain reported 226,172 B remaining.
- Local build SHA256 E8CA722ACFEB8734463B412CE18083B9849A5B00B5CE776CD503EE9B796C0C62. Never flashed, no changes to partition table, bootloader settings, or peripheral safety. Local previous path-based link failure was resolved with a temporary ASCII drive mapping.

Hardware follow-up (not completed): compile independently; only after owner authorization flash app0, verify dual read-back/protected regions. Check entry/exit full, weather↔calendar↔location and internal page partial with retained mono baseline; validate no extra count/time/area full; test disabling partial, privacy revoke/expiry after visiting multiple info pages, grayscale transition and deep wake. Check actual iPhone data and all four physical buttons. All screenshot data was synthetic; do not upload personal calendar, weather or location logs.
