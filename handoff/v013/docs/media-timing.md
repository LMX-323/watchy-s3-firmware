# Watchy-S3 media/timing candidate

Base: 4bd7bafa2e1535fc951a38aa815ae25c4c3cb5ef.
Build stage: use the normal five runtime flags and add `--media-apps`.
Use Arduino CLI 1.3.1 / ESP32 core 3.3.5, ESP32-S3 16MB DIO HWCDC,
PSRAM disabled, existing app0 partition only. Do not change partitions,
NVS or bootloader. No hardware was accessed or flashed.

- Timer: countdown, stopwatch and one-shot local alarm, RTC deep sleep
  continuity, no separate wake timer; alarm may be handled by the next
  scheduled minute wake. Visual alert, with optional motor still locked.
- Recorder: explicit physical two-step confirmation, 16kHz PCM16 mono WAV,
  30 second maximum, exclusive TF file and bounded streaming buffers.
- Music: Storage -> Music; numeric playlists 01-16, up to 24 tracks per
  folder, WAV PCM16 44.1kHz mono/stereo, fixed conservative volume, 10 minute
  maximum, manual play/stop. No MP3/FLAC, autoplay or background audio yet.
  Chinese navigation; PC-only label rename via TF reader or USB command.
- Shared lease prevents simultaneous I2S/TF owners and competing tasks.
  Unknown rails are not driven. Default gates remain 0:
  WATCHY_RECORDER_VERIFIED, WATCHY_MUSIC_HW_VERIFIED,
  WATCHY_TIMING_MOTOR_VERIFIED. Keep locked until real device evidence.
  Diagnostic and visible UI availability does not mean audio is verified.
- See audio_record/README.md and music/README.md for constraints and tools.

Validation: actual default-locked combined target Arduino compile succeeded:
1,738,027 B app (55% of 3,145,728), 107,484 B static RAM, 220,196 B remainder.
Staged canonical 112-file manifest and combined, settings, info, power, PPG,
transport and sensor checks passed. Recorder pure host 10 cases, music C++
core and Python 4 cases, timing logic/render and music UI 78 framebuffer
renders passed. Host renders showed zero clipping/missing static glyphs or
forbidden drawing calls, including empty and full paginated lists.
These are host and build results, not device acceptance.

Before any audio enablement: confirm actual microphone RX and codec directions,
I2C and I2S pin mapping, TF power rail, real card failure and removal, PA polarity,
codec and microphone shutdown readback, safe volume, current, heat and UI responsiveness.
Test empty synthetic input or silence, stop/abort, USB interference, no card,
card errors, sensor/radio contention, low/unknown battery, sleep and wake.
Validate alarm timing and optional motor separately. Only flash after explicit
authorization and existing app0 backup/rollback checks. Do not interrupt battery
calibration. No personal audio or health logs belong in this repository.
