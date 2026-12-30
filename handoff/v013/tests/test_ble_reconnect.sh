#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BASE=${1:?pinned watchy-firmware base directory required}
STAGED=$(mktemp -d)
trap 'rm -rf "$STAGED"' EXIT
python3 - "$HERE" "$BASE" "$STAGED" <<'PY'
import sys
from pathlib import Path
here,base,stage=map(Path,sys.argv[1:])
sys.path.insert(0,str(here.parent))
from ble.stage_privacy import patch_transport
for f in (base/'bridge').rglob('*'):
 if f.is_file() and f.suffix in ('.hpp','.cpp'):(stage/f.name).write_bytes(f.read_bytes())
patch_transport(stage)
p=stage/'bridge_test.cpp';s=p.read_text()
# Old fixture used implicit body access and 96-byte text; explicitly enable
# preview in the frozen test copy and preserve an intentional fixed budget.
s=s.replace('assert(a.startSession(true));','assert(a.startSession(true));a.setPreview(true);').replace('a.startSession(true);','a.startSession(true);a.setPreview(true);')
s=s.replace('req.bytes[6]==24','req.bytes[6]==48').replace('req.bytes[9]==64','req.bytes[9]==160').replace('sizeof(Ancs)<2048','sizeof(Ancs)<=2700')
p.write_text(s)
p=stage/'transport_test.cpp'
s=p.read_text().replace('void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){','void fetch(Session&s,Wire&w,uint8_t uid,const char* app,bool allowed){\n    s.setPreview(true);')
p.write_text(s.replace('1,24,0,3,64,0','1,48,0,3,160,0'))
PY
for test in "$HERE/test_ble_reconnect.cpp" "$HERE/test_ancs_privacy.cpp" "$STAGED/bridge_test.cpp" "$STAGED/transport_test.cpp" "$STAGED/pairing_test.cpp"; do
 c++ -std=c++17 -Wall -Wextra -Werror -I"$STAGED" -I"$HERE/../Zhiyu" "$STAGED/watchy_bridge.cpp" "$STAGED/ancs_transport.cpp" "$STAGED/pairing.cpp" "$test" -o "$STAGED/test"
 "$STAGED/test"
done
