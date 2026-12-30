# v0.13 integrated visual alignment
Only the integrated build enables this source overlay; legacy stock and D builds are unchanged. Original glyph assets remain unmodified. The 112-file pinned input manifest is checked before overlay application; each edited source file is independently hash-guarded.

- Compact mixed CJK and ASCII UI rows align the optical middle of a 12px Chinese character with the 8px Latin cap/digit: shift the entire Latin run up 2px. The 24px heading adjusts by 4px. Pure prose/Latin, native lower-case descenders, original Date and tabular Numeric font behavior stay intact. Existing text widths, wrapping, privacy checks and layout are retained. No additional font assets.
- Fixed UI labels use actual bearing/ink-box horizontal centering while preserving text box limits; pure Latin grid names share the CJK row middle.
- Button labels share a constant visual row with each icon's real ink centered inside its existing 20px slot. Original icons and actions are preserved.
- No changes to display preferences, refresh waveforms, sleep behavior, peripherals or hardware I/O.

Testing: use the integrated build and existing tests/test_face_d.sh; it invokes test_alignment.cpp only when WATCHY_DISPLAY_SETTINGS is present. The pixel tests check Latin run shifts at Small/Heading, CJK continuity, Date preservation, selected optical label center and all four icon slots. Host simulation only; physical display still needs user acceptance.

Menu page counter retains its original FreeSans typeface; move its baseline down six pixels (15 to 21) so both page numbers share the header-label optical midline.
