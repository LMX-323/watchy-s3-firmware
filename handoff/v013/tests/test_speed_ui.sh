#!/usr/bin/env bash
set -euo pipefail
base=${1:?original extracted Watchy archive}
stage=${2:?assembled integrated stage}
tests=$(cd "$(dirname "$0")"&&pwd)
build=$(mktemp -d);trap 'rm -rf "$build"' EXIT
shim=$base/ui/mite_theme_v2/upstream/host
mock=$base/target/expanded_locked/mock
cat "$shim/Arduino.h" "$mock/Arduino.h" > "$build/Arduino.h"
cp "$shim/Print.h" "$mock/esp_timer.h" "$mock/sdkconfig.h" "$build"
read -r -a includes < <(cat "$stage/include_flags.txt"; echo)
flags=(-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100 -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1 -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1 -Wno-multichar -Wno-overflow -Wno-literal-suffix -I"$build" "${includes[@]}")
for f in "$stage"/Zhiyu/src/unit*.cpp; do g++ "${flags[@]}" -c "$f" -o "$build/$(basename "$f").o";done
# D67 algorithm is host-only (no Arduino SPI shim needed for this translation
# unit). Link same actual renderer units and use actual displayed frame bytes.
# D67 hardware conditional suppressed only around that include in test source;
# retain ARDUINO mock flag for actual Mite renderer headers.
g++ "${flags[@]}" "$tests/test_speed_ui.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/test"
"$build/test"
