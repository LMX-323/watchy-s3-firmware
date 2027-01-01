# Integrated daily build: empirical battery estimate and face preview

Use the existing pinned base/MiteOS/GFX staging inputs with
stage_v013.py --daily (integrated face, BLE, Wi-Fi, steps, health, weather/iPhone
information, timing and media). --daily --ppg-capture is diagnostic-only and
never enables automatic raw PPG capture. The ordinary minimal build remains
available without --daily. No vendor files or partition table are changed.

## Battery

The piecewise ADC-pin table is a **remaining usable-runtime estimate** derived
from one constant-awake discharge run, not calibrated cell SOC. Table knots
above the ADC rail were extrapolated; the raw log, timestamps and device
identifiers are not included here. The 100% value at consistent verified raw
clipping is a requested UI convention, not a physical full-charge claim.

- ADC must be stable; in the upper empirical range a second batch of nine
  raw codes checks clipping. Stable rail displays 100%, mixed/invalid rail
  stays unknown. The first resolved observation can be roughly 82%.
- Existing measured voltage/safety bands, GPIO46 input-only, USB and charging
  guards are independent from the percentage. Display-only saturation does
  not itself authorize optional high-power operations.
- The 2800 mV ADC reserve endpoint shows 0% and inhibits existing optional
  sensor/media start guards when the old measurement-quality path confirms
  the band. It is **not** a verified cell voltage cutoff or physical power
  switch. Do not infer a safe absolute cell voltage without divider and
  battery protection validation. No new forced shutdown or high load.
- Standard once-per-minute sampling, guarded upper-range conversions only,
  no new wake source; no NVS, no persistent TF writes, no inferred charging
  polarity. Existing 32-byte journal allocation uses a new schema, validates
  independently tagged percentage and safety bands, and rejects old data.
- Home stock/round/7SEG black and light display a single continuous battery fill proportional to the estimate, without
  numeric text; game faces preserve their style and use the same continuous
  fill where a battery is present. Legacy band-only readings retain band display.
  Settings > Battery displays the exact estimate and the measurement status.
  Original Basic and Starry time-focused faces remain intentionally minimal.

## Table face picker

While Home is awake and ready, hold the physical left-upper BACK (GPIO6) button for roughly 0.8 s
(650 ms after the existing debounce/chord arbitration). Short press keeps
the notification shortcut, and right-lower PWR is not intercepted.
Right-upper selects the previous face, right-lower the next, left-lower
applies, left-upper cancels to the original Home. The ordinary short press
is deferred until release. Preview has no new legends and the original
preference is not written until a physically acknowledged selection is
applied. The entry toast "表盘切换" and centered Chinese "已应用" toast is visible for at least one
second after the actual frame ACK; the next frame clears each.
Both use the normal face partial refresh when enabled; grayscale/full-only
settings retain the existing safety interlock. An uncommitted
preview times out after 30 s or cancels on unsafe states, alarms, or USB
mutating commands. The existing gray/partial refresh interlock is preserved,
and switching faces uses the existing full refresh when display mode changes.
GPIO45 is not an RTC key; it cannot itself wake the board from deep sleep.

## Merge scope and remaining validation

PR18 incorporates 11 optional faces, the timer/countdown/stopwatch/alarm,
TF WAV playlist/PC rename and recorder UI, key latency, BLE reconnection,
privacy/fault reporting and these new daily changes. PR1/2/3 and 15/16
were incorporated into previous main revisions; do not replay stale branches.
PR12 is an independent calibration firmware and is NOT included.
Default off/unverified recorder, TF playback and motor hardware interlocks
remain locked. Sensor readings, SpO2 calibration, actual audio hardware and
notification reliability require independent real-device acceptance. No
battery protection is proved by this single experiment. No hardware
operation or flash was performed by the source integration itself; separate
user-authorized device installation uses the app-only verified readback path.

## Previous 4ce3927 target compile

Arduino CLI 1.3.1 / ESP32 Arduino core 3.3.5; esp32:esp32:esp32s3 USBMode=hwcdc,
CDCOnBoot=cdc, FlashSize=16M, PartitionScheme=app3M_fat9M_16MB,
PSRAM=disabled, FlashMode=dio. If flashing later, verify device identity,
app0 0x10000 / 0x300000 and backup/readback; no full-chip erase.

| Mode | Program bytes | Static RAM bytes | App SHA256 |
|---|---:|---:|---|
| --daily (continuous battery fill) | 1768319 | 107540 | 4062a6aa255337ba44c46385a6729c426dfaffec1dbd240380311c1356859cbb |
| minimal default (previous 46393a5) | 937111 | 54712 | 0d86c4ddddd5ea44c3ed542c8ee562cc8ad638b1afdd0f7d215e585656b46b31 |
| --daily --ppg-capture (previous 46393a5) | 1772135 | 133196 | cce44af5b5c414c3f2201859168b1f2fd288a68d33182e75f6daad023e6581d6 |

Baseline host regression: 11 face rendering; 8 localized faces across 1440 minutes and
366 dates, previous 1440/366 stock/round; Settings 1038 frames, all existing
real UI render regressions, 7 combined stage checks, 3 diagnostic checks,
77 continuous-fill/toast face combinations with exact overlay bounds, 5 Settings
percentage states, all empirical knots and monotonicity, saturation/USB/RTC/
negative tests, long-hold/short-tap/reverse-wrap/cancel/ACK/toast/timeout.
Private source manifest remained 112 files. No raw health or battery logs.
