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
- The last page ID is committed only after the real panel ACK. A different page
  ID forces a single full target frame, even if frame bytes match. Back into a
  prior page is also a transition. There is no cleaning frame for the old page.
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
