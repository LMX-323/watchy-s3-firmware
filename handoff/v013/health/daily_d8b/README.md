# Daily D8b bounded reference port (not activated)

The frozen offline wrist estimator is defined by
`wrist_statistical_d8_frozen.py`, configuration B. The selected electrical
profile is red/IR 4.8 mA (register 0x18), 2048 nA ADC range, 411 us pulse,
physical 200 samples/s and FIFO average 4 (effective 50 pairs/s).
Manual fingertip precision is a separate path. See the bounded experimental
oxygen reference integration in `../../docs/ppg-oxygen-reference.md`. Wrist R
remains raw-channel-derived, and no wrist SpO2 is medically calibrated.

This branch contains the complete raw-to-event-density research path as
portable, bounded C++, for exact oracle comparison. It remains **unactivated**
in daily firmware:

* `raw_window.hpp`, `bandpass.hpp`: frozen D3 contiguous-contact rules, DC
  normalization, 50 Hz SciPy-equivalent odd-padded zero-phase Butterworth
  filter. 300--700 original, already time-aligned optical/XYZ samples only.
* `motion_correct.hpp`: all eight frozen D2 candidate designs (including
  none baseline); robust ridge held-out predictions, tapered block blending,
  channel-wise reversion and fixed 98,552-byte work area. No normalized or
  corrected signal is fed to oxygen.
* `prepared_features.hpp`: frozen D5 residual-motion reliability, waveform
  morphology and spectral/autocorrelation features. 50,552-byte work area.
* `event_density.hpp`: previously ported frozen B parameters, count-first
  weighted observed peaks with no invented beats. 35,584-byte work area.
* `quarter_schedule.hpp`, `quarter_retention.hpp`: pure 15-minute schedule
  candidate; prewake 18 s before wall-clock quarter, 2 s start tolerance,
  one attempt per slot, publish only on quarter, expiry after 30 minutes,
  independent optional raw R, RTC checksum/trust/rollback gates. Pending
  attempts cannot be restored as completed and invalid proof yields HR-only.
* `wrist_reference.hpp`: independent original paired-channel optical proof
  for an accepted candidate, same-window/config readback/verified shutdown;
  wrist references remain uncalibrated.

Host-only commands (from this directory; Python requires NumPy/SciPy):
```
g++ -std=c++17 -O2 -Wall -Wextra -Werror replay_frozen.cpp -o /tmp/d8b_replay
python compare_frozen.py --exe /tmp/d8b_replay --synthetic
g++ -std=c++17 -O2 -Wall -Wextra -Werror test_quarter_retention.cpp -o /tmp/d8b_quarter
/tmp/d8b_quarter
```

Separate D2/D5 component parity tests and end-to-end synthetic checks use
frozen Python, not target HR fitting. For real replay, use
`compare_frozen.py --exe ... --npz ...` with locally held arrays
`opt[N,2]` and `acc[N,3]` (50 Hz, ADC counts and mg, verified contiguous and
time-aligned); repeated --npz options supported. Output only aggregate
numeric parity/error counts; never upload private traces. These are parity
tests, not medical validation.

Deployment blockers: the full host replay has a 218,300-byte static
work area including host input arrays. Workspaces can be reused sequentially,
but an ESP32-S3 with no PSRAM still needs target headroom proof. At n=500,
D2's three robust solves per block across eight candidate models require
146,936,592 packed lower-triangle multiply-accumulates excluding factorization
and other work. At n=700 the count is 299,944,944. Host timing cannot establish
the ESP32 software-double compute budget or safe wake/sleep latency. A
completed light-off readback must precede heavy analysis; the new BMA motion
owner needs exact aligned sample proof and target runtime acceptance. Until
that evidence exists, the production path deliberately remains the existing
bounded legacy wrist estimator and existing opt-in periodic schedule, with
serial status explicitly stating D8b is not activated. Never present this
port as daily firmware using D8b; no extra wake source or clinical validity
has been enabled.
