# Watchy-S3: physical picker, native iPhone CTS, shared music

Base daily main: `4ce3927f66bf32ab6f0a51c148bafa4af9114cae`.

## Watch face

Physical left-upper is BACK/GPIO6 (mask 2), short press keeps the existing
notification shortcut. Long press holds for 650 ms after debounce/chord
arbitration, then opens transparent preview. Left-lower MENU/GPIO7 (mask 1)
applies; left-upper cancels; right-upper/right-lower previous/next. Former
right-lower long interception removed; ordinary timer shortcut and PWR are
not replaced. Entry and application each use the same centered 92×38 overlay,
respectively `表盘切换` and `已应用`, with no other changed pixels. A one-second
visible hold begins after actual panel ACK, not key press, followed by a
clean redraw; no permanent legends. No new wake source. Gray/full-only
interlocks and maintenance chord are preserved.

## Battery icon

A live USB data-host connection draws a centered horizontal lightning mark in
the existing battery outline. It indicates external USB connection, not a
calibrated state-of-charge or measured charge current; a charge-only cable
without host detection remains unknown unless real charging state is known.
When unplugged but awaiting a valid sample, or when the estimate is invalid,
center three bold dots instead of the previous question mark. Valid estimated
percentage remains proportional bar fill, confirmed 0% remains empty. No
ADC algorithm, charging-polarity assumption, safety band, sampling period,
or wake source changed. Render tests verify USB precedence over estimates,
exact dot pixels and no changes outside the battery interior.

## Phone time

See [time_sync](../time_sync/README.md). Native iOS Current Time Service on
the encrypted ANCS link, read-only CTS discovery and current-time/timezone
validation. Automatic attempt on connection and every 30 minutes when safe.
No separate app/shortcut, no timestamps or phone identifiers logged, no
clock step during running timer/alarm/recorder/music or health tasks. If
CTS is not published by the phone or offset invalid, retain prior clock/USB
manual synchronization and continue normal notifications.

## Music

See [music](../music/README.md), [MP3](../music/mp3/README.md). One Music icon
in the app center, no separate TF capacity hub. Direct playlist screen with
an ACK-gated card mount; failed card/battery/sensor/radio gate is visible.
Validated board SDMMC slot 1 (CLK4/CMD3/D0=5) and previously exercised GPIO40
low card power; VFS initialization/deinitialization and missing card need
independent real-hardware acceptance. No auto-format, storage fallback or
unattended retry. Preserve the old legacy numeric directories and PC labels.
Shared standard Watch206 M3U8 `Playlists/*.m3u8`: UTF-8 relative paths,
32 named lists, 128 entries per list, original order and duplicates. New
watch-created playlist names are numeric M3U8 files. Safe UTF-8 paths and
bounded offsets; no full-card scan or duplicate audio files. PCM WAV and
MIT-0 dr_mp3 streaming (8–48 kHz mono/stereo -> 44.1kHz stereo), with the
existing conservative volume. Player code keeps the original safety locks,
10-minute cap, short I/O timeout, USB/known battery and sensor/radio guards.

**Daily remains `WATCHY_MUSIC_HW_VERIFIED=0`.** The separate explicit audio
validation configuration sets the macro to 1 only for supervised Codex
hardware acceptance. This is not shipping hardware certification. No device
operation, flash, TF writes or personal media included in this change.

## Build and tests

Arduino CLI 1.3.1 and ESP32 Arduino core 3.3.5. Stage with `--daily`, otherwise
same pinned inputs and FQBN `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=disabled,FlashMode=dio`.
The validation build adds `-DWATCHY_MUSIC_HW_VERIFIED=1` to the normal staged
compiler flags. No partition, NVS, charger, bootloader or private log changes.

Host regressions passed: existing 11 faces, 1440 time/366 date cases,
1038 settings frames, both popup overlays for 77 face/percentage states, USB bolt and centered unknown ellipsis,
button tap/hold/maintenance/exclusive/ACK/timeout, direct Music/128 track
render, M3U8 UTF-8 relative paths/BOM/CRLF/order/duplicates/I/O bounds, PC
shared list create/rename/dry run/no overwrite, PCM and MP3 stream tests (18
sample-rate/channel combinations, synthetic silent frames only), CTS UTC/DST
and asynchronous trust/reconnect/active-state guards, prior battery/steps/
weather/privacy/transport regressions.

Both actual target builds completed (normal daily and audio-validation):

| Mode | Program bytes | Static RAM | App binary bytes | SHA256 |
|---|---:|---:|---:|---|
| Daily (audio gate locked) | 1835767 | 119228 | 1836080 | 2397a36adf1ca6f61229e89a9f620507d73199688424f7241c3a6c12ab40a091 |
| Audio-validation gate | 1854651 | 119228 | 1854960 | a0a91b958c0432b58b9972bf3985637b4a1eb661bc92dd3438198ceda1581041 |

Static RAM leaves 208452 bytes per Arduino report; real minimum free heap
and transient playback load still require device measurements.

## Device acceptance, only after user permits

1. Keep known-good current app and protected partition bytes; app0 only at
   0x10000; verify identity, backup and double readback. No full-chip erase.
2. Test short left-upper notification, long left-upper entry, both popup
   duration from visible ACK, browse/apply/cancel in awake and deep wake;
   ensure right-lower PWR still functions as hardware and maintenance combo.
3. Pair iPhone using existing flow; Home idle, check clock source/status;
   disconnect/reconnect and verify ANCS/time coexist. Without iPhone CTS,
   notification link must still work and USB clock remains available.
4. With USB power, TF and known small harmless test WAV/MP3 in Music and
   Watch206 M3U8 with one duplicated, one Chinese-name and one missing track,
   verify direct playlist opening, order, 128-entry bounds, no duplicate
   storage, numeric creation only on confirmation, return and unmount. With
   no card and after removal, no auto-format/automatic retries; verify all
   keys and reboot after fail-safe lock. Avoid writing any personal files.
5. Separately, use audio-validation firmware only after explicit permission;
   test silence first and then synthetic short tone under direct supervision.
   Verify actual speaker, conservative volume, codec/PA/I2S shutoff, repeat
   cycles, minimum heap and CPU/I/O timing, USB detach/low-battery gate,
   card removal recovery. Keep normal unlock decision pending independently
   tested audio behavior; no automatic background playback.
