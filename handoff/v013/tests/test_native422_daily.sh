#!/usr/bin/env bash
# The public host test uses only fake bytes and a synthetic BMA bus; never
# requires, fetches or emits Bosch's proprietary stream.
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
stage=$(cd "${1:?generated daily stage, dep_src needed}" && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
cat > "$build/native422_blob_local.hpp" <<'HPP'
#pragma once
#include <stdint.h>
namespace lab { namespace native422blob { static constexpr uint8_t Config[6144]={}; }}
HPP
gcc -std=c11 -O2 -I"$here/steps" -c "$here/steps/aos_step_detect.c" -o "$build/aos.o"
g++ -std=c++17 -O2 -Wall -Wextra -Werror -DWATCHY_NATIVE422_DAILY=1 -I"$here/tests/step_mock" -I"$build" -I"$here/Zhiyu" -I"$here/steps" -I"$stage/dep_src" "$here/tests/test_native422_daily.cpp" "$build/aos.o" -o "$build/test"
"$build/test"
