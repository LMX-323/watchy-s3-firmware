# Watchy-S3 voice recording (experimental, default locked)

Independent module. Stage **before music** on already staged firmware:
```
python handoff/v013/audio_record/stage_audio_record.py <stage-root>
```

The existing Chinese 录音 screen provides prepare → physically confirm after the exact
preparation frame completes → active indicator and time → either Menu or Back stops
and attempts save. No serial, wireless, boot, timer, or background start path. Hard
limit 30 s, 16 kHz mono signed PCM16, 512-byte fixed streaming buffer. Up to 960044
bytes, no PSRAM. New 8-hex-character TF filename via O_EXCL, not timestamp based.
Raw pending file begins PART not RIFF until a valid final header, sync, and close.
No format, scan, overwrite, delete, network, Flash/NVS fallback or GPIO40 drive.
Short write, timeout, failed close or source error leaves an incomplete file and
reports 未保存; stop microphone before storage finalization. Manual stop preserves
already obtained data when successfully finalized. Abort discards no user files.
No background health/step jobs or radio activity permitted. Require known nonempty
battery and completed visible confirmation. Lease shared with Music and suppresses
sensor starts, battery raw and sleep/restart during active audio.

## Evidence and enablement

Merchant 开发文档/watchy引脚定义.png: ES8311, I2C SDA12 SCL11, MCLK37,
BCLK18, WS1, DI10, DO2; NS4150B PA EN8; SD 1bit CLK4 CMD3 DAT0=5.
Merchant 示例代码/arduino/audio-test.zip: playback TX GPIO2, PA high,
ES8311 address 0x18 and vendor register values for 16k recording.
The playback example never captures microphone; GPIO10 direction and old
charge-status claim conflict (later GPIO46 reported by seller); GPIO40
low shown in sd_test.zip but not in pin table. Never drive uncertain GPIO40.
No copying vendor driver source. Existing SensorI2c uses Wire at 100kHz and
15ms timeout. Adapter reuses it, not reconfiguring shared bus. I2S legacy
driver uses bounded/nonblocking reads with six 256-sample DMA buffers.

**WATCHY_RECORDER_VERIFIED=0**. Default lock is intentional. Before any
explicit opt-in, verify connector routing and MIC data slot, 4.096MHz MCLK,
ES8311 ADC format/power/physical shutdown, GPIO10 vs charging signal,
SD rail ownership and writable TF identity, known battery guard, actual
card removal I/O latency and driver RX overflow behavior. If SD_MMC
requires GPIO40 after confirmation, implement a separately verified shared
rail owner. No automatic unlock, even after compile. No hardware tests
were performed. Don't claim robust bounded hardware shutdown through a
blocking SD driver until worst-case removal/error latency verified. No
credential, voice or private data in repository.

## Tests
test_recorder.cpp: synthetic PCM zero data only, no music. Covers default
lock, physical/visible confirmation, music lease conflict, exclusive-style
backend open, valid WAV sizes, manual completion, exact timeout, short
write, source startup/read fault, cancellation safety, card close failure,
pending file and unconfirmed microphone shutdown locking the lease.
