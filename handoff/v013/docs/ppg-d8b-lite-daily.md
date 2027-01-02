# D8B-lite daily integration candidate

The normal `--daily` stage enables `WATCHY_PPG_D8B_LITE=1`, copies only
required portable student headers, and replaces the old bounded wrist estimator
with the Q11/int16 student. Diagnostic/non-daily builds without that flag keep
their old research paths; the production background path never silently falls
back. See `health/d8b_lite/README.md` for non-clinical benchmark evidence and
limits. Fixed-point int8 alternatives remain research only.

## Sampling and independent reference

- Same register-readback-proven wrist profile: MAX30102 2048 nA (0x0b), FIFO
  4x averaging at 200 physical SPS (0x40), 411 us, 4.8 mA red/IR (0x18 each).
- **500 continuous admitted original pairs** (~10 seconds effective 50Hz).
  Warm-up is approximately 2 seconds; total hardware session retains a hard
  14-second deadline. The 500-pair window preserves the existing independent
  raw-optical R proof and finger estimator; it is not a 14-second optical
  recording. No repeated gain change or retry for a failed wrist attempt.
- Estimate effective conversion period from FIFO ordinal / actual drain timing
  anchors. Reject bad count/time consistency and 47–53Hz outside range; use a
  50Hz HR-only grid with interpolation solely between real contiguous optical
  pairs. Actual BMA XYZ observations are time-bracketed; never extrapolate or
  bridge a >60ms motion gap. A small unbracketed edge is discarded for HR only.
- Hard contact/range, FIFO, ambient, timing, impossible movement / missing
  accelerometer and verified sensor stop gates remain. Plausible motion is
  a soft input of D8B-lite, not the old stationary HR veto. Optical and
  motion owners must both confirm shutdown/restore before CPU computation.
- Optional R requires independently accepted original 500-pair red/IR window,
  no trimmed motion edges or selected contact subwindow, old stricter
  independent motion/optical evidence and coherent physiological candidate.
  Corrected/resampled traces never feed R. Existing range-limited nonmedical
  oxygen reference and `spo2Valid=false` remain, including HR-only clearing.
- Manual finger measurement and raw R quality profile unchanged. Working
  raw/normalized buffers are scrubbed after terminal processing. No waveforms,
  health data exports, model-calibration assumptions or device IDs added.

## Scheduling / power

The existing manual proof + explicit user background-on, USB guard, battery
guard and owner arbitration gates remain. Available daily interval is OFF or
15 minutes. Verified minute-sleep timer is moved to exactly 20 seconds before
the next quarter only from its preceding minute; it replaces that minute
timer target rather than adding a wake source or a second e-paper frame.
Verified timer prewake can defer only the initial Home frame to that specific
quarter, never a user key, privacy erase, fault or USB activity. Start within
q−20..q−15 inclusive; readiness polling within that window is not a retry.
A denied or late slot consumes once without catch-up. If already awake, use
acknowledged Home frame; resource conflict/cancel/failure abandons the slot.
The result is pending until the exact quarter, then the ordinary minute
refresh updates HR and conditional independent raw R together. It expires
after 30 minutes. Unknown/backwards time or corrupt/untrusted/warm reset
invalidates state. No pending/in-flight attempt may survive reboot; no extra
LED load for a missed slot; no hidden clinical interpretation.

## Acceptance

Host regressions include actual runtime fixed profile, synthetic quiet
and moving optical/XYZ, strict no-reference-on-motion, original finger
precision path, flat/no-contact/FIFO/missing-motion/ambient/stop/cancel,
measured 50.899Hz FIFO-grid interpolation, edge trim and unbracketed rejection,
corrupt raw pair proof, exact quarter publication, late skip, expiry, clock
rollback, trusted RTC and verified early timer target. Synthetic outputs are
not real accuracy validation. Expected incremental static allocation is
15,300-byte acquisition + 42,864-byte student workspace; actual ESP32 ABI,
link map, available BLE heap/stack, light-off compute latency, measured
power, and physical sampling timing are pending local target acceptance.
No PSRAM requirement or dynamic student allocation. Target should demonstrate
the entire session fits the quarter slot even with actual contention, and
safe denial rather than late publication. Use ordinary user operation and
reference devices if evaluating accuracy; do not induce hypoxia.

Serial aggregate `PPG ALGORITHM` identifies the actual daily algorithm;
`PPG D8B` reports reason, aligned count, inferred measured SPS, and quarter
state only. Existing status/diagnostic gates and nonclinical labels remain.
