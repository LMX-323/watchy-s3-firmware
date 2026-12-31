# Manual PPG settling, drift diagnostics and calibration boundary

This candidate is source-only engineering work. A completed sample window does not prove good contact, clinical accuracy, or a solved timing issue. A drift rejection can occur before smoothing even with nonzero raw perfusion. The diagnostic does not establish anatomical placement or a physical cause. Pressure, strap/cover optics, ambient leakage, blood perfusion, contact changes, and motion/timing can overlap. Use only locally labeled trials to compare placements.

## Design

Keep the original 2 s warm-up, one bounded AUTO range change, 50 SPS, LED settings, strict full 500-pair (9.4–10.6 s) time window, contact bounds, motion/FIFO guards, shared sensor ownership, 20 s hard session limit, optical and motion stop/readback, retained stop lock, and single initial manual warming frame. No new task, timer, wireless/store path, background permission or wake.

**Manual-only provisional check:** at 200 contiguous valid pairs (about 4 s after admission), use the difference between two consecutive 100-pair DC means per channel divided by their smaller mean. Nominal 3% admission threshold; permit a bounded phase-uncertainty contribution of half the smaller relative within-block RMS, capped at another 3% (maximum 6%). This is heuristic phase uncertainty, not an estimate of blood oxygen or calibration. Gross instability on either channel discards the provisional prefix and starts a fresh window at the next optical batch. At most one such restart in a session; interrupted motion/optical windows do not replenish that budget. A second failed provisional check or insufficient remaining time for a full new window terminates as Signal / Drift (stage Provisional) and verifies both stops. Unfinished windows expire at the existing hard limit. The provisional check also rejects gross sample-time mismatch; it does not validate all FIFO timing.

Stable provisional prefixes remain in the same contiguous 500. No accepted estimate from a shortened window, stitched data, duplicate samples, extrapolation, detrend rescue or a relaxed quality guard. Each new window separately tracks its true time and motion anchor. Existing linear fit for pulse analysis remains unchanged; the original 6% raw full-window and filtered half-window drift gates remain mandatory, even for HR-only. We evaluated a conservative fresh-window approach instead of subtracting or forgiving a large baseline shift. We do not enable a bounded detrend exception: without labeled physical data, a plausible de-trended period could be contact or motion artifact. Repeated drift, a late transient or delayed contact may still fail under the deadline.

Background does not run the provisional check; existing strict background and cache rules remain. Manual HR-only cannot authorize a ratio-dependent cache or background. No background enable is implied by this change.

## Anonymous USB STATUS diagnostics

All values below are bounded session aggregates; 0 for an unassessed stage/band is **unknown**, not zero signal. No raw arrays, DC counts, absolute pulse, identifiers, timestamps, or sample export. Keep real trial records privately; do not post logs.

- PPG STABILITY: manual flag, checks/rejects/restarts counts, most recent provisional trend bands per channel and mask (1 red, 2 IR; 3 both), rounded algorithm thresholds in permille (limits). Last rejected trend/mask/limits persist across the one restart. A provisional count discarded during settling contributes to accepted total and resets, not a result; longest remains the maximum contiguous count, not the sum.
- PPG DRIFT: quality-stage index (below), full_mask red=1/IR=2 (raw fit); half_mask red1=1/IR1=2/red2=4/IR2=8 (filtered half fits). Masks apply only once their stage has been evaluated. red_full and ir_full are signed fitted-slope categories on the full raw window.
- PPG SEG: raw quarter fit categories (red_q/ir_q, four consecutive 125-pair blocks) and successive quarter mean differences (red_between/ir_between, three transitions). Neither identifies a physical step versus a slow drift or a pulse-phase artifact by itself; direction and concentration over segments help distinguish hypotheses. All categories are computed before smoothing for a complete contact-valid window. No segment results are fabricated for a preflight failure or timeout.
- Trend bands: 0 not evaluated; 1 down >6%; 2 down >3–6%; 3 down >1–3%; 4 within ±1%; 5 up >1–3%; 6 up >3–6%; 7 up >6%. Full/quarter fit bands use slope × block length / mean; adjacent/provisional mean trends use (right-left)/smaller mean. Bands do not substitute for exact unrounded gate values.
- QualityStage: 0 not run; 1 sample count; 2 raw contact; 3 Provisional; 4 raw full drift; 5 raw perfusion; 6 filtered perfusion; 7 filtered half drift; 8 half perfusion; 9 cross correlation; 10 period; 11 consistency; 12 ratio; 13 completed HR-only or dual-channel quality (see Quality code). For half drift, quality now explicitly reports Drift rather than ambiguous Perfusion. Existing Quality numeric codes otherwise unchanged.
- PPG TIME detail 14/15: provisional time window too short/long, separate from earlier final-window detail 9/10. Motion/gap and FIFO diagnostics retain their prior meanings. A timeout may have no evaluated final quality stage.

