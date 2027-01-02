# Experimental D: motion-corrected peak train (host research only)

This is a separate, disabled experiment. A/B/C remain unchanged. It is not an
ESP32 firmware implementation or clinically validated HR algorithm. Nothing in
this directory enables PPG, changes the sample settings, or bypasses stop/lock
checks. Do not enable background output using this experiment before independent
simultaneous reference verification. SpO2 is not estimated.

## Input contract

Use exactly one real contiguous optical window. The caller must validate
contact, complete/log integrity, valid timestamps, no warmup or flush, constant
ADC config, no discontinuities or dropped sequence numbers, and confirmed sensor
shutdown. A motion-gate reset by itself is allowed in this *offline* selection.
Only XYZ is linearly aligned to the PPG timestamps; split runs if acceleration
brackets exceed 60 ms. Never interpolate, stitch or manufacture optical points.
Input 300–1024 rows, 47–53 Hz effective. Select the longest raw valid run by
length, not by estimated pulse rate. Only feed actual wrist data.

```python
from wrist_peak_correction import analyze
result = analyze(optical_red_ir_counts, aligned_xyz_mg, actual_rate_hz)
```

Requires NumPy and SciPy. `candidate_bpm` is an observed candidate, not a
measurement; `valid` means the experimental algorithm gates passed, not true
HR. `bpm` is coarse rounded to 5 BPM. Even algorithm passes remain offline
until a reference test. Peaks are indices in the original contiguous window.

## Approach

- Validate contact and baseline changes independently of motion.
- Bandpass optical AC/DC and three axes; use dynamic acceleration magnitude,
  quadratic and cross-axis terms (to capture motion harmonics), short delays,
  robust ridge fitting, and five contiguous held-out blocks.
- Only subtract predictions if held-out optical energy falls; cap corrections.
  If subtraction does not help, retain original bandpass waveform.
- Local robust scale, fixed minimum and bounded tanh compression avoid large
  peaks suppressing small ones. Raw optical prominence remains required.
- Match peaks in both channels (within 100 ms) with local shape agreement.
  Build longest periodic train from real observed peak intervals and allow
  discarding a false peak; never insert peaks or bridge missing samples.
- Reject ambiguous trains, motion overlap and harmonics, weak amplitude and
  spectral support, inconsistent cycle morphology, half-window spectra and
  autocorrelation. No prior BPM assumptions or forced default.

## Regression

Run `python test_wrist_peak_correction.py` and
`python test_adversarial_research.py`. Fixed seeded synthetic cases: 63/84
signal+motion cases passed within 8 BPM, zero wrong accepted; 84/84 basic
negatives rejected. Nonlinear pure motion, random impulses, correlated colored
noise and changing-period+step negatives each 20/20 rejected. Synthetic
pressure-only oscillation intentionally mimics a pulse without a corresponding
accelerometer signal: 19/20 passed. This is an important unidentifiability
counterexample, not a calibrated prediction. The tests reject readily
observable artifacts, not all unobservable pressure or contact modulation.

A C++ port is not ready until the chosen signal processing improves independent
reference-measured wrist motion data; no modification to the installed firmware.
No raw personal recordings or replay outputs belong in the public repository.
