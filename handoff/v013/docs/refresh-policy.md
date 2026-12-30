# Watchy-S3 D67: page-aware black/white refresh

Base: 7639e6e, physical handoff a3205ac (GDEH0154D67, 200×200).
Changes do not alter any menu pixels, reverse highlight, gray LUT, display pin,
supply setting, frame polarity, or C2 behavior.

- If partial is enabled and both RAM banks are trustworthy, a dirty black/white
  application page uses the existing 0xFC differential sequence regardless of its
  dirty-window size, update count or age. No changed bytes means no transaction.
- The page ID is the actual rendered page, not navigation revision/focus. On
  settings pages the settings subpage ID is included; selections, menu/list
  pagination and note selection are explicitly not page IDs.
- The last actual page/subpage ID is committed only after real panel ACK (or
  synchronous no-op when its pixels are already known identical). A different
  application page ID forces one full target frame, even if bytes match. The
  explicitly classified Settings family (root / computer / display / Bluetooth /
  Wi-Fi / battery) is the only exception: with partial enabled, black/white and
  known synchronized RAM, crossing these subpages is ordinary 0xFC partial,
  regardless of window size, age or count. Identical same-family frames skip
  the waveform; no old-page cleaning frame. All other app boundaries remain full.
- Watchface and test patterns retain the existing limits. Disabled partial,
  gray/mono and user display mode shifts, unknown RAM, deep sleep first frame,
  driver faults and deliberate security erasure remain protected. Serial
  REFRESH / diagnostic PATTERN remains available as explicit operator overrides.
- Trace adds scope (0=legacy;1=home;2=app;3=pattern), view and subpage; reason
  same-page / page-transition; 32-bit consecutive partial count (no 8-bit wrap).
  BLE ordinary updates and Wi-Fi changes dirty only; disappearance of shown
  private notification content or a passkey can intentionally force full erase.

## Waveform evidence and decision
- [Good Display exact panel listing](https://www.good-display.com/product/208.html)
  specifies 200×200 SSD1681, approximately 0.3 s partial and 3 s full, and offers
  [ESP32 reference sample](https://www.good-display.com/companyfile/363.html).
- [GxEPD2 exact GDEH0154D67 driver](https://github.com/ZinggJM/GxEPD2/blob/master/src/epd/GxEPD2_154_D67.cpp)
  uses the same OTP activation (0x22=0xFC, 0x20), synchronized previous/current
  RAM, and full first frame. This supports current implementation, not an
  external replacement waveform. Other panel SSD1681 LUTs are not equivalent.
- [Good Display waveform FAQ](https://www.good-display.com/faq/1.html) explains
  lot/temperature-specific waveforms; no independently supported replacement
  for the exact panel's black/white partial mode was established. We therefore
  retain 0xFC as reference/default. Neither temperature override, arbitrary
  voltage/PLL changes nor a borrowed LUT is applied. Manufacturer notes
  afterimage accumulates with partial operations; this UI policy trades that
  for fluidity with full refresh at actual page changes. Inspect physical
  afterimages and stop if visibly worsening. No new waveform performance claim.

## Host and physical test
Run `g++ -std=c++17 -O2 tests/test_d67.cpp -o /tmp/test_d67 && /tmp/test_d67`.
The mock logs exact SPI commands and simulates BUSY, not optical ink. Includes
260 large same-page partial updates, >300 s age, same-image page transitions,
settings subpages, unchanged no-op, home count/age/area, gray/exclusive policy,
post-hibernate and fresh deep-wake baseline. 
Codex should test menu movement >5, both grid pages and settings list pagination,
wait >300 s, then move again; trace same-page/0xfc and unchanged no-op. Enter
each app/settings subpage, then Back, trace exactly one page-transition/0xf7
per displayed target. Compare with prior glass and record W2B/B2W and BUSY
timings under same light; preserve unchanged watchface count/time/area,
gray recovery, partial OFF and deep wake. Baseline physical timings in report
were partial BUSY 395 ms, full ~2050 ms, gray ~5510 ms; actual new glass/timings
require physical observation, not host simulation. Do not flash without the
existing backup and app-only verification protocol.

## Build integration
`stage_refresh.patch_entry(target/'Zhiyu.ino')` runs after radio, battery,
and settings overlays. Source driver and tests are replacements to baseline.
No physical operation or GitHub mutation performed by this implementation agent.

Privacy exception: an acknowledged or in-flight frame exposing a selected
notification body (tracked by UID only) or pairing code is erased by one
full refresh when the content is deleted/hidden, trust disconnects, or the
pairing challenge changes. Ordinary notification/status updates stay dirty-only
and same-page partial. Pending erase is cleared only on confirmed display ACK.


## Settings-family refinement and one-click confirm

Based on PR5 commit `8f9d50a10b94560ccbfb0c855e2d8b77984c7f27`. Actual
navigation page plus Settings subpage remain in every trace. Scope=2 app and
family=1 Settings identifies only the explicitly allowed family; reason
`same-family` denotes subpage partial and `same-page` denotes regular
same-page partial. In-flight refresh retains the last ACK state; identical
family no-op has a separate logical ACK line and does not alter physical BUSY
trace. Security/credential/notification erase, forced display preferences,
unknown RAM, gray, partial OFF and fresh wake still full or fail closed.

Single confirmation on a moving settings selection stores one physical edge,
bound to logical page, focus, navigation revision, action and displayed option
value, and executes only after the exact frame is ACKed and no pending draw
or display mode exists. A pending selection is cancelled on another navigation
event, change in focus/action/value, back, leaving Settings, chord, fault,
a privacy emergency erase, or after 8 s. Repeated/held confirmation does not queue another action.
If frame already stable, confirmation is immediate. Deferred actions are limited
to submenu opens and ordinary display/maintenance choices; BLE pair/forget/
preview/radio and Wi-Fi radio authorization still require a fresh physical
confirmation on an already ACKed frame, including existing visible token
guard. No new radio or privilege is introduced.

UP/DOWN uses the existing debounce and logical focus. During display BUSY,
multiple movement events update the latest focus with dirty=true; no frame
queue. Once BUSY completes, the current final target renders. Test rapid
movement while previous frame is active and confirm after ACK. The existing
150ms coalescing and no SPI speed/LUT change remain.

Real-device checks (not cloud host measurements):
1. Record key press timestamp, trace reason/scope/page/subpage/family,
   dirty_window, ram_bytes, refresh_high_ms and key→ACK total latency.
2. Compare same-page small selector move, list pagination, entering/exiting
   each Settings subpage (including identical same-family no-op), and true
   Settings→grid/app transitions. Partial family should use 0xFC, cross app
   0xF7, one transaction for final target, no old-page cleaning. Historical
   report: partial BUSY ~395ms/full ~2050ms; these are not new key→ACK timings.
   Large partial areas may require more RAM bytes over three transfers and
   more total time even with identical waveform high time.
3. Rapid DOWN/DOWN/UP and one MENU while previous frame BUSY, ensure final
   highlight ACK then exactly one submenu/ordinary toggle, no second tap.
   Check stable MENU immediate, held/repeated, BACK cancellation, >8s timeout
   and changed option invalidation. Verify no deferred pair/forget/preview/
   Wi-Fi activation; explicit security erase still full.
4. Partial OFF, gray, display mode changes, unsupported RAM baseline/deep wake
   and BUSY faults remain protected. Do not accept an optical result based on
   host test alone; inspect afterimages at same lighting.
