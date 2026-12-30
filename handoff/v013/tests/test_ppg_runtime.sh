#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 - "$HERE" "$TMP" <<'PY'
from pathlib import Path
from zipfile import ZipFile
import shutil,sys
here,tmp=map(Path,sys.argv[1:])
z=ZipFile(here.parent.parent/'Watchy-S3-v011-full.zip')
base=tmp/'base';target=tmp/'sketch';work=tmp/'work';(target/'src').mkdir(parents=True)
for f in z.namelist():
 if not f.startswith('watchy-firmware/') or f.endswith('/'):continue
 name=Path(f).relative_to('watchy-firmware')
 if str(name).startswith(('extensions/health/','ui/','portable/','hal/','power/')):
  p=base/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(z.read(f))
for d in ('ui','portable','hal','power'):
 if (base/d).exists():shutil.copytree(base/d,work/'dep_src'/d)
sys.path.insert(0,str(here.parent))
from health.stage_health import install
install(base,work,target)
PY
c++ -std=c++17 -Wall -Wextra -Werror -I"$TMP/sketch/src" -I"$TMP/work/dep_src" -I"$HERE/../Zhiyu" "$TMP/sketch/src/health.cpp" "$HERE/test_ppg_runtime.cpp" -o "$TMP/test"
"$TMP/test"
c++ -std=c++17 -Wall -Wextra -Werror -I"$HERE/../Zhiyu" "$HERE/test_ppg_background.cpp" -o "$TMP/test-bg"
"$TMP/test-bg"
