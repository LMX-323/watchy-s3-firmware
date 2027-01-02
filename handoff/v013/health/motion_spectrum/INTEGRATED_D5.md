# D5 integrated motion/shape weighting research experiment

Offline only. No device, sensor parameters, firmware, calorie/SpO2 algorithms,
raw R values, or medical outputs changed. Previous experiments retained.
A "candidate" is a signal statistic, not verified physiological HR. The
higher/weak labels describe optical support only; they are not medically
validated confidence probabilities.

## Integration

D2 corrects the HR-only copy; D3 uses observed peaks with soft timing and
shape matching; D4 fits single-shoulder versus two-bump models for fractional
peak count. D5 derives continuous local reliability from corrected residual
correlation with aligned motion features and optical dual-channel coherence.
Do not hard-discard samples based on accelerometer amplitude or a coincident
motion frequency. Weight peak-graph edges and count/time intervals consistently:
rate = 60 * sum(q * fractional_count) / sum(q * elapsed_time). Use an identical
quality-weighted denominator so lower motion reliability does not automatically
lower the rate. Real contact gaps, time validity, saturation and raw sample
integrity remain mandatory. D5b adds a guarded overlap hypothesis only if
multiple wide lobes show observed fractional overlap, a lower interval rate and
corroboration from independently detected peaks; label this weak. D5c tests
local-window corroboration but showed no development gain and is not promoted.

## Synthetic iterative evaluation

The seeded generator makes 36 development positive and 30 negative records,
then 48+36 independent records for validation seed 695103 and 48+36 for
validation seed 806311. Positive classes: regular, linear and nonlinear motion,
bursts, paired overlapping beats, variable weak/partially missing beats.
Negatives include motion-only, correlated noise, impulses, contact loss,
saturation, and pressure-only deliberately indistinguishable from pulses.
No personal traces, reference rates, or target-specific tuning. All 234 cases
generated programmatically, with waveform and motion variations. Basic data
invariance, weighted duration invariance and saturation unit checks pass.

Round 1: 108 coarse configs (motion weight, count blending, spacing and support)
on development only. Round 2: 60 fine configs. Locked base: strength 1.6,
blend 0, threshold .26, support .30. Zero direct blending was chosen by
development; count still provides an independent consistency measure/harmonic
hypothesis, not a forced average. First independent validation: D3 vs D5,
correct (within 8 BPM) 32 vs 31, wrong 13 vs 5, no candidate 3 vs 12,
candidate MAE 13.80 vs 7.68 BPM, observable negatives false 12/30 vs 3/30.

Round 3: 18 overlap-arbitration configs, selected gamma .45, min_bonus .24,
tolerance .14 on development only. Second independent validation D5 vs D5b:
correct 31 vs 34, wrong 8 vs 7, no candidate 9 vs 7, candidate MAE 11.54 vs
10.23 BPM, observable negatives false 5/30 vs 6/30, stronger false 0/30 both.
Overlapping class 0/8 to 3/8 correct. Pressure-only six of six candidates in
both validations despite no actual beats, so even apparently stronger optical
support can be false. This unobservable artifact is excluded from tunable
objective (but always separately reported). Round 4: nine local-window
parameter variants on development, no benefit; stopped rather than use
additional test data or overfit.

The 195 parameter configurations are development comparisons, not independent
samples: 108+60+18+9, tested across the same 66 development cases. Locked
independent suites total 168 generated records. Do not interpret the metrics
as clinical or real-watch accuracy. Candidate MAE only among emitted values;
always report correct/wrong/abstain counts. Source-only test scripts cache
synthetic features locally for reproducibility. Do not commit cache, personal
health data or replay outputs. Python/NumPy/SciPy prototype only; no target
compile or flash.

Run scripts with a fresh local output directory:
- python test_integrated_d5.py <dir>
- python test_integrated_d5b.py <dir>
- python test_integrated_d5c.py <dir>
- python test_d5_invariants.py

Firmware implementation remains deferred because of unvalidated real-wrist
performance and costly model fitting. A simultaneous independent HR reference
is needed for evaluation before enabling a real output.
