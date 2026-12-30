# PPG timing and motion-service candidate

Baseline: a874fefb1f8b6eb50005a3ab4c136dff2652b7ad, tree 4cd4ae7ef27ad1a54a1246cea83dcebb737b9938. This change addresses acquisition scheduling, not a clinical algorithm or hardware calibration.

## Design

The MAX30102 produces 50 red/IR pairs per second, and the accelerometer motion owner uses 25 Hz DRDY. The old runtime only called the motion owner on the optical 20 ms gate. A non-divisible main-loop cadence can hide accelerometer opportunities or produce actual inter-observation gaps. The synthetic 18 ms loop fixture reproduces this mechanism with the original implementation and real step-owner scheduler. It is not an estimate of a physical device's loop duration.

The revised runtime calls the same motion owner each existing awake-loop invocation; that owner retains its 6 ms retry and 27 ms successful-read spacing. Optical FIFO polling is eligible every 10 ms, without changing its physical sample rate, LED current or ADC options. A bounded 5–6-pair backlog can be drained in two transfers of at most 24 bytes each. The runtime validates FIFO state, rejects overflow, invalid/ambiguous pointers, backlog over six, actual late polling over 120 ms, no optical arrivals over 100 ms, and windows outside 9.4–10.6 s. It discards queued pairs after motion recovery/warmup/ADC range change and requires a new contiguous 500-pair window. Motion timestamps must remain distinct and valid. The original 850–1150 mg magnitude band, 90 mg successive-L1 limit, 60 ms gap and five-stable-sample gate are unchanged; the manual IR-only 25/75 mg quiet-motion conditions also remain. No synthetic motion samples, gap filling or threshold relaxation.

The shared panel continues ticking and acknowledging in-flight frames. During a manual measurement only one initial warming frame may be requested within 1500 ms; other intermediate redraws wait until the real terminal state. A scheduled acquisition requests no new frame until terminal. This avoids competing with successive display updates while retaining actual physical key cancellation, safety/privacy gates and normal redraw of the result. No new task, wake source, timer, sensor lease, storage or network path.

The existing 20 s hard timeout, current register 0x26 on both LEDs, optical contact/quality rules, stop/readback and restore lock, USB guards, background isolation, manual one-shot ADC options and strict automatic result/cache rules remain. SpO2 percentage remains unavailable until verified calibration for this exact optical assembly. Red/IR ratio R remains diagnostic, not a validated oxygen saturation.

## Aggregate diagnostics

Existing USB STATUS adds two lines, no raw sensor samples or identifying data. All counters are bounded, per acquisition; comparing counts with an older firmware requires accounting for its different service cadence.

- PPG MOT: samples = unique valid-time motion observations; read_failure = unsuccessful motion owner calls; age = returned observation invalid by age/time bounds; gap_gate = actual inter-observation interval rejection; gap_observed = all observed inter-observation gaps over 60 ms; clock = non-monotonic gate timestamp; magnitude / delta / implausible = rejected motion validity criteria; unsettled = optical service events with valid motion but gate not settled; max_gap_ms = maximum observed motion gap; reset_motion/reset_optical = interrupted nonempty windows by cause; discarded = drained but excluded pairs during motion/warmup flush.
- PPG TIME: detail = last chronological timing or optical-bus failure reason; max_loop_ms / max_poll_ms = maximum observed invocation / eligible optical-poll gap (setup grace excluded); fifo_max / fifo_empty / fifo_catchup = backlog high-water mark, empty polls, and split drains, respectively.

Detail indices: 0 none; 1 poll >120 ms; 2 ambient overflow; 3 power-ready/reset; 4 FIFO overflow; 5 invalid pointer; 6 full/empty ambiguous; 7 backlog >6; 8 no data >100 ms; 9/10 short/long 500-pair time window; 11 status read, 12 pointer read, 13 FIFO read. The last three remain the existing Driver failure; other listed timing failures remain Timing. Motion rejection clears the current window but does not necessarily end the measurement before the hard deadline.

## Local retest (operator / device session only)

1. Retain a known rollback image and verified factory backup, confirm deployed build and board target. Observe the actual LED-off/stop readback and motion restore before and after each trial. Do not change charge, safety lock, radio, sleep or background configuration to make a failed measurement pass.
2. Use physical manual Start in Health with Auto ADC. With background acquisition/radio inactive where practical, test at least three stable trials each of resting wrist and supported fingertip; no-contact and gently moved negative controls must reject. Exercise cancel early, including while the initial frame is in-flight; verify terminal display, optical stop/readback and restored motion ownership. Do not prolong the 20 s exposure.
3. Capture USB STATUS after each completed trial locally. Compare aggregate PPG MOT/TIME categories and maximum gap values, longest contiguous count, and overall outcome against the rollback. Keep actual sensor readings and personal/identifying data local, not in the public repository. Compare resting wrist against a suitable reference device if available; finger results alone do not establish wrist accuracy.
4. For persistent gap_gate/gap_observed or PollLate/Backlog failures, investigate actual service/bus/display timing before proposing any threshold change. For magnitude/delta failures, first check sensor placement and genuine motion; do not bypass rejection. For optical bounds or quality failures, check optical shielding/contact and existing quality detail, not simply LED current. Stop if the LED/readback or motion restore cannot be verified. Keep SpO2 unreported until independent calibration.

## Verification boundary

Host fixtures use actual PpgRuntime and BasicStepRuntime ownership paths with synthetic DRDY/FIFO clocks, a generated production sketch, strict prior algorithm cross-check, and negative paths. Actual ESP32-S3 default and all-five-runtime builds link with the existing Arduino target. Neither synthetic coverage nor successful linking proves a physical wrist measurement, frame latency, LED current/temperature, battery consumption or medical accuracy. No real-device flash or measurement was performed for this change.

Reference: MAX30102 data sheet (Analog Devices), https://www.analog.com/media/en/technical-documentation/data-sheets/max30102.pdf ; board-specific calibration discussion, https://www.analog.com/en/resources/technical-articles/how-to-design-a-better-pulse-oximeter.html .
