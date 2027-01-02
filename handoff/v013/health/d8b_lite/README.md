# D8B-lite: bounded, quantitatively compared research student
**Not enabled in the Watchy daily firmware; not a medical algorithm.** The
source of truth for the teacher is frozen configuration B in
`../motion_spectrum/wrist_statistical_d8_frozen.py` and its exact portable port
`../daily_d8b`. This is structural distillation (not a neural network):
reduce the expensive search/robust regression while retaining observation,
shape and quality rules. The teacher itself may be wrong.

## What changed and why

1. D2: lock one 10-feature design (XYZ, magnitude, 6 quadratic/cross terms),
   instead of searching eight models and up to 68 regressors. Six overlapping
   held-out blocks and two robust ridge fits rather than up to 15 blocks and
   three fits. No optical target sample enters its own fit, no HR labels
   during correction. Keep frozen held-out gain selection, independent
   per-channel 3.5% gain minimum, prediction limiting and zero-gain reversion.
2. Quantize normalized motion regressors to signed int16 Q11 or wider if
   necessary, checked against representable range, never saturating a
   feature. Packed float32 Gram/Cholesky and recomputed residuals. Optional
   int8 Q5/Q6 ablation is not default.
3. D5: stream same seven filtered motion features/lags through rolling
   correlations; use float32 zero-phase SOS, Goertzel, unique AC lag products,
   exact Gaussian kernel. Keep 145 optical spectral/AC scores, reliability
   and morphology formulas.
4. Event stage: unchanged B .78 quality criteria, observed peaks, fractional
   shoulders and weighted exposure. Narrow to 700 samples at fixed 50 Hz,
   reuse working arrays and compute strength of symmetric patch pairs once.
5. Original data stays unchanged for the independent raw R proof. No HR
   motion-corrected or normalized signal goes to SpO2. No new RTC/wake
   source, no application UI, no device driver or clinical flags changed.

## Target resource estimate (not a target benchmark)

For n=700 the full D2 held-out model search requires 299,944,944 lower
triangular matrix accumulation terms; locked D2-lite uses 300,960, about
997x fewer for that operation. Other costs include RHS, Cholesky, robust
weights, filters, motion correlation, Goertzel/AC, event sorting and patch
scores. Estimated hot arithmetic is on the order of one to a few million
multiply-add equivalents plus sorts and elementary functions, not 300M
double operations. Real ESP32-S3 latency and power must be measured.

| Stage | Compact bounded host workspace |
|---|---:|
| Raw segment/normalization (including HR optical buffers) | 8,560 B |
| D2-lite Q11, incl. filters/solver | 28,704 B |
| D5-lite incl. output features | 12,600 B |
| Event density | 14,300 B |
| Separate corrected pair arrays | 5,600 B |
| Whole pipeline, with reused D2 vs D5+event storage (incl. alignment) | **42,864 B** |
| Whole host runner incl. five input float arrays (14,000 B) | **56,864 B** |

Full portable host runner is 218,300 B counting those same five input arrays;
comparison is 74.0% total RAM reduction, or 204,300 vs 42,864 B excluding
input arrays (79.0%). Stack, BLE runtime, driver buffers, linking and
ESP32 ABI usage still require measurement. No dynamic allocation is used by
student workspace; lifetime-managed placement construction reuses phase RAM.
Int8 variants use 21,704 B D2 workspace but change some output decisions; the
other stages also constrain maximum shared phase size. Keep Q11 as default.

## Results (frozen teacher vs selected student)

Synthetic selection and independent holdout details are in [MOTION_LITE.md](MOTION_LITE.md).
The independent synthetic holdout (78 windows) gives 71/78 decision agreement,
40 shared outputs of which 32 within 5 BPM. On 42 known-HR positive controls,
teacher good/wrong/abstain =17/14/11, student =18/9/15 at 8 BPM tolerance;
30 negative controls excluding separately ambiguous pressure waveforms give
9 versus 8 false outputs. Both accept all six pressure-only controls.
Conditional positive-label emitted MAE 14.22 vs 10.05 BPM; coverage differs,
so this does not prove teacher or student clinically accurate.

Component and integrated precision checks (not the same as teacher fidelity):
- Motion C++ Q11 versus unquantized float32 student: 168/168 exact model and
  emitted BPM/abstention; max corrected waveform difference 2.823e-5 ADC
  percent-DC, gain 9.019e-5.
- D5 compact vs frozen Python: 18 windows, maximum feature deviation 2.79e-5.
- Event stage compact vs full C++ on 20 prepared windows: identical output
  and event count; quality max 6e-8, statistical rate difference 0.
