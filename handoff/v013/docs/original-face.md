# Optional official-style Watchy 7SEG

This is a third selectable face, based on the classic SQFMI 7_SEG dark
example: https://github.com/sqfmi/Watchy/blob/master/examples/WatchFaces/7_SEG/Watchy_7_SEG.cpp
(source blob 9ff254b647438c1a143a86cd76fa5478079e9543, MIT).
Existing DSEG artwork and shared icon assets are reused; source and font
licenses are included alongside the overlay. Chinese date and weekday are
localized. The original lower-right weather symbol becomes the notification
badge while retaining the temperature value. Unknown values remain unknown.

Settings > Display > Face cycles MiteOS -> Round -> Watchy -> MiteOS.
The USB diagnostic selectors are FACE STOCK, FACE D, and FACE ORIGINAL.
RTC journal keeps the existing magic/schema and uses unused bit 3, with
legacy preferences preserved; invalid dual-face combination fails closed.
Gray remains exclusive to the Round face. A face change triggers existing
forceFull once; per-minute Home policy and app/menu routes are otherwise unchanged.
No original hardware, direct weather calls, step counter, battery divider,
or old power management code is adopted.

Host framebuffer test traversed 1,440 times, 366 dates, weather/step extremes,
all battery states and unknown, notification substitution, non-Home safety
projection, and unavailable time. Existing display preference, settings
(1,038 frames), round face, notice list, steps and weather UI tests passed.
Host simulation is not panel ghosting or electrophoretic performance validation.
No device writes or flashing.

Final joint all-five-runtime + media + original-face build:
Arduino CLI 1.3.1, ESP32 core 3.3.5, existing 16MB DIO HWCDC app0, no PSRAM.
App size 1,742,927 bytes (55%); static RAM 107,516 bytes (32%);
remaining 220,164 bytes. All seven stage checks passed.
