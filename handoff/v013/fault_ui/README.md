# Daily battery/sensor/TF fault UI

Base 4bd7bafa2e1535fc951a38aa815ae25c4c3cb5ef. Independent staged overlay; call
`from fault_ui.stage_fault_ui import install; install(args.work)` after
ordinary full daily stages, including power and health frame service. Includes
existing display settings, BLE, Wi-Fi, steps, health and weather runtimes.
Compatible also when `--media-apps` is already staged; media hardware remains
subject to independent feature locks. No GPIO writes, retries, TF operations,
partition/NVS changes, voltage threshold, divider, charge logic, sensor sample
rate or algorithm changes. Can be removed without migration. No private sample
or waveform is collected/printed/stored by this patch.

- **Settings > Battery**: actual bar count / unknown, reason, recommendation.
  ADC > existing max is *over-range*, not inferred actual battery voltage or
  guaranteed ADC rail. USB guard invalidates displayed estimates; no automatic
  USB sampling. Existing uncalibrated rough bars are explicitly `估算分档`; zero
  is only a low approximate voltage band. Calibrated zero and cached zero
  separately identified. No changed cutoff, no forced shutdown. Status/hint
  updates only on current Battery page; ordinary face refresh remains tied to
  existing visible bar fields. Volatile cause is never replayed as fresh data.
- **Health**: typed original failure categories indicate unavailable sensor,
  safe stop, motion, driver, contact, signal, timing, timeout, cancellation,
  unconfirmed stop. A catch-all runtime safe-stop formerly printed `LowBattery`
  is not called battery failure here. Failed manual runs cannot display prior
  cached background PPG as new success. Uncalibrated SpO2 remains `--`; no changes
  to signal thresholds, quality filters, alarm, LED settings or stop safety.
- **Steps**: before, unknown and fault shared `实验步数`; now fault is explicit
  with retry guidance (or check hardware for unconfirmed shutdown); no guessed
  count, no auto-retry. **TF**: untested and absent are distinct; untested card
  is `未启用检测`, not a claim of absence. **Recorder**: distinct TF read/write,
  low battery, capacity, codec/format, timeout etc. where already provided by
  existing observation; no new physical I/O or automatic resume.

## Host validation

`python check_fault_ui.py --stage PATH_TO_PATCHED_STAGE --host-shim PATH_TO_HOST_SHIM --cxx PATH_TO_G++.EXE --output PATH_TO_ISOLATED_BUILD`

Source anchor validation against full 5-runtime current baseline, current
Basics stage1, media ready stage. Pure C++ battery classification test includes
saturated 3134mV, ADC low/spread, USB, charging level ambiguity, uncalibrated
rough bands, actual calibrated bands, expired/cached observation, partial
calibration and unknown vs zero, settings rows, and sensor/TF status mapping.
The render test uses actual original 200x200 bitmap adapter, checks static
fonts and clipping for all 15 battery causes, 10 PPG failure states, all TF
states and step failure/stop uncertainty; old invalid PPG readings must never
change the fault screen. Existing host tests for Health/Steps/Settings can be
re-run with the same objects. Actual hardware/Arduino compile by integration
owner; no physical operations performed.