## HR, ratio, oxygen calibration

- HR-only: valid pulse estimate but no valid red/IR ratio, show heart rate and "仅心率 R--"; SpO₂ stays --.
- Strict dual-channel: red and IR both satisfy contact, drift, perfusion, correlation, half-window agreement and period checks; R is a diagnostic ratio, not a saturation percentage. The current display shows R and unverified oxygen. No clinical claim.
- Valid calibrated SpO₂ would require traceable calibration for the *actual* emitter/detector geometry, wavelength, sensor cover, ambient shielding, placement, optical path, gain, sampling and algorithm, plus independent validation with reference data across the intended physiological range. There is no such calibration for this board. Do not borrow universal/population coefficients, infer from a plausible R, or fit a saturation curve to only normal resting measurements.

Primary references: [ADI MAX30102 R-curve FAQ](https://ez.analog.com/optical_sensing/a/documents/c/max30102efd-t-faq/DO19495/does-the-max30102-have-an-r-curve-associated-with-it-to-correlate-the-ratio-r-acred-dcred-acir-dcir); [ADI system/placement considerations](https://www.analog.com/en/resources/technical-articles/how-to-design-a-better-pulse-oximeter.html); [ADI system-level SpO2 guidance](https://www.analog.com/en/resources/technical-articles/guidelines-for-spo2-measurement--maxim-integrated.html); [FDA pulse oximeter basics](https://www.fda.gov/consumers/consumer-updates/pulse-oximeter-basics). Normal resting reference comparison checks only agreement in that range, not a full saturation calibration. Multi-range clinical calibration and validation are a separate medically supervised protocol; no deliberate home desaturation. Consumer measurement limitations and symptoms cannot be assessed from this firmware.

## Local-only physical comparison (when separately authorized)

Retain verified rollback and original backup, compare exact build hashes, disable scheduled PPG and step experiments if active, preserve all other safety/charging/USB conditions. No device work is authorized by this document.

Use a comfortably snug fit and still supported wrist; do not overtighten, press hard, block circulation or prolong exposure. Allow normal comfort/placement and pause between trials. Stop if heat/discomfort, cancel or a stop verification fails. Use default AUTO and the existing physical button start, not force controls. With the exact rollback and candidate run at least three wrist trials each and three supported fingertip trials each in comparable resting conditions; if changing wrist mark that locally. Avoid claiming reference accuracy without an appropriate independently operating reference device. No reference data are required to test rejection behavior. Separately run no contact / suspended, gentle motion and early cancel, each under the hard limit; check no new value on rejections/cancel. If a previous fault locks the device, do not bypass it.

Keep the following worksheet locally only (example **empty** entries, not real measurements). One row per trial; record placement before starting, not inferred from failure.

| Build | Local trial label | Placement | Mode | Outcome/fault | Q/stage | Stability trends/mask/restarts | Drift masks + quarter/transition bands | AMP assessed? | MOT/TIME categories | HR-only / R-valid / no result; oxygen -- | LED off + stop/readbacks |
|---|---|---|---|---|---|---|---|---|---|---|---|
| | W1/W2/W3+ | wrist (side, fit) | AUTO | | | | | | | | |
| | F1/F2/F3+ | fingertip | AUTO | | | | | | | | |
| | N1 | no contact | AUTO | | | | | | | | |
| | M1 | gentle movement | AUTO | | | | | | | | |
| | C1 | cancel | AUTO | | | | | | | | |

Record USB STATUS aggregate privately after each terminal state, confirm both optical LED registers read off and motion owner restored, no awake/shutdown/fault exposed; visually observe LED extinction without treating red LED appearance as an IR measurement. If status says stage RawDrift/HalfDrift, compare signs and segments without inferring anatomical site. Provisional failures distinguish early instability from complete-window drift; resets from motion/contact/time stay separate. Compare success/failure proportions and duration alongside gates; report reference agreement only if independently available. Do not upload personal readings, raw waveforms, device identifiers, actual local logs, or the completed worksheet.

## Synthetic validation boundary

The comparison script exercises identical synthetic input through the preceding exact physical-ownership runtime and this candidate. Rate/phase/amplitude stable checks, initial transient ramps or steps, persistent/late disturbances and rejection controls are synthetic engineering fixtures, not human validation. Strict estimator mathematical validity remains unchanged. See evidence for actual stage/compile and host results. No device operation, no flashing and no change to medical limits.
