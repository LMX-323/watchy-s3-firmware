# BMA422 native daily step counting (experimental device-validated path)

The board's verified I2C target is 0x19, chip ID 0x12, not BMA423's
0x13. The specific BMA422 1.3.0 feature stream is 6144 bytes, configuration ID
0x04cd and initialized feature RAM base half-word 0x100. The original source
can be obtained from Sony's Open Source Code Distribution for NW-A105 and
related Walkman models ([Sony official distribution](https://oss.sony.net/Products/Linux/Audio/NW-A105.html)).
A [pinned source mirror](https://github.com/97lily/2019_android_walkman/blob/1b316da17a6f4c50511f46498de0a16dd53231d9/kernel_imx/drivers/input/misc/bma422/bma422.c)
contains the matching `bma422_config_file[]`. The Bosch header describes
use for application development with Bosch products; this repository does
**not** redistribute the stream or claim redistribution rights.

Stage locally using the standard pinned dependencies plus
`--daily --native422-blob /path/to/authorized-local-input.bin`
(or an existing original C/diagnostic header with the named Config[] array).
The stager verifies size, SHA-256
`fc4839cc3708fe0342c1890f656fdcaeb563bb1e92b9b3210bf34bde3837dd39`
and CRC32 0x69DBBDC0 and creates a build-directory-only ignored header.
A mismatch fails staging. Do not commit/share that header, local firmware
containing the stream, or private hardware logs. A build without the optional
input remains the existing legacy experimental software path; the two
counting paths cannot run together.

The native build defaults to enabled once a valid timestamp and sufficient
battery evidence are available; no software count fallback. It initializes
verified device configuration once (100 Hz, AVG4 continuous 0xa8, ±2 g; no
unverified APS change), reads cumulative 0x1e..0x21 at existing minute
wake/render, and preserves feature memory through ordinary ESP32 deep
sleep. No extra wake source, GPIO or periodic CPU sampling. The UTC+8 local
day boundary establishes a logical new baseline without resetting sensor.
The interval that spans a day boundary cannot be divided without additional
sampling; it is omitted, and incomplete coverage can be marked approximate.
Clock invalidity, counter discontinuity, failed initialization and low power
do not generate inferred steps. RTC metadata contains a checksum and saved
original register state, allowing verified rollback after intentional stop or
interrupted setup; it writes neither flash/NVS nor TF.

PPG borrows read-only acceleration data from the existing native sensor,
decoding ±2g correctly; no configure/reset/disable of a healthy native
counter is performed. If native counting is off, existing bounded raw-motion
ownership remains available only for PPG, not software step accumulation.
A transient stale battery cache at a minute wake does not disable active
counting; absent sufficient power evidence is bounded to five minutes, and
known low power requests immediate bounded shutdown (after the PPG borrow is
released if one is still active).

The existing `STEP STATUS` identifies the native method and its active state.
`STEP ON` / `STEP OFF` control native counting; legacy “BG” commands map to
enable/disable and do not schedule any supplementary sampler.
First start mid-day has partial coverage until a safe next day baseline.
Validate on the actual device: check power off/on, valid time, steps update
only with ordinary minute refresh, no PPG motion ownership conflict, 100
hand-counted steps awake and asleep, office false counts, and a local
midnight rollover (test without making false historical claims).
The independent hardware exercise established successful native counting
awake and through a bounded timer-only deep sleep; it is not proof of
whole-day accuracy, temperature behavior, all wrist gait patterns, battery
current, or uninterrupted multi-day retention.

Host simulation:
`bash handoff/v013/tests/test_native422_daily.sh <ordinary-generated-daily-stage>`
uses fake feature bytes on a fake bus, exercising init, deep continuity,
counter read cadence, PPG borrowing, midnight baseline, rollback, power/clock
gates and wrap. Separately, actual build staging verifies the local input
identity without committing it.
