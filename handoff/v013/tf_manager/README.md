# USB TF maintenance
Integrated daily builds have a local USB CDC file manager. Do not mount TF on another host concurrently (not USB mass storage). No Wi-Fi/BLE file operations, partition/flash writes, format, recursive delete, or overwrite. Files are never sent to a network.
Switch to Home, exit music/reader/recording and health/step experiments, stop active timers / alarms and BLE/Wi-Fi, connect USB, close other serial programs, and wait for acknowledged display and 2s stable USB. The port must be the watch's verified COM port. Install pyserial if needed.
Examples (PowerShell, substitute actual local file and port; use quotes around Chinese names):
    
    python -m pip install pyserial
    python watchy_tf.py --port COM4 list /
    python watchy_tf.py --port COM4 mkdir /Books
    python watchy_tf.py --port COM4 put "M:\books\MY_BOOK.txt" "/Books/MY_BOOK.txt"
    python watchy_tf.py --port COM4 put "M:\books\MY_BOOK.txt.wci" "/Books/MY_BOOK.txt.wci"
    python watchy_tf.py --port COM4 list /PPGLOG
    python watchy_tf.py --port COM4 list /PPGLOG/01234567
    python watchy_tf.py --port COM4 get /PPGLOG/01234567/R00.BIN "M:\archive\01234567-R00.BIN"
    python watchy_tf.py --port COM4 delete /PPGLOG/01234567/R00.BIN "M:\archive\01234567-R00.BIN" --confirm
    python watchy_tf.py --port COM4 rename /Books/MY_BOOK.txt /Books/NewName.txt --confirm

mkdir requires a nonexistent directory with existing parent; list first. Only selected regular files, bounded approved asset/diagnostic roots, no hidden/system or traversal paths. UTF-8 paths encoded as hex (supports Chinese). Root regular files are filtered by permitted extensions; diagnostic roots include PPGLOG/STEPLOG. WCI names must match their book. Existing files must be explicitly archived then deleted before uploading a replacement; no overwrite.
Transfer uses CRC32 per 384-byte packet, offset acknowledgment, bounded idempotent retry, end-to-end length/CRC and full re-read before publishing upload or deleting a selected file. Downloads also compute a local SHA256 and reread local file before publication. The PC utility refuses local overwrites; NTFS/POSIX hardlink gives exclusive target publication. If hardlink unsupported, verified .watchy-part remains for manual inspection; no original is lost.
Each command session mounts only on explicit USB OPEN, owns the shared audio/storage lease exclusively and expires after 30s idle or 60min total. Physical key, USB disconnect, or CLOSE ends the session and releases the card. Failed uploads may leave unpublished hidden .watchy-upload-*.part, never silently deleted or exposed as a book/music/record. Do not retry an uncertain commit blindly: list first. No removal of unrelated TF entries.
Native host tests use temporary files only, no real TF writes:
    
    g++ -std=c++17 -O2 -Wall -Wextra test_tf.cpp -o /tmp/test_tf
    /tmp/test_tf
    python3 test_pc.py

Target SDK and physical transfer acceptance are independent; do not claim measured throughput/card reliability from host tests. First validate with disposable synthetic TXT via put/get/hash/explicit delete, then copy assets locally. Preserve diagnostic files until verified archive copies exist.

The PC sends long command frames in 128-byte segments with short pacing gaps; this avoids the observed HWCDC receive-ring overrun during physical 384-byte payload transfers. Listing returns absolute card paths.
Daily target reserves a 2048-byte HWCDC RX queue before Serial.begin; older 256-byte RX queues require host pacing.

For a large file use `resume SOURCE /Books/name.txt`. An interrupted upload retains its hidden uniquely tokened partial. Reissue the same source and destination after reconnect; the complete persisted prefix is checked on-device and against the source before append. The target only appears after full length and CRC readback. A different source, prefix mismatch, or existing final file fails closed. Never overwrite or silently remove a partial.

### Resume recovery hardening
New explicit PC sessions issue ABORT after OPEN while they hold the OS serial port lock: this resets abandoned in-memory transfer state even if a client crashed without physically unplugging, retaining any hidden part. Prefix mismatch or protocol failure also attempts ABORT, without deletion. Resume now uses a 128-bit SHA256-derived token scoped by exact destination spelling and local source SHA256; old 8-hex parts remain supported with explicit `resume SOURCE DEST --legacy-token` for a known earlier upload. New transfers do not choose the legacy token. No other concurrent TF host or serial client is supported.

Persisted length and EOF are checked at the end of prefix scan, before append, and again at full commit readback + rename. Download/existing-target verification also checks final EOF/length. This preserves the no-overwrite invariant and rejects detected appended tails or changed lengths. If COMMIT acknowledgment was lost and the exact target already exists, repeating the resumable command does a **read-only** GET comparison against the selected source, including each chunk CRC, entire length, CRC32, SHA256 and byte-for-byte comparison. An exact existing target succeeds without writing; differing data is refused and nothing is overwritten/deleted. Do not replace another user's file. This does not make CRC32 an authentication primitive, nor claim hot-swap-safe operation; do not remove the card during a USB session.
