#!/usr/bin/env bash
# Run the ordinary daily candidate against its actual staged entry, offline.
# No USB, serial interaction, firmware upload, or TF write.
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
base=$(cd "${1:?extracted pinned base}" && pwd)
stage=$(cd "${2:?generated --daily stage}" && pwd)
export PYTHONDONTWRITEBYTECODE=1
build=$(mktemp -d); trap 'rm -rf "$build"' EXIT
cd "$here"
for name in daily_release date_optical_stage combined_stage info_stage music_direct_stage power_stage ppg_wrist_stage d8b_daily_stage sensor_experiments_stage settings_stage transport_stage; do
 case $name in daily_release) f=tests/check_daily_release.py;; *) f=tests/check_${name}.py;; esac
 python3 "$f" "$stage"
done
python3 time_sync/check_stage_time.py "$stage"
# Compile exact staged portable rendering units once, then reuse them for all UI checks.
shim=$base/ui/mite_theme_v2/upstream/host
mock=$base/target/expanded_locked/mock
cat "$shim/Arduino.h" "$mock/Arduino.h" > "$build/Arduino.h"
cp "$shim/Print.h" "$mock/esp_timer.h" "$mock/sdkconfig.h" "$build"
read -r -a includes < <(cat "$stage/include_flags.txt"; echo)
flags=(-std=c++11 -Os -ffunction-sections -fdata-sections -DARDUINO=100 -DARDUINO_ARCH_ESP32=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DARDUINO_USB_MODE=1 -DWATCHY_EXPANDED_DIAGNOSTIC_ONLY=1 -DWATCHY_MITE_DEPENDENCY_DIAGNOSTIC_ONLY=1 -Wno-multichar -Wno-overflow -Wno-literal-suffix -I"$build" "${includes[@]}")
for f in "$stage"/Zhiyu/src/unit*.cpp; do g++ "${flags[@]}" -c "$f" -o "$build/$(basename "$f").o"; done
for f in tests/test_original_face.cpp tests/test_empirical_ui.cpp tests/test_settings_list.cpp tests/test_alignment.cpp tests/test_health_ui.cpp tests/test_info_view.cpp tests/test_notice_list.cpp tests/test_ble_view.cpp tests/test_weather_view.cpp tests/test_step_ui.cpp tests/test_speed_ui.cpp tests/test_display_settings.cpp music/test_music_render.cpp timing/tests/test_timing_view.cpp; do
 echo "=== $f"; g++ "${flags[@]}" "$f" "$build"/*.o -Wl,--gc-sections -o "$build/test"; "$build/test"
done
# Independently compile portable runtime regressions with strict warnings where possible.
for f in tests/test_face_picker.cpp tests/test_settings_confirm.cpp tests/test_power_ledger.cpp tests/test_sleep.cpp tests/test_d67.cpp tests/test_ppg_background.cpp tests/test_ppg_quarter.cpp timing/tests/test_timing.cpp music/test_music.cpp music/test_m3u_compat.cpp audio_record/test_recorder.cpp time_sync/test_phone_time.cpp time_sync/test_cts_transport.cpp; do
 echo "=== $f"; g++ -std=c++17 -O2 -Wall -Wextra -I"$stage/Zhiyu" -I"$stage/dep_src" "$f" -o "$build/test"; "$build/test"
done
for f in tests/test_battery.cpp tests/test_battery_review.cpp tests/test_battery_runtime.cpp tests/test_battery_usb_guard.cpp tests/test_empirical_battery.cpp tests/test_health_coexist.cpp; do
 echo "=== $f"; g++ -std=c++17 -O2 -Wall -Wextra -Itests/battery_mock -I"$stage/Zhiyu" -I"$stage/dep_src" "$f" -o "$build/test"; "$build/test"
done
g++ -std=c++11 -O2 -Wall -Wextra -Imusic/mp3 music/mp3/test_mp3_stream.cpp music/mp3/dr_mp3_impl.cpp -o "$build/test"; "$build/test"
python3 music/test_music_tool.py
bash tests/test_ppg_runtime.sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$stage/Zhiyu/src" -I"$stage/Zhiyu" -I"$stage/dep_src" tests/test_d8b_acquisition.cpp -o "$build/test"; "$build/test"
g++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$stage/Zhiyu/src" -I"$stage/Zhiyu" -I"$stage/dep_src" "$stage/Zhiyu/src/health.cpp" tests/test_ppg_d8b_runtime.cpp -o "$build/test"; "$build/test"
g++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$stage/Zhiyu/src" -I"$stage/dep_src" health/daily_d8b/test_wrist_reference.cpp -o "$build/test"; "$build/test"
bash tests/test_ppg_motion_timing.sh "$stage"
bash tests/test_ppg_settling.sh "$stage"
bash tests/test_ancs_privacy.sh
bash tests/test_ble_reconnect.sh "$base"
bash tests/test_shortcut_sync.sh "$base"
echo 'PASS complete daily host release suite; no device acceptance implied.'
