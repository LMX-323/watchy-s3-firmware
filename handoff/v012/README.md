# Watchy-S3 v0.12 · device-return candidate

Source-only handoff for the owner's exact real-device v0.11 entry (previous private handoff commit 3f2e08e76037ef36bfe1c19c7d50714214097ebf). No real hardware was connected or flashed from Dot. A compile-only ESP32-S3 build and host regressions completed. The original source archive and existing local pinned upstream dependency checkouts are required, not republished here. No original-device dump, private data, third-party dependency checkout, ELF, BIN or merged flash image included.

## What changed
- Explicitly enabled MCU offline deep sleep, minute aligned RTC timer, GPIO7/6/0 EXT1 low wake, GPIO45 awake-only, held key debounce. Cold boot remains USB maintenance with time invalid until explicit sync. Physical MENU+BACK maintenance cancel and serial SLEEP OFF provide recovery. 
- Nonblocking D67 command/BUSY phases, bounded SPI chunks to reduce missed buttons. Default tested full command sequence, hibernation, BUSY timeout/fail-closed. Explicit experimental partial mode; rehydrate both full old/new memory banks and align affected bytes, periodic full.
- Separate optional across-deep-sleep partial test: 5028B RTC baseline guarded by current successful sleep sequence, deep reset, age and CRC. Cold, unknown age/invalid record, count limit or area threshold falls back to full. No fabricated physical image ack.
- All original UI/theme assets and physical peripheral lockouts preserved. Factory NVS wrap and PSRAM disabled remain. Actual RTC+HRT internal RC clock, no assumed 32k crystal.
- Cold default is FULL-only, SLEEP OFF. Stage controls are explicit and separated for safe validation.

## Apply to the local project
Do not overwrite the validated v0.11 sketch or images. Create a new candidate work root and a `Zhiyu` sketch under it; copy old known-working thirteen independent wrapper units from its `src` and the old staged dependency source tree, then overlay the four files under this handoff's `Zhiyu/`. Do not copy `original.ino.txt` to Arduino sketch. Verify frozen checksum list before compiling. Existing Arduino CLI 1.3.1 and ESP32 core 3.3.5 match the Dot build. Use original exact manifest (112 files), same include flags and NVS wrap. Existing local Windows short ASCII stage via subst may be reused.

Alternatively run this source-only script from a short path with no spaces:
```sh
python stage_v012.py --base /path/to/extracted/watchy-firmware --mite /path/to/MiteOS --gfx /path/to/Adafruit-GFX-Library --work /new/short/path --entry Zhiyu
```
It stops before the host-only patch, validates exact 112-file manifest, generates the thirteen wrappers and include_flags.txt. Use the following compile-only command with a new output path; SDK and dependency setup are not included (already held locally):
```sh
arduino-cli compile --jobs 6 --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio' \
 --build-property "compiler.cpp.extra_flags=$(cat /new/short/path/include_flags.txt)" \
 --build-property 'compiler.c.elf.extra_flags=-Wl,--wrap=nvs_flash_init' \
 --build-path /new/build/path /new/short/path/Zhiyu
```
Use the local build's own hash and compare source and configuration, not an assumption of bit-identical build across OS/date. **Only app-only, at verified original 0x10000 / 0x300000, after local safety checks and with existing verified rollback.** Partition template merely supplies capacity; never write bootloader, partition table, merged, NVS or whole flash.

## Validation 
- See evidence/target-build.txt (ESP32-S3 cross-build successful; actual linked RTC data and no PSRAM initialization).
- See evidence/host-tests.txt, evidence/baseline-host-tests.txt, evidence/ui-host-tests.txt. These are host/synthetic evidence only, not physical execution.
- See docs/ACCEPTANCE.md, docs/d67.md and docs/sleep.md for staged true-device procedure and what must be measured. Record display/electrical BUSY, physical key/wake, RTC drift against PC UTC, measured battery power separately. If any failure, stop that stage and retain USB maintenance / revert.
