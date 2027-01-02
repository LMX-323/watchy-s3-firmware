# Watchy-S3 media hub

Daily overlay: the application grid has one Music entry with the upstream music
note icon. Selecting it opens playlists directly; the former TF capacity hub is
removed. The card mount starts only after the Music screen is acknowledged.
The browse gate is separate from playback; BLE notifications can remain active
while browsing subject to existing battery, sensor and Wi-Fi constraints. If the card or conditions are unavailable, show a readable status and
retry row instead of silently ignoring the selection. BACK exits the list to
Grid. Shared format follows [Watch206 sheets.inc](https://github.com/LMX-323/ESP32-S3-Watch206/blob/main/music/sheets.inc): `Playlists/*.m3u8`, UTF-8 contents with
`#EXTM3U` and relative card paths like `../Music/Album/Track.mp3`. 32 named
playlists and up to 128 entries per selected list, preserving ordering and
repeats. Missing/unsafe entries never trigger arbitrary path access. A valid
path is re-read and matched before opening. The legacy `/watchy_music/01..16`
numeric folders remain supported with up to 24 WAV/MP3 files; new numeric
playlists are created only as `Playlists/01.m3u8` etc, by explicit confirmation.
Shared playlist labels are names of M3U8 files; no copy of audio is made.

The preceding physical ADC CSV recovery established working slot 1, 1-bit SDMMC
4/3/5 and GPIO40 low card power on this specific board. This change uses that
wiring only during explicit Music/USB rename access, releases GPIO40 on exit,
requests slot-specific SDK teardown, sets no-format and does not automatically
write or retry failed mounts. A VFS mount is not hardware read-only. The new
VFS path still needs local card insertion/removal and subsequent key/boot tests.
No general external GPIO role or vendor charging circuitry is assumed.

Audio output is independent and still defaults to WATCHY_MUSIC_HW_VERIFIED=0.
Track selection reports playback unverified until codec, PA, I2S and shutdown
are tested by local Codex. Preserve conservative attenuation, 10-minute cap,
1-second I/O watchdog, exclusive lease and battery/radio/sensor guards. No
background audio or automatic resume. The daily source includes the browse
path; verifying TF electrical operation does not prove playback safety.

## User-provided WAV and MP3

44.1 kHz 16-bit little-endian PCM RIFF mono/stereo (mono expanded to stereo),
bounded buffers + 8x256 I2S DMA, no PSRAM or unbounded decoder. MP3 is decoded in bounded streaming buffers and resampled to 44.1kHz if needed (see `mp3/README.md`). FLAC remains unsupported. A locally installed FFmpeg can convert a user-owned file:
`ffmpeg -i INPUT -ac 1 -ar 44100 -c:a pcm_s16le output.wav`. No copyrighted audio
included or retrieved. Host tests use synthetic samples only.

## PC tool

Examples (dry runs by default, explicit --apply needed):

* `python watchy_music.py D:/ shared-list`
* `python watchy_music.py D:/ shared-create 1 --apply`
* `python watchy_music.py D:/ shared-rename 1 "自定义歌单" --apply`
* `python watchy_music.py D:/ list` (legacy folders)
* `python watchy_music.py D:/ create 1 --apply`
* `python watchy_music.py D:/ add 1 C:/Music/silence.wav --apply`
* `python watchy_music.py D:/ rename 1 "测试歌单" --apply`
* `python watchy_music.py COM4 usb-rename 1 "测试歌单" --apply`

Last command communicates via direct local USB serial, requires pyserial,
home page healthy and idle, USB and a mounted-capable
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
verify speaker path, conservative volume, card VFS teardown and safe stop,
then decide whether to enable. Test silence first, short synthetic tone later.

Integrated empirical-battery builds allow TF shelf/playlist browsing with a valid estimated reserve >=20%, including stable ADC saturation; unknown or zero safety bars remain blocked offline. This does not unlock the playback hardware or change sensor/charging interlocks.
