#!/usr/bin/env bash
# Run with the original extracted watchy-firmware and --face d work directory.
set -euo pipefail
base=${1:?expected path to watchy-firmware}
stage=${2:?expected staged directory}
tests=$(cd "$(dirname "$0")" && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
shim=$base/ui/mite_theme_v2/upstream/host
mock=$base/target/expanded_locked/mock
cat "$shim/Arduino.h" "$mock/Arduino.h" > "$build/Arduino.h"
cp "$shim/Print.h" "$mock/esp_timer.h" "$mock/sdkconfig.h" "$build"
read -r -a includes < <(cat "$stage/include_flags.txt"; echo)
flags=(-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100
       -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1
       -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1
       -Wno-multichar -Wno-overflow -Wno-literal-suffix -I"$build" "${includes[@]}")
for source in "$stage"/Zhiyu/src/unit*.cpp; do
  g++ "${flags[@]}" -c "$source" -o "$build/$(basename "$source").o"
done
for test in test_face_d test_maintenance test_display_settings; do
  g++ "${flags[@]}" "$tests/$test.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/$test"
done
"$build/test_maintenance"
"$build/test_display_settings"
if grep -q WATCHY_DISPLAY_SETTINGS "$stage/include_flags.txt"; then
  g++ "${flags[@]}" "$tests/test_alignment.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/test_alignment"
  "$build/test_alignment"
  g++ "${flags[@]}" "$tests/test_settings_list.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/test_settings_list"
  "$build/test_settings_list"
fi
"$build/test_face_d" "$build/input.raw"
g++ -std=c++17 -Wall -Wextra -Werror "$tests/test_d67.cpp" -o "$build/test_d67"
"$build/test_d67" "$build/input.raw" "$build/face.pgm"
expected=fcad4af82e35dd9a07df0b4c40161e5cd1171b5040ba3395e19daff721f35227
if grep -q WATCHY_NOTICE_LIST "$stage/include_flags.txt"; then
  # Exact current c5f2026 reference and information UI render byte-identically;
  # Home intentionally has no visible corner labels in this existing theme.
  expected=bda627eb7c907e36cc8ace8762d1adfa9e3907815576927d2c37b2b3589cdb2a
fi
echo "$expected  $build/face.pgm" | sha256sum -c -
if [[ -n ${3:-} ]]; then cp "$build/face.pgm" "$3"; fi
