#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
stage=$(cd "$1" && pwd)
repo=$(cd "$HERE/../../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
base=1cfd749291c868f06cd98484ee9e41237ec9445e
git -C "$repo" show "$base:handoff/v013/Zhiyu/ppg_quality.hpp" | sed 's/namespace lab {/namespace baseline_lab {/' > "$tmp/baseline_ppg_quality.hpp"
git -C "$repo" show "$base:handoff/v013/Zhiyu/ppg_runtime.hpp" | sed 's/namespace lab {/namespace baseline_lab {/' | sed 's/"ppg_quality.hpp"/"baseline_ppg_quality.hpp"/' | sed '/^namespace ppg {/a using lab::ppg::MotionGate;using lab::ppg::MotionIssue;' > "$tmp/baseline_ppg_runtime.hpp"
c++ -std=c++17 -Wall -Wextra -Werror -O2 -DPPG_SETTLING_COMPARE -I "$tmp" -I "$HERE/../Zhiyu" -I "$stage/dep_src" -I "$stage/Zhiyu/src" -I "$stage/Zhiyu" "$HERE/test_ppg_runtime.cpp" "$stage/Zhiyu/src/health.cpp" -o "$tmp/run"
"$tmp/run"
