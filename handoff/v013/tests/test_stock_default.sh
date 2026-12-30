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
if grep -q WATCHY_NOTICE_LIST "$2/include_flags.txt"; then
  python3 - "$build/frame0.raw" "$build/frame1.raw" <<'PYEOF'
import sys
a,b=[open(p,'rb').read() for p in sys.argv[1:]]
assert len(a)==len(b)==25000
diff=0
for k in range(5):
 for y in range(200):
  for x in range(200):
   i=k*5000+y*25+x//8
   if (a[i]^b[i]) & (128>>(x%8)):
    assert 100<=x<191 and 73<=y<96,(k,x,y)
    diff+=1
assert diff>0
print("PASS original vs integrated stock: all 200,000 pixels exact outside intentionally redesigned radio/battery lane")
PYEOF
else
  cmp "$build/frame0.raw" "$build/frame1.raw"
  echo 'PASS original and integrated stock defaults: 5 x 40,000 pixels exact'
fi
