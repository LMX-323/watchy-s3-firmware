# Watchy-S3 basic reliability candidate

Base 4bd7bafa2e1535fc951a38aa815ae25c4c3cb5ef.

## Buttons
A normal Menu/Back tap may dispatch after its stable physical release;
a held key, overlapping keys, latched wake or possible maintenance chord
keeps the existing arbitration and safety guards. Existing 40ms debounce,
160ms wake/chord arbitration, 1.2s maintenance chord, partial refresh and
panel ACK remain unchanged. In the same synthetic trace, the old
implementation dropped Menu then Up; the revised one emitted both.
Fast 5ms awake polling is used only during an observed key transition;
the existing 20ms idle path remains for fully released keys.

## BLE
Transport epoch fences stale notification and shortcut readiness following
rapid disconnect/reconnect, including an overwritten Down snapshot.
Backoff restarts only after drain settles, trust loss latches, and two
automatic retries with existing 3s/15s delays and 60s stable budget reset
are unchanged. Existing pairing, privacy, preview and low-power policy
remain intact. No added wake timers or network communication.
Real iPhone reconnect, pairing, notification and current tests remain pending.

## On-device acceptance
Record key-to-frame ACK and repeated Menu/Up/Down/Back traces with ordinary
presses, overlap/chord and deep sleep wakes. Confirm current page and
Settings single confirm, existing partial/full-refresh boundary, no stale
input/notification contents. On iPhone, test normal out-of-range/reconnect,
permission changes and trusted-bond loss; no re-enrollment automatically.
Verify no extra wake or write, no fabricated battery or health readings.
No hardware access, partition edits, or flash operation in this work.

## Diagnostics and build evidence
The fault_ui overlay is applied only to the full five-runtime daily stage.
No new battery cutoff or guessed charging/ADC parameters. See
../fault_ui/README.md for details and host test invocation.
Actual Arduino CLI 1.3.1 / ESP32 core 3.3.5 target build passed:
1,698,979 B app, 101,572 B static RAM, 226,108 B remaining.
Seven combined staged checks passed; 15 battery reasons, 10 PPG failures,
6 TF states, step states and 1,038 Settings render frames passed on host.
No device or hardware settings changed.
