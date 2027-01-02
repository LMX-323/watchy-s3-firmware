# D6: experimental suspect-peak soft weighting (offline only)

Parent: D5b (`2557ca37c202714d87ecce376a233d339e27c0f3`). No change to daily firmware, calibrated SpO2, R calculation, sensor configuration, or raw recording data.

Three approaches were implemented and retained for comparison:

- D6a absolute peak credibility: channel balance/coherence, width, replicated shape, residual accelerometer correlation. A nonzero soft multiplier attenuates a suspect node and its graph edges. Skipping a low-credibility node is cheaper than skipping a strong node. Weighted lobe counts are auxiliary evidence only; elapsed time is not compressed to force a rate.
- D6b relative peak credibility: scale by the paired-event upper quantile so uniformly weak pulses are not suppressed simply because their amplitude/shape is weak. The graph and count rules otherwise match D6a.
- D6c phase/spacing arbitration: one actual observed event per phase slot; never insert a missing beat. Existing D5b estimates are protected unless a distinct candidate meets the locked alternate evidence rules.

The weights are not probabilities. All candidates remain research-only, not clinical measurements. Optical-only contact-like pressure artifacts can be fundamentally indistinguishable from true pulses on this hardware. Do not label a computed weight as proof of a pulse. No raw optical samples are modified; R must continue using the separate raw signal path. No acquisition safety changes.

## Reproducible tests

Python, NumPy and SciPy. Use a private scratch directory for caches; do not commit individual real-device readings.

```
python test_peak_confidence_d6.py <d6-cache-dir> <d5-cache-dir>
python test_d6_relative.py <d6-cache-dir> <d5-cache-dir>
python test_d6_phase.py <d6-cache-dir> <d5-cache-dir>
python test_d6_invariants.py
python test_d5_invariants.py
```

Development: 66 previous development simulations plus 32 newly injected artifact simulations; 12, 16, and 32 parameter combinations respectively. Each variant was locked on development data and evaluated on an independent fresh simulation seed. Across the three validations there were 310 examples (including motion/weak/overlap/negative pressure cases), and none influenced parameter selection. D5b is the matched baseline on each separate set.

| Independent validation | Positive cases | Within ±8 BPM D5b → D6 | Wrong candidate | No candidate | Ordinary negative false candidates | MAE among emitted positive candidates, BPM |
|---|---:|---:|---:|---:|---:|---:|
| D6a | 54 | 36 → 33 | 7 → 4 | 11 → 17 | 6/38 → 4/38 | 7.09 → 7.22 |
| D6b | 60 | 39 → 32 | 11 → 11 | 10 → 17 | 6/43 → 4/43 | 9.04 → 8.61 |
| D6c | 50 | 33 → 32 | 7 → 8 | 10 → 10 | 10/35 → 10/35 | 8.89 → 10.14 |

Pressure-only unobservable negatives: 10, 11, 9 cases respectively, all produced candidates in both baseline and each alternative. Not included in optimization objective. D6a additionally produced two incorrect higher-support candidates, and D6b increased incorrect higher-support candidates from 2 to 3. In the targeted contamination subset D6a eliminated one incorrect positive candidate and one ordinary false candidate, but lost three correct outputs (17 → 14/24). This is a tradeoff, not a net improvement.

Invariants passed: original input byte identity, original graph immutability, lower event weight and easier skip for controlled suspect evidence, phase selection restricted to observed events, contact/saturation rejection, D5 duration invariance. Forty historical real-device batches were replayed privately without reference HR: D5b 11 candidates, D6a 9, D6b 11, D6c 11. The latter two did not recover any additional batch. These are not accuracy measurements. **Do not promote D6 over D5b or flash it**; retain it as an offline branch for diagnostics and subsequent independently labelled trials.
