#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BASE=${1:?pinned watchy-firmware path}
STAGED=$(mktemp -d)
trap 'rm -rf "$STAGED"' EXIT
python3 - "$HERE" "$BASE" "$STAGED" <<'PY'
from pathlib import Path
import sys
here,base,stage=map(Path,sys.argv[1:])
sys.path.insert(0,str(here.parent))
from ble.stage_privacy import patch_transport
from weather.stage_shortcuts import patch_transport as shortcuts
for f in (base/'bridge').rglob('*'):
 if f.is_file() and f.suffix in ('.hpp','.cpp'):(stage/f.name).write_bytes(f.read_bytes())
patch_transport(stage);shortcuts(stage)
p=stage/'transport_test.cpp'
s=p.read_text().replace('void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){','void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){\n    s.setPreview(true);')
p.write_text(s.replace('1,24,0,3,64,0','1,48,0,3,160,0'))
PY
for test in "$HERE/test_ble_reconnect.cpp" "$HERE/test_shortcut_sync.cpp" "$HERE/test_ancs_privacy.cpp" "$STAGED/transport_test.cpp" "$STAGED/pairing_test.cpp"; do
 c++ -std=c++17 -Wall -Wextra -Werror -DWATCHY_SHORTCUT_SYNC=1 -I"$STAGED" -I"$HERE/../Zhiyu" "$STAGED/watchy_bridge.cpp" "$STAGED/ancs_transport.cpp" "$STAGED/pairing.cpp" "$test" -o "$STAGED/test"
 "$STAGED/test"
done
