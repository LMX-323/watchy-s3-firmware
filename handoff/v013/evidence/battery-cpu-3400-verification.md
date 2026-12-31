# Offline CPU battery and 3400 mV candidate verification

Base: PR12 508b29f3e6d6ec5bd92a3dda45ec00fe28cc4ca6. No device, flash, USB, TF or physical measurements. Production gates remained locked; no calibrated voltages or cutoff proof supplied.

- Actual all-dependency staging both profiles, manifest 112 files 2f0cfb91f4a607ce8b14bc5111140759722bd12f4c6d4ac3cff700eca9c6a851.
- Arduino CLI 1.3.1 / ESP32 core 3.3.5, FQBN esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio.
- CPU: --battery-log --battery-cpu-test. App 830135 bytes (26%), static RAM 54760, remaining 272920. App binary 830448 bytes, SHA-256 104f331b51ebd736b0146edeb44bf7dcc8753aa8b45c2585f8abd3a20477569e.
- Full candidate: --battery-log --battery-persist --battery-full --battery-cutoff-3400. App 846615 bytes (26%), static RAM 54848, remaining 272832. App binary 846928 bytes, SHA-256 54e063ce06df951aff4f801b4d37031ac4be89a82ecc32f95bb3ae8ad89b1984.
- MinGW C++17 strict warnings passed new CPU default locks and simulated proof gates, first sample/start/3401/3400/rail/USB/guard/clock/manual/deadline/cadence and RTC no-auto-resume. Full 3400 default locks and boundary test passed. Existing RTC log (1572B), 3200 candidate, full/terminal, battery runtime, USB guard and trend tests passed. Python CSV analyzer accepts distinct cpu-test one-minute profile, rejects mixed or invalid interval; old valid/rail, third-point and partial integration checks passed. Legacy TF auth host test was NOT rerun to completion because this Windows environment needs its existing POSIX mkdir/fsync compatibility shim. No changes to TF lifecycle or storage authorization. 
- Checked actual staged glyph tables: all fixed labels present; heading 144px total, longest one-line small status 96px, no static horizontal width issue. Actual physical display, thermal/current behavior, ADC calibration and hardware protection remain unverified.
- CPU busy ALU slice up to 2ms and normal 5ms loop delay (~28.6% theoretical upper fraction of compute slices before other overhead; continuously awake, no current estimate). Run only with bounded supervised firmware and actual evidence. Full preset is not a hardware-protection proof; current TF FAT lifecycle lock continues to prevent real file writing.

The built binaries are not distributed in this PR; independent build/review required before any separately authorized flashing. 
