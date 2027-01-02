#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stage=$(cd "$1" && pwd)
repo=$(cd "$HERE/../../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
git -C "$repo" show a874fefb1f8b6eb50005a3ab4c136dff2652b7ad:handoff/v013/Zhiyu/ppg_runtime.hpp | sed 's/namespace lab {/namespace oldlab {/' | sed '/^namespace ppg {/a using lab::ppg::WristWindow;using lab::ppg::Quality;using lab::ppg::QualityDetail;' > "$tmp/old_ppg_runtime.hpp"
cc -std=c99 -Wall -Wextra -Werror -O2 -I "$HERE/../steps" -c "$HERE/../steps/aos_step_detect.c" -o "$tmp/steps.o"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -DPPG_BASELINE_COMPARE -I "$tmp" -I "$HERE/step_mock" -I "$HERE/../Zhiyu" -I "$HERE/../steps" -I "$stage/dep_src" -I "$stage/Zhiyu/src" -I "$stage/Zhiyu" "$HERE/test_ppg_motion_timing.cpp" "$stage/Zhiyu/src/health.cpp" "$tmp/steps.o" -o "$tmp/run"
"$tmp/run"
