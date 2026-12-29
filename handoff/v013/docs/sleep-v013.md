# v0.13 RTC continuity and sleep preference (candidate)

## What changed

The native USB serial command `T<UTC epoch>` establishes time. The
ESP-IDF RTC+high-resolution time source continues counting through deep sleep
and ordinarily through software/watchdog reset when power remains supplied.
The IDF reference explicitly excludes power-on reset:
https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/api-reference/system/system_time.html

A separate 40-byte `RTC_NOINIT_ATTR` journal holds magic, version, CRC32,
flags (preference known, preferred ON, time known, safety lock), sleep
sequence, a recent observed wall-clock checkpoint, and the last explicit time
reference. It is sealed before sleep, at explicit reference/preference
changes, and approximately every five seconds of normal clock observation.
It writes RTC RAM only. The commit marker is invalidated before updating
and published last. Interrupted updates fail closed. The v0.12 single-use
sleep intention is still independently checked, so experimental frame
retention remains bound to a proven actual deep wake and valid sequence.
A v0.12 upgrade with no v0.13 journal intentionally requires initial sync.

On `ESP_RST_SW`, `ESP_RST_INT_WDT`, `ESP_RST_TASK_WDT`, or `ESP_RST_WDT`,
the firmware accepts the journal only if its CRC/layout and semantic flags
are valid, and trusts time only if the *actual* running SDK wall clock is in
the supported range (UTC 2025–2099), at least the last RTC checkpoint, and
has a valid reference. It never calls settimeofday using a retained epoch.
Deep wake additionally requires the verified timer/EXT1 wake intention and
matching sequence under the existing timing bounds. A power-on reset,
brownout, unknown reset, or corrupted record cannot manufacture a time or
preference. Other reset reasons (including panic/USB) presently fall back
to conservative safe OFF/unknown unless explicitly verified in a later
revision. Firmware detects rollback greater than or equal to one second
while running; subsecond jitter clamps forward.

Preference and current effective state are separate. Explicit SLEEP OFF
or a sustained MENU+BACK chord stores known OFF; explicit SLEEP ON stores
known ON and clears safety lock, even if time is pending, but cannot arm
sleep before valid time. Clock invalidation leaves the
preferred state intact but cannot sleep until trustworthy time returns.
Hardware failure (panel/render/wake setup/rejected sleep) locks sleep
without forgetting the user preference. Explicit SLEEP ON can clear the
lock after resolving the fault. Invalid deep-wake intention locks sleep
until explicit intervention. A pure warm reset with an invalid journal
defaults OFF/unknown and cannot be automatically enabled by a companion.

## USB maintenance / cold boot

`STATUS` retains old fields and appends:

- `pref_known=0/1 pref=0/1`: actual retained preference, with pref=0 if unknown.
- `sleep=0/1`: runtime armed (known ON, valid time, and no safety lock),
  NOT a guarantee of immediate sleep.
- `valid=0/1 time_source=none|explicit|rtc-warm|rtc-deep`: clock provenance.
  Both manual and host T are explicit UTC references.
- `blocked=...`: current/most recently checked barrier (USB, grace, key,
  page, stale frame, minute boundary, power/fault lock, unknown time/preference).
- `host_pref_eligible=0/1`: only actual power-on + unknown preference;
  companion restore still requires valid time when the command is processed.
- `reset`, `wake`, `ext1`, previous sleep intention and comparison fields
  remain for diagnosis rather than proof of precision.

The optional companion may obtain current UTC from a trusted PC clock,
then send T only as needed. `SLEEP HOST ON/OFF` is conditionally accepted
at execution time only when actual reset was power-on, preference is still
unknown and time is valid. It must be driven by explicit user-approved
choice, never by guessing from a disconnected device or overwriting a
retained OFF. Re-read STATUS following the command. After physical power
loss with no USB host/other reference, time is unknown, permitted sleep is
OFF, and the firmware cannot magically restore either time or preference.
The host must be attached and running the companion; no cloud clock or
external oscillator is assumed.

The original active USB/JTAG detection/20 s recent-host grace remains;
GPIO21 is not used, and a deep sleep USB insertion may wait for the next
timer/key wake. A timed maintenance activity (default 60 s, max 300 s) defers sleep without
altering preference, even with other UI activity. STATUS includes
`maintenance_ms`, `checkpoint_us`, and `reset_label` for diagnostics. Four keys remain available awake; only verified RTC
GPIO7/6/0 are EXT1 sources, GPIO45 awake-only. MENU/BACK navigation waits
160 ms *after* normal 40 ms debounce: either key followed by the second
within the arbitration interval cancels the single event, including a
latched wake key. Holding both for 1.2 s explicitly disables sleep. A second
key pressed after the finite arbitration window cannot undo navigation
already delivered; still triggers maintenance OFF on a sustained hold.
No new displays/popups or repeated wake dispatches are introduced here.

## Storage and rollback

There is no new persistent flash storage in this candidate. No NVS write,
no partition changes, no external RTC or TF cards, no power rail/PSRAM
change. A permanent preference without maintaining power would need
separate safe storage (e.g. locally verified existing writable application
partition or removable storage plus explicit policy), a documented exact
address/ownership, backup/restore verification, and permission before first
write. Do not guess at available OEM flash space. Rollback to v0.12 or OEM
is unchanged; ephemeral RTC data can be discarded.

## Checks

Host C++ tests cover CRC/layout, allowed warm/deep vs unsafe/power resets,
invalid or rollback clock, explicit OFF and unknown preference, host time
reference and safety lock fixtures, wake one-shot/short taps/debounce/
staggered chords, cold held keys, millis wrap, current-minute frame and
USB/key/grace barriers. Compile and execute:
```
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pedantic tests/test_sleep.cpp -o /tmp/test-sleep && /tmp/test-sleep
```
UBSan verified this same portable policy. Host tests cannot prove RTC RAM
retention through the exact board's reset path, native USB detection, or
clock drift.

Local testing after validated app-only flash:
1. Register valid UTC once and explicitly SLEEP ON. Capture STATUS with
   independent PC UTC and compare. Perform software reset and a real
   watchdog reset (not power cycle). After USB re-enumeration, read STATUS
   without sending T or SLEEP commands; require valid/rtc-warm, known ON,
   monotonic epoch and bounded measured external offset. Verify wake reason.
2. Keep connected past grace, verify no sleep; detach and verify next
   minute timer and RTC wake keys. Repeat known OFF before software and
   watchdog reset; require OFF even after valid clock.
3. Verify invalid RTC and complete battery/USB removal separately (if safe
   and feasible), no host reference: unknown clock and OFF. Reconnect host,
   automatic T, only user-approved conditional preference restore. Verify
   sync works without reflash, and no old epoch is reused. Check brownout/
   unknown resets are safe, not a source of false time (do not deliberately
   abuse supply if unsafe).
4. Press MENU/BACK within the arbitration interval and hold 1.2s, verify
   no page transition and OFF; verify ordinary short MENU/BACK taps, GPIO0
   boot behavior, GPIO45 awake-only. Measure independent 10/60min drift,
   midnight, and power with instrument. Record actual reset types.
5. Verify USB auto-download and previous verified flash/partition backup
   checks; preserve OEM/NVS. A successful build alone is not real-board
   acceptance.
