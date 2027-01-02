# D8 count-first wrist research, not device firmware

The primary estimate is 60 * sum(quality-weighted observed event counts) / real quality-weighted exposure seconds. No obligatory peak-period graph or synthesized missing event timestamps. Original raw data and R/SpO2 paths never change. Period spectrum contributes a bounded correction (+/- near the count, <=12% blending) and a small confidence bonus; it cannot independently veto a candidate. Physical contact, saturation, valid sample counts, dual-channel optical evidence remain. Candidate is a research hypothesis, not a measurement.

A: connected positive lobe density and fractional overlap (one lobe may count 1-2).
B: locally normalized observed event density, fractional shoulder, isolated-amplitude outlier discount, local shape recurrence independent of spacing.
C: two-count consensus and descriptive range, not calibrated uncertainty. Weak candidate only.
D: lower event-discovery prominence and amplitude, retain subthreshold observations with continuous small weights. No synthetic peaks.

Frozen parameter sets in wrist_statistical_d8_frozen.py, selected on synthetic dev seed 1189873 (104 generated windows: 56 pulse, 40 ordinary negative, 8 pressure-only). No reference waveform labels used for inference, no tuning on device recordings. D8a/b/c evaluated on separate seed 552771 (116: 62 positive,45 negative,9 pressure), D8d on independent seed 661291 (same class counts). Distinct irregular suite seed 526405: 36 variable-spacing positives, 24 motion/noise-only controls; true count derived from actual generated pulses and full observation duration.

Broad holdout 552771: D5b 41/62 within +/-8 BPM, 10 wrong, 11 rejected, ordinary false 10/45. D8a 25 correct,25 wrong,12 rejected,18 false; D8b 24 correct,17 wrong,21 rejected,16 false; D8c 24 correct,11 wrong,27 rejected,10 false. D8c descriptive range contains 33/62 actual references, median width 25 BPM; among 35 emitted candidates 26/35 in range, median width 20 BPM. Not a calibrated range. In 661291 D5b 43 correct,9 wrong,10 rejected,9 false; D8d 19 correct,21 wrong,22 rejected,11 false. All remain susceptible to optically indistinguishable pressure-only artifact.

Irregular suite (36 positive): D5b 9 correct,26 wrong,1 rejected (MAE 15.53); D8a 21 correct,15 wrong (MAE 6.62); D8b 28 correct,8 wrong (MAE 5.03); D8c 24 correct,4 wrong,8 rejected (MAE 3.89). All four rejected 24/24 ordinary negative controls in this suite. This supports count-first for this specially constructed regime only, not general clinical accuracy. D8d not included in that frozen irregular suite.

Two historical same-profile device batches of 10: all four D8 variants provide raw statistical estimates for all 20, conditional accepted counts remain low because absolute optical evidence is weak. No reference device; never call the estimates verified HR. Those batches have already been viewed and are retrospective, not independent validation.

For regression run test_d8_invariants.py, test_statistical_count_d8.py, test_event_density_d8b.py, test_count_consensus_d8c.py, test_soft_count_d8d.py, and test_irregular_all_d8.py. Config JSONs from dev runs are reproducible; frozen exact config is in source.
No merge, no flash, no human waveforms/logs in this change.
