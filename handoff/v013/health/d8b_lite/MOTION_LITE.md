# D2-lite correction student (research only)
This is a new low-compute student, **not** the frozen D2 or frozen D8B algorithm.
It must not be presented as equivalent or activated from host timing alone.
The input must be time-valid paired original optical values and aligned XYZ.
Contact/range checks and longest segment selection remain unchanged; the
correction is performed solely on the separate HR copy, never on raw R.

## Locked development choice
Candidate feature sets: base4 (XYZ + magnitude), quad10 (base + all six
quadratic terms), mix10 (base + three squares + three jerk axes), lag12,
abs10, and a two-model quad10/mix10 held-out-loss selection. All use
approximately six overlapping held-out windows with a 150 ms exclusion gap,
a 3-second distance weighted kernel, two robust ridge solves, fixed .075 ridge,
tapered predictions, the existing clipped artifact estimate and independent
3.5%-gain floor per optical channel. No use of inferred HR in the fit.
Development seed 873012, 52 synthetic trials, freeze quad10 by the
pre-specified ordered objective in test_motion_lite.py. Independent holdout
seed 501962, 78 synthetic trials. The post-correction event estimator is
unchanged frozen D8B B (.78 threshold).
These tests use public synthetic generators in the repository; no device
or personal readings.

| split | estimator | positive good (<=8 BPM) | wrong | abstain | false outputs on negative controls | pressure-only candidates |
|---|---|---:|---:|---:|---:|---:|
| Development | frozen D8B | 13/28 | 7 | 8 | 6/20 | 4/4 |
| Development | student quad10 | 10/28 | 9 | 9 | 6/20 | 4/4 |
| Independent synthetic holdout | frozen D8B | 17/42 | 14 | 11 | 9/30 | 6/6 |
| Independent synthetic holdout | student quad10 | 18/42 | 9 | 15 | 8/30 | 6/6 |

Independent holdout agreement on output/abstention: 71/78; among 40
shared outputs, 32 within 5 BPM of teacher; student-only 1, teacher-only 6.
Conditional MAE emitted vs synthetic known HR: 14.22 -> 10.05 BPM.
These are synthetic results, not real accuracy or equivalence evidence.
Pressure-only ambiguity and false outputs remain important limitations.

## Compact C++ motion stage
Locked quad10 only. Per-column checked int16 quantization after normalization
(Q11 or wider if needed, never clamp), float32 packed lower-triangle
Gram + Cholesky, same two robust solves, bounded 300..700 samples at exact
50 Hz effective input. Static workspace sizeof 28,704 bytes under host ABI (down from 39,904 by
accumulating predictions in caller-owned nonaliased output buffers and
recomputing the small residual vector for robust weights). A compile-time
29,000-byte workspace ceiling is enforced.
No heap allocation. For n=700, 300,960 lower-triangle multiply-add accumulation
terms, compared with 299,944,944 under the frozen D2 eight-model full fit
(approximately 997x reduction for this operation, not whole algorithm).
Maximum x86 subprocess time including I/O in the tested split 0.049 s:
not ESP32 time evidence.

Three independent synthetic splits (168 valid/contact-retained cases):
compact C++ vs unquantized float32 student exact selected model plus final
D8B emitted BPM/abstention on 168/168 (comparison of corrected C++ trace fed
to Python's frozen post-correction stages). Maximum corrected-wave absolute
difference 2.823e-5 percent-DC, maximum fractional held-out gain difference
9.019e-5. This is not evidence of real wrist validity.

Run with NumPy/SciPy and g++ available:
    OPENBLAS_NUM_THREADS=1 python test_motion_lite.py
    OPENBLAS_NUM_THREADS=1 python test_motion_lite_cpp.py

Known limitations: fixed 50 Hz assumption; no actual target RAM/deadline
measurement; no private or out-of-sample real reference HR comparison in
these two test scripts; no safety claims.

## Optional int8 ablation: not selected
Adaptive per-column Q5/Q6 floor with widened step if needed, checked no
clipping, reduces workspace by 7,000 bytes to 21,704 B. On the same 168
valid synthetic cases, Q5/Q6 exact chosen motion model plus emitted BPM
against Q11 on 158/168 and 160/168 respectively; three and two
candidate/abstention changes. Across all 182 synthetic trials (98 positive,
70 negative controls, 14 separately scored pressure-only), positives
good/wrong/none were Q11 36/25/37, Q5 37/25/36, Q6 36/25/37;
false outputs stayed 20/70 and pressure candidates 14/14 in all three.
Q6 conditional synthetic MAE 10.83 vs Q11 11.44 BPM does not demonstrate
equivalence: two mutually accepted BPMs differed by more than 5 BPM.
Maximum corrected-wave error 0.00672 percent-DC vs Q11; gain errors
0.01464 (Q5) and 0.01392 (Q6). Retain Q11 as default, with Q5/Q6 available
only for further independent research. See test_motion_lite_int8.py; optional
types and CLI compile macros do not alter the ordinary pipeline.
