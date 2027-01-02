# Daily D8b port checkpoint (not activated)

The frozen offline wrist estimator is defined by
`wrist_statistical_d8_frozen.py`, configuration B. The selected electrical
profile is red/IR 4.8 mA (register 0x18), 2048 nA ADC range, 411 us pulse,
physical 200 samples/s and FIFO average 4 (effective 50 pairs/s).
Manual fingertip precision is a separate path. See the bounded experimental
oxygen reference integration in `../../docs/ppg-oxygen-reference.md`. Wrist R
remains raw-channel-derived, and no wrist SpO2 is medically calibrated.

This checkpoint contains bounded portable pieces, **not an integrated
firmware implementation**:

* `event_density.hpp`: D8b count-first local event density after corrected
  waveform/motion-reliability/spectrum feature preparation. Fixed arrays,
  no heap allocation; 35,584 bytes of workspace at host build. It uses
  local amplitude envelopes, observed peaks, soft shoulder/credibility
  weights, exposure-denominator weighting, segment and spectrum blends,
  and the frozen 0.78 quality threshold.
* `quarter_schedule.hpp`: pure scheduling candidate: prewake 18 s before
  each wall-clock quarter; a 2 s start tolerance, one claim per quarter,
  no catch-up, publish only at the quarter, expire a 30-minute-old result.
  Clock rollback disables the schedule. Nothing is enabled on the watch.
* `wrist_reference.hpp`: an inactive D8b bridge requiring an accepted HR
  candidate, original same-window optical pairs, independent stricter motion
  evidence, verified configuration and confirmed sensor shutdown. It uses the
  shared reference curve only after a separate dual-channel optical proof.

Host smoke tests: six clean synthetic prepared waveform rates (45--165
bpm), zero waveform/short window/nonfinite input rejection and quarter
boundary/skip/late-result/clock-rollback tests. At 165 bpm the statistical
rate is about 156, which exposes a shoulder-weighting bias; this test
tolerates 10 bpm and is not accuracy validation. Python-vs-C++ numeric
parity on the full private/local replay corpus is still required.

Remaining work before a daily release: a bounded embedded equivalent of
the D2 held-out motion regression and D5 reliability/spectral preprocessing,
parity tests on archived and independent data (raw logs stay local),
system integration with the MAX30102/BMA owners and verified sleep
retention, actual Arduino target compile, and real-device testing. Do
not silently replace the preprocessing with an unvalidated heuristic or
publish a medical measurement. The ordinary firmware still does not run the D8b algorithm or quarter scheduler; it uses the documented bounded legacy wrist estimate in this reference integration.
