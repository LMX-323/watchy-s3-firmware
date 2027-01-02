# Adaptive contiguous wrist window (experimental C)

This isolated candidate extends the prior fixed-500 motion-spectrum experiment; it
does not change the daily firmware, original algorithms, finger mode, SpO2,
sensor ownership, power guards, shutdown, storage, or wake scheduling.

- Select a single longest contiguous admitted run, capped at 500 pairs, at
  least 300 pairs (approximately 6--10 seconds at the nominal effective 50 Hz).
  Equal lengths prefer the earliest run. No outcome-based window search.
- Preserve sequence and segment boundaries; require 15--25 ms estimated
  optical sample spacing and total span within 6% of nominal. Missing motion
  brackets trim or split a run. No optical interpolation or time compression.
- Keep physical admitted/contact/timing flags, verified shutdown, profile-specific
  bounded secondary motion evidence, baseline drift/step checks, and existing
  motion-spectrum score/phase/motion thresholds. Require at least four cycles,
  agreement in both halves and a distinguishable full-window peak. Shorter-window
  main-lobe comparison radius scales with window length; no amplitude threshold
  lowering. Outputs are coarse 5 BPM research candidates only.
- On target, caller must provide real ordered optical pair timestamps (or a
  separately validated FIFO sample-time reconstruction), verified gate decisions,
  motion samples with bracketing timestamps, and completed sensor shutdown.
  Integrate the selector as a shadow or opt-in path and keep current result path.
  Collect only bounded data using existing wake/sampling deadlines. Do not bypass
  gate resets, extend LED runtime, or use these candidates as medical data.
- WAD1 replay protocol: header WAD1 n m profile wrist shutdownVerified,
  profile 0=W200, 1=W4K; then n rows atMs red ir seq segment admitted,
  then m rows atMs xMg yMg zMg; both lengths <=1024; 0/1 flags.
  Reports reason, selected range, coarse estimate and diagnostic peak/score.
  Reason enum: 0 ok, 1 no window, 2 unsafe, 3 timing, 4 motion, 5 signal,
  6 ambiguous, 7 unstable, 8 too few cycles. Nonzero reason must not publish BPM.
- Host test: C++11 build with warning errors, run test_adaptive_window.cpp,
  existing test_motion_spectrum.cpp and test_motion_align.cpp. The new test
  includes 183 expected positives and 297 expected rejects for deterministic
  synthetic signals and window-selection boundaries. No personal traces in this
  directory. Run the replay on private captures locally; do not commit raw
  recordings, personal values, session identifiers or logs.
- RAM: reusable aligned sample array and workspace total 13,528 bytes on host,
  plus the caller's capture buffers. Target memory and timing must be measured
  before enabling by default. No claims of target compilation or accuracy.
