# Bounded experimental oxygen reference, daily candidate

The common engineering conversion is `1.5958 R^2 - 34.6597 R + 110.7421`,
an intercept adjustment to the merchant example. It is **not** a medical
SpO2 calibration. Only displayed milliratio 406 through 440 inclusive is
supported by the small normal-range fingertip comparison. Outside this
interval the percentage is unavailable (not clipped, not extrapolated).
No individual comparison readings, raw waveforms, identifiers or logs
are stored in this repository.

## Actual staged daily path

- Manual Health Start uses the previously exercised low-current fingertip
  precision acquisition: both LEDs 7.6mA (0x26), 4096nA ADC (0x2b),
  411us pulse, 200Hz physical rate, FIFO average 4 (0x40; 50 output
  pairs/s). The source of R for a percentage is an independent original
  red/IR optical window with consistent phase, amplitude, motion, beat-by-beat
  AC/DC and spectral-ratio agreement; a merely valid HR or spectral R alone
  is insufficient. Exact matching acquisition readback is required.
- The interim bounded wrist estimate uses the previously exercised
  low-range estimator with 4.8mA (0x18), 2048nA (0x0b), 200Hz / average 4.
  It is **not D8b**. A passing coarse HR estimate is independent of the
  reference. A separate strict optical estimator on the same original
  paired window must agree with its HR within 8 BPM, pass a tighter motion
  test and pass beat consistency before it can provide R. No modified or
  normalized motion-correction signal is used for oxygen. A compatible
  R only permits display of an **uncalibrated wrist reference**, never a
  calibrated wrist result. If this additional path fails the HR result
  can remain valid without R or percentage.
- The existing physical-input start, 20s manual / 14s wrist time limits,
  shared sensor-owner/resource guards, readback and verified shutdown,
  and non-medical display guards remain. Background is still opt-in and
  is never enabled by this change. The existing minute slot scheduler
  remains; precise D8b quarter prewake is not integrated.
- The RTC journal now holds wrist results only, including HR-only results.
  A newer HR-only result clears the old optical R. Older journal magic is
  not reused because it previously had different semantics. Manual finger
  measurements may verify the opt-in prerequisite but do not enter the
  wrist cache. The usual freshness/expiry/time-rollback checks remain.
- The Health page labels either experimental result “仅供参考” and displays
  its R diagnostic. Internal wrist/finger provenance is retained. Missing/out-of-range R displays "--". The stock and
  rounded faces display the reference as plain digits in the existing oxygen
  slot as requested, not a new slot or a changed medical-valid flag. The
  Health page continues to explicitly identify the reference. Other faces
  are unchanged.
  `spo2Valid` and `spo2Pct` are never asserted for an experimental
  reference, and no reference is used for any medical/safety decisions.

## Not activated

The D8b event-density and quarter-schedule ports remain research pieces.
The optional `health/daily_d8b/wrist_reference.hpp` interface accepts
a D8b result plus preserved original physical window and stricter motion
evidence from that same interval, only with confirmed configuration and
shutdown. It is regression-tested but not called by the daily firmware;
do not assume D8b motion preprocessing or quarter alignment is complete.

## Verification

Use the existing pinned base/MiteOS/GFX stage and
`python3 handoff/v013/stage_v013.py --base ... --mite ... --gfx ... --work ... --daily`,
then `bash handoff/v013/tests/run_daily_host.sh BASE STAGE`.
Synthetic host tests cover the matching finger and raw wrist reference,
HR-only wrist, out-of-range R, nonmatching diagnostic profiles, failure,
motion, result freshness, journal restart/expiry, actual Health and
stock/rounded renderers and the inactive D8b adapter. This is not medical
validation. Real target compilation and device acceptance are required
before any device deployment. No flash, device interaction or merge is
performed by this code change.
