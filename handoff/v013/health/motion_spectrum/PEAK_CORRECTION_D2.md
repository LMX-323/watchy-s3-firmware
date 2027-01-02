# Experimental D2: correction then optical-only HR candidate recognition

D1 and earlier experiments remain unchanged. This is a Python reference
implementation for offline analysis only, not a firmware build or a clinical
measurement. It does not change acquisition, LED settings, contact validation,
shutdown protections, or actual device code.

## Separation of HR and oxygen R

Raw red and IR samples remain untouched, including values, dtype, time order,
and length. HR correction operates on a separate floating-point copy. The
existing oxygen-ratio computation must continue to receive its original raw
input with its existing calibration and quality policy. If exactly the same
inputs reach the original deterministic algorithm, R is unchanged; individual
AC/DC values computed on corrected signals are NOT necessarily invariant.
Do not use HR-corrected signals to estimate R or SpO2, and do not report oxygen
percent from uncalibrated wrist measurements. The regression checks 168 raw
arrays byte for byte and independently compares an illustrative raw AC/DC RMS
ratio before and after HR analysis. This is input invariance, not a claim of
blood oxygen accuracy.

## Correction

Use the same validated, contiguous time-aligned input contract as D1. Fit
linear, quadratic and cross-axis accelerometer features, plus jerk, absolute
dynamic acceleration and short lags as candidate motion models. Overlapping
held-out blocks are tapered and blended to avoid abrupt model boundaries.
Compare global and local robust ridge models, each at two regularization
levels, using exclusively held-out optical residual energy. Use only models
that improve energy; avoid a channel subtraction that does not help.
A weaker regularization option resolves residual leakage from pure synthetic
motion without adding an after-correction motion veto.

## Optical-only stage

Only the corrected optical copy reaches optical_peaks; XYZ is not passed in.
No acceleration-frequency overlap, motion-harmonic or secondary motion veto,
and no separate half-window hard gate. Identify observed dual-channel peaks from
bounded local amplitude normalization, requiring basic raw residual amplitude,
local shape, consistent timing, and one optical periodicity score. Allow removal
of false peaks, never insert missing beats. Reject bad contact/invalid timing
in the caller, no invented or interpolated optical samples. Confidence label
higher/weak is an optical support description only, not validated accuracy.

## Synthetic evaluation

Same original fixed-seed 84 positive inputs and 84 basic negatives as D1.
30/42 medium/high modeled-motion positives within 8 BPM vs 24/42 D1;
67/84 full set, no wrong accepted positives. All 84 basic negatives rejected
including the exact motion-only and coincident-frequency negatives.
Additional harder counterexamples: nonlinear pure motion 0/20, impulses
1/20, colored correlated noise 10/20, period+step changes 8/20 loose candidates;
all 19 of these are weak optical support. Periodic pressure-only signals
indistinguishable from plausible pulse (without observed accelerometer motion)
20/20 loose candidates, all higher support. These demonstrate the substantial
risk of removing conservative checks. They are not true heart measurements.
Do not ship the loose candidate estimator as reliable HR: independent
simultaneous reference HR and representative artifact data are still needed.

Run test_wrist_peak_correction_d2.py and test_adversarial_d2.py with NumPy/SciPy.
No private logs, personal data, or private replay output in this source branch.
