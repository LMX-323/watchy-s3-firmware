# Watchy-S3 media hub

Independent staged overlay; source/main and physical TF untouched. The default
build exposes the hub but `WATCHY_MUSIC_HW_VERIFIED=0` keeps card mount, folder
creation, rename and audio hardware disabled. Only local hardware acceptance may
set that macro=1. This is not a released playback implementation yet.

## Layout and controls

Grid **Storage** -> Music/TF card (mount diagnostic reports capacity; no format).
UP/DOWN choose; MENU selects; BACK returns. Music lists numeric folders 01–16;
+ Playlist -> explicit second MENU creates the first unused folder, no files.
Each folder accepts up to 24 ASCII-safe `.wav` tracks, sorted by filename.
MENU starts a track; MENU or BACK stops. EOF returns to track list. No autoplay,
no background playback, no streaming network, no automatic resume. Playing
requires USB or known nonempty battery, sensor schedules off, inactive radios;
10-minute hard play limit and 1-second no-progress timeout. No new sleep wakes.

## Audio and TF evidence

Merchant audio-test.ino documents ES8311 codec I2C 0x18 (12/11), MCLK37 BCLK18
WS1 ESP TX2, speaker PA8 active-high, 44.1 kHz 16-bit stereo. Register setup is
an isolated implementation using device register values, not a bundled copy of
merchant driver. PA initially low, verified codec registers before enabling;
attenuation is fixed both in software (1/12 scale) and conservative codec volume.
Speaker/clock/codec waveform, actual volume, thermal and current limits, codec
shutdown readback, card removal and I/O blocking have not been verified on the
watch. SDMMC one-bit pins 4/3/5 from merchant sd_test; GPIO40 was driven low by
that demo but scope is not proven, therefore this module never drives it.
A card dependent on that unverified rail will fail mount. No format-on-failure.
Ordinary FAT mount is not a strict read-only probe. Shared recorder Lease owns
TF/I2S exclusively; sensor and radio guards apply.

## User-provided WAV only

44.1 kHz 16-bit little-endian PCM RIFF mono/stereo (mono expanded to stereo),
bounded buffers + 8x256 I2S DMA, no PSRAM or unbounded decoder. MP3/FLAC are not
supported. A locally installed FFmpeg can convert a user-owned file:
`ffmpeg -i INPUT -ac 1 -ar 44100 -c:a pcm_s16le output.wav`. No copyrighted audio
included or retrieved. Host tests use silence only.

## PC tool

Examples (dry runs by default, explicit --apply needed):

* `python watchy_music.py D:/ list`
* `python watchy_music.py D:/ create 1 --apply`
* `python watchy_music.py D:/ add 1 C:/Music/silence.wav --apply`
* `python watchy_music.py D:/ rename 1 "测试歌单" --apply`
* `python watchy_music.py COM4 usb-rename 1 "测试歌单" --apply`

Last command communicates via direct local USB serial, requires pyserial,
verified firmware enabled, home page healthy and idle, USB and a mounted-capable
card; radio/sensor owner must be idle. DTR/RTS disabled before port open. Command
is `MUSIC NAME 01 <hex UTF-8>`; ASCII hex payload 1–47 UTF-8 bytes, no arbitrary
file paths. Status is OK or REJECTED; timeout must be inspected before retry.
Offline PC commands operate only given card root, reject symlinks/junctions,
no path escapes/no overwrites of WAVs. All renamed labels (PC or serial) are
immutable CRC-32 checked `name.01.txt` through `name.16.txt`; latest valid is
used, torn version retained but ignored. Legacy optional `name.txt` is read
as fallback; absent label displays 01 etc. 16 rename generations per playlist,
then manually archive old label versions offline; no automatic delete. Tracks
names ASCII, playlist names valid UTF-8 and limited 47 bytes; unsupported font
glyphs follow the existing dynamic preview fallback. No data sent to network.

## Integration

Apply recorder first, then `music.stage_music.install(target)` returning
`-DWATCHY_MUSIC_RUNTIME=1`, followed by `music.stage_music.patch_entry(target/'Zhiyu.ino')`.
The included direct USB parser hook expects the standard full daily WiFi build.
No standalone PSRAM configuration, partition changes, NVS, flash or COM actions
performed here. Local acceptance must compile default and enabled flag variants,
verify speaker path, conservative volume, pin/rail scope, FAT I/O and safe stop,
then decide whether to enable. Test silence first, short synthetic tone later.
