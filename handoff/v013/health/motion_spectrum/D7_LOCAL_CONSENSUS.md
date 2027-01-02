# D7 research-only candidate / frozen before the new user's blind session is read

- Baseline D5b, D6 and deployed firmware remain unchanged; no medical claim, SpO2 or R computation.
- A: time-varying local calibration of cross-fitted motion nuisance predictions, using neighboring blocks excluded from the block being corrected; no hard motion-frequency excision.
- B: per-lobe fractional count/event-interval soft prior. Retained for ablation, not primary.
- C: bounded consensus rescue for near-threshold, sufficient paired chains only. Retained only for ablation; dev added false candidates, not primary.
- D: two disjoint block optical recurrence soft prior; no concatenation of samples, no loosening contact/saturation guards.
- E: alternative time-frequency hypothesis with bounded suppression of spectral power predicted by motion. Retained for ablation.
- Frozen primary is A+D (motion_local), selected on synthetic development seed 907213 only (36 positive, 27 ordinary negative, 6 pressure-only). Original D5b and A+D both 25/36 within 8 BPM, 4 wrong and 5/27 ordinary false; higher-support correct 14 to 16, higher-support wrong 3 to 2, high-support ordinary false 3 to 2. Pressure-only ambiguity 6/6 both. No private measurement used to choose candidate. Independent synthetic seed 978312 and held-out public windows are subsequent tests, never tuning.
- Test: python test_local_consensus_d7.py <output.json> <seed> <general_per_class> <targeted_per_class>. Keep synthetic labels separate from waveform processing. Candidate output is a research hypothesis, not a validated measurement.
- New 4.8mA/2048nA test is untouched, not read/exported until after this checkpoint is committed and user authorizes blind transfer. No health waveforms or private logs in commit.

## Second iteration and independent holdouts
- A+D failed to beat D5b on seed 978312 (54 positives): 35 vs 40 within 8 BPM, 9 vs 5 wrong, 10 vs 9 abstentions; ordinary false 8 vs 9. Do not promote to daily firmware.
- F: small fixed bank of envelope-modulated motion features, cross-fitted nuisance model chosen solely by reduced optical-model loss with both-channel improvement. Keep original unless clear gain. F+B+D was selected on synthetic development seed 907213 for second iteration; 24 vs 25 accurate, 3 vs 4 wrong, ordinary false 4/27 vs 5/27, high-support false 1 vs 3.
- Fresh seed 920443 (54 positives) did NOT show global improvement: F+B+D 37 vs 38 within 8 BPM, 6 vs 5 wrong, 11 vs 11 abstentions, ordinary false 8 vs 9. G disjoint subwindow agreement matched baseline on this holdout; G cannot infer 2 separate 6s windows from an 8s record.
- H: separate, constrained contact-drift recovery; choose longest contiguous stable region solely from DC, discard minute-scale transitions, preserve strict on any saturation/loss/invalid sample. No concatenation; accepted only as weak research hypothesis with existing higher baseline support within the segment.
- No revised candidate replaces D5b. The new comparison entry point returns several locked, named experiments, so no selective reporting on blind data.
- The public 157-window transfer benchmark from 20 participants found baseline correct 15/80 rest and 1/77 activity; A+D 16/80 and 2/77, wrong 5 each (baseline 4 rest/5 activity). Same preprocessing and threshold; 8 second ECG labels, unseen non-overlapping intervals from same participants. No clinically applicable validation or optimization on this dataset; external F/G/H evaluation separately pending.
