#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stage=$(cd "$1" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -Wall -Wextra -Werror -O2 -DWATCHY_PPG_CAPTURE=1 -I "$HERE/../Zhiyu" -I "$stage/dep_src" -I "$stage/Zhiyu/src" -I "$stage/Zhiyu" "$HERE/test_ppg_runtime.cpp" "$stage/Zhiyu/src/health.cpp" -o "$tmp/run"
"$tmp/run"

cc -std=c99 -Wall -Wextra -Werror -O2 -I "$HERE/../steps" -c "$HERE/../steps/aos_step_detect.c" -o "$tmp/steps.o"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -DWATCHY_PPG_CAPTURE=1 -I "$HERE/step_mock" -I "$HERE/../Zhiyu" -I "$HERE/../steps" -I "$stage/dep_src" -I "$stage/Zhiyu/src" -I "$stage/Zhiyu" "$HERE/test_ppg_motion_timing.cpp" "$stage/Zhiyu/src/health.cpp" "$tmp/steps.o" -o "$tmp/motion"
"$tmp/motion"
