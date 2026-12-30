#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
STAGED=$(mktemp -d)
trap 'rm -rf "$STAGED"' EXIT
python3 - "$HERE" "$STAGED" <<'PY'
import sys
from pathlib import Path
from zipfile import ZipFile
here,stage=map(Path,sys.argv[1:])
sys.path.insert(0,str(here.parent))
from ble.stage_privacy import patch_transport
z=ZipFile(here.parent.parent/'Watchy-S3-v011-full.zip')
for f in z.namelist():
 if f.startswith('watchy-firmware/bridge/') and f.endswith(('.hpp','.cpp')):
  (stage/Path(f).name).write_bytes(z.read(f))
patch_transport(stage)
# Regression tests previously assumed preview on; make this consent explicit in
# their temporary copies only. New tests independently verify default is off.
p=stage/'transport_test.cpp'
s=p.read_text().replace('void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){','void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){\n    s.setPreview(true);')
p.write_text(s.replace("1,24,0,3,64,0","1,48,0,3,160,0"))
PY
for test in "$HERE/test_ancs_privacy.cpp" "$STAGED/transport_test.cpp"; do
  c++ -std=c++17 -Wall -Wextra -Werror -I"$STAGED" "$STAGED/watchy_bridge.cpp" "$STAGED/ancs_transport.cpp" "$test" -o "$STAGED/test"
  "$STAGED/test"
done
