#!/usr/bin/env bash
set -euo pipefail
base=${1:?expected path to watchy-firmware}
stage=${2:?expected weather staged directory}
tests=$(cd "$(dirname "$0")" && pwd)
build=$(mktemp -d);trap 'rm -rf "$build"' EXIT
shim=$base/ui/mite_theme_v2/upstream/host
mock=$base/target/expanded_locked/mock
cat "$shim/Arduino.h" "$mock/Arduino.h" > "$build/Arduino.h"
cp "$shim/Print.h" "$mock/esp_timer.h" "$mock/sdkconfig.h" "$build"
read -r -a includes < <(cat "$stage/include_flags.txt"; echo)
flags=(-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100
 -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1
 -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1
 -Wno-multichar -Wno-overflow -Wno-literal-suffix -I"$build" "${includes[@]}" -I"$stage/Zhiyu")
for source in "$stage"/Zhiyu/src/unit*.cpp; do
 g++ "${flags[@]}" -c "$source" -o "$build/$(basename "$source").o"
done
g++ "${flags[@]}" "$tests/test_info_view.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/test_info_view"
"$build/test_info_view"