- Full compact C++ vs selected Python student on independent 36 synthetic
  windows: 36/36 exact BPM/abstention, 30/30 scoreable event counts match,
  max quality difference 0.000566; max statistical rate difference 0.053 BPM;
  host max 23.1 ms.
- Q5 int8 and Q6 int8 are optional ablations: 158/168 and 160/168 exact
  selected-model-plus-output respectively vs Q11; 3 and 2 altered accept/reject
  decisions. Not activated.

### Independent public MW-PPG-HR reference
DOI [10.6084/m9.figshare.30017974.v2](https://doi.org/10.6084/m9.figshare.30017974.v2).
Verified official MAT files S0--S4, development subjects S0/S1, held-out S2--S4.
Three fixed representative 14-second windows per phase (rest, wrist activity,
cycling, running) from each subject; no PPG quality selection. No data or
individual results are committed. See `public_windows.py` for the
deterministic timing, 100→50 Hz pairwise averaging, optical range scaling by
0.5, ECG label median and critical caveat that accelerometer ×5 is only an
approximate mg/count sensitivity scaling, not verified calibration.

| Public benchmark | Development (24 windows) | Independent holdout (36) |
|---|---:|---:|
| Both algorithms pass raw preparation | 13/24 | 23/36 |
| Teacher accepts | 3/24 | 1/36 |
| Student accepts | 3/24 | 1/36 |
| Acceptance/rejection agreement | 24/24 | 36/36 |
| Exact emitted BPM or both abstain | 23/24 | 36/36 |
| Mean absolute teacher/student difference, all statistical rates where both available | 8.60 (13 pairs) | 8.53 (23 pairs) BPM |
| Conditional MAE versus ECG on accepted teacher results | 13.56 BPM (3) | 0.78 BPM (1) |
| Conditional MAE versus ECG on accepted student results | 18.56 BPM (3) | 0.78 BPM (1) |
| Full portable C++ mean host time, prepared windows | 1053.4→19.32ms | 664.2→14.32ms |
| Full portable C++ max host time, prepared windows | 1573.1→33.4ms | 1522.3→24.6ms |

On the held-out public set the full quantized C++ student versus its Python
student is 36/36 exact output agreement, quality max difference 8.70e-5,
statistical rate max difference 0.00587 BPM. **Real-data accepted sample
size is far too small to establish accuracy.** Moreover ×1 native-count
sensitivity (unscaled ACC) on the same held-out split changes teacher accepted
count to 2/36, student to 1/36, decision agreement 35/36, shared candidate
identical; the extra teacher output is wrong by 52.58 BPM against ECG.
24 statistical-rate pairs have mean absolute difference 7.60 BPM. Neither
scale is a calibration of this watch.

## Local replay, no personal data exported

Build with GNU++11 or newer:
```sh
g++ -std=c++17 -O2 ../daily_d8b/replay_frozen.cpp -o /tmp/d8b_teacher
g++ -std=c++17 -O2 replay_student.cpp -o /tmp/d8b_student
OPENBLAS_NUM_THREADS=1 python test_student_pipeline.py /tmp/d8b_student
python compare_teacher_student.py --teacher /tmp/d8b_teacher --student /tmp/d8b_student --npz local_aligned_windows.npz
python benchmark_public.py /path/to/mwppg-public --split holdout --per-phase 3 --acc-scale 5 --cpp /tmp/d8b_student
```
Host input protocol: first line `n 50`, followed by n lines of red, IR, x, y, z
(ADC counts and aligned accelerometer mg). Verified contiguous windows only.
NPZ holds opt [N,2] and acc [N,3], optional measured_fs and independent
ref_bpm; can stack equal-length windows or pass repeated --npz. Programmatic
API `compare_teacher_student.evaluate(teacher_exe,student_exe,cases)` expects
cases of tuples (opt,acc,measured_fs_or_None,reference_hr_or_None), produces
aggregate only. This makes it possible to reuse private local alignment code
without exporting raw samples. The portable path intentionally requires
fixed 50 Hz; measured sample-clock comparison is separately reported against
the Python teacher and must not be silently treated as identical.

## Activation gate
Do not merge into or flash daily firmware on strength of these tests.
Measure real target heap/stack, actual optical-stop-first compute latency
and power on the no-PSRAM ESP32, retain stable timebase proof/true motion
alignment, verify motion rejection on independently labelled wearable
data, and perform paired real reference validation. Persisting a pressure
artifact as an HR merely because teacher and student agree is not acceptable.
