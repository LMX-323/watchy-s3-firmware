#!/usr/bin/env bash
set -euo pipefail
base=$1
shift
tests=$(cd "$(dirname "$0")" && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
shim=$base/ui/mite_theme_v2/upstream/host
mock=$base/target/expanded_locked/mock
cat "$shim/Arduino.h" "$mock/Arduino.h" > "$build/Arduino.h"
cp "$shim/Print.h" "$mock/esp_timer.h" "$mock/sdkconfig.h" "$build"
i=0
for stage in "$@"; do
  read -r -a includes < <(cat "$stage/include_flags.txt"; echo)
  flags=(-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100
         -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1
         -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1
         -Wno-multichar -Wno-overflow -Wno-literal-suffix -I"$build" "${includes[@]}")
  for source in "$stage"/Zhiyu/src/unit*.cpp; do
    g++ "${flags[@]}" -c "$source" -o "$build/$(basename "$source").o"
  done
  g++ "${flags[@]}" "$tests/test_stock_default.cpp" "$build"/*.o -Wl,--gc-sections -o "$build/test_stock"
  "$build/test_stock" >"$build/frame$i.raw"
  i=$((i+1))
done
cmp "$build/frame0.raw" "$build/frame1.raw"
echo 'PASS original and integrated stock defaults: 5 x 40,000 pixels exact'
