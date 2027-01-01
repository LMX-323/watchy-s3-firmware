# Streaming MP3 adapter

Reuses the same **dr_libs / dr_mp3** upstream version pinned by Watch206, without
copying its board-specific audio driver. The original upstream header is
unmodified (commit `dfbebc36e7a17a0f9511798c1bd77d96f0e74413`, blob
`9cd8fcae6cefe6fed2e59960612d199ed539aa2b`); MIT-0 selected. See the
adjacent license and source notices. No music tracks are distributed.

- `Mp3Stream<File>::open(File&)`, `readStereo(int16_t*, unsigned)`,
  `close()`. The caller owns and closes the local file, **after** the decoder.
  Read returns a positive stereo frame count, zero at clean EOF or negative
  on an input, allocation, format transition or decoder failure. Discard the
  output block on a negative result.
- MPEG Layer III mono and stereo 8/11.025/12/16/22.05/24/32/44.1/48 kHz;
  fixed 44.1 kHz stereo 16-bit output through a small stateful linear
  resampler. Mono is duplicated; both channels use the existing 1/12
  attenuation. The board still uses its current fixed ES8311 clock registers
  and I2S driver configuration. Linear interpolation is a deliberately
  lightweight first version, not audiophile-grade anti-aliasing.
- Local TF card only. No path APIs, cover art/metadata allocations, full-song
  decoding, seek table, background playback or network audio.
- One dynamically allocated decoder state (~32 KiB on x64 host; target may
  differ), one compressed-data buffer capped at 32 KiB; wrapper 592 B in
  the host build, plus the existing player PCM/I2S buffers. Decoder
  allocations are released on every close or failed open. Normal initial
  compressed chunk 16 KiB; at most 128 KiB underlying reads/open, 64 KiB/
  output call; per-call output limited to 512 frames. A large or corrupt
  tag is not decoded into RAM; seek operations are bounded too.
- Clean EOF and VBR/gapless metadata use the upstream decoder; malformed,
  changed-rate/channel, short card reads and truncated declared-length
  streams fail closed. Unknown-length damaged final frames can be treated
  as EOF by the underlying compressed decoder, not repaired or rewritten.
- The existing audio lease, idle/radio/health/battery guards, conservative
  DAC/PA setting, stop verification and 10-minute playback limit remain
  authoritative. MP3 CPU load, transient heap, uninterrupted I2S timing,
  audible quality, physical output and card removal still require target
  testing before unlocking the shared audio hardware acceptance gate.

## Regression

`test_mp3_stream.cpp` constructs silent MPEG Layer III frames programmatically,
without any copyrighted recording, and tests all 18 rate/channel combinations,
exact resampled output duration across uneven buffer splits, repeated cleanup,
out-of-file ID3 seek, bounded long invalid input, output cap, and synthetic
short card reads after a successful open. It compiles with C++11 and the
separate `dr_mp3_impl.cpp`.

```sh
g++ -std=c++11 -O2 -Wall -Wextra -I. test_mp3_stream.cpp dr_mp3_impl.cpp -o test_mp3
./test_mp3
```

The test only proves the portable adapter path. It does not claim actual
ESP32-S3/I2S playback, performance or energy measurements.
