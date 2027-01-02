#!/usr/bin/env python3
"""Stage the exact prior 112-file ZLabs input, STOP before host simulator patch, add only v0.13 real firmware entry. No flash or network access."""
import argparse, os, pathlib, shutil, hashlib, subprocess
P=pathlib.Path
a=argparse.ArgumentParser()
a.add_argument('--base',type=P,required=True,help='extracted original watchy-firmware folder')
a.add_argument('--mite',type=P,required=True)
a.add_argument('--gfx',type=P,required=True)
a.add_argument('--work',type=P,required=True,help='new empty output directory')
a.add_argument('--entry',type=P,default=P(__file__).resolve().parent/'Zhiyu')
a.add_argument('--face', choices=('stock', 'd', 'integrated'), default='integrated',
               help='integrated: optional rounded face and refresh settings; stock: legacy; d: legacy experiment')
a.add_argument('--ble-runtime',action='store_true',help='compile guarded real BLE/ANCS candidate, radio starts OFF')
a.add_argument('--steps-runtime',action='store_true',help='compile bounded real BMA422 experiment, default OFF')
a.add_argument('--health-runtime',action='store_true',help='compile bounded real MAX30102 pulse experiment, requires --steps-runtime, default OFF')
a.add_argument('--ppg-capture',action='store_true',help='engineering-only RAM diagnostic trace; requires health, explicit USB arm and physical start')
a.add_argument('--weather-runtime',action='store_true',help='compile iPhone-only weather display/cache and ANCS data receiver when BLE is enabled; no WiFi/USB source')
a.add_argument('--wifi-runtime',action='store_true',help='compile guarded real WiFi candidate, radio starts OFF')
a.add_argument('--media-apps',action='store_true',help='candidate timer/alarm/media UI; physical audio stays hardware-locked by default; requires all daily runtimes')
a.add_argument('--ebook',action='store_true',help='TXT ebook candidate, requires --daily')
a.add_argument('--native422-blob',type=P,help='private hash-pinned BMA422 feature stream; enables daily native hardware counting instead of the legacy software experiment')
a.add_argument('--daily',action='store_true',help='full integrated daily firmware with media and standard hardware safety locks')
args=a.parse_args()
if args.daily:
    if args.face!='integrated':raise SystemExit('daily requires integrated face')
    args.ble_runtime=args.wifi_runtime=args.steps_runtime=args.health_runtime=args.weather_runtime=args.media_apps=True
if args.ebook and not args.daily:raise SystemExit('ebook requires daily')
if args.media_apps and (args.face!='integrated' or not all((args.ble_runtime,args.wifi_runtime,args.steps_runtime,args.health_runtime,args.weather_runtime))): raise SystemExit('media apps require integrated daily runtimes')

if args.native422_blob and not args.steps_runtime:raise SystemExit('native422 requires --steps-runtime or --daily')
if args.ppg_capture and not args.health_runtime: raise SystemExit('PPG capture requires the explicit health runtime')
if args.health_runtime and not args.steps_runtime: raise SystemExit('Health runtime requires --steps-runtime for verified shared motion ownership')
if (args.ble_runtime or args.wifi_runtime or args.steps_runtime or args.weather_runtime) and args.face!='integrated':
    raise SystemExit('Real radio candidates require --face integrated')
for key in ['base','mite','gfx','work','entry']:setattr(args,key,getattr(args,key).resolve())
if args.work.exists(): raise SystemExit('work directory must not exist; retain previous build')
args.work.mkdir(parents=True)
# Reuse the frozen staging function and stop before the host-only patch.
script=args.base/'simulator/native_windows_zlabs/native_build.py'
source=script.read_text(encoding='utf-8')
marker='    run([sys.executable,ROOT/"simulator/interactive/patch_stage.py",s],env=env)'
if source.count(marker)!=1:raise SystemExit('Unexpected stage shape')
source=source.replace(marker,'    return sketch,s\n'+marker)
if os.name == 'nt':
    # WindowsPath compares case-insensitively. Sort the intermediate manifest
    # by POSIX name, in the temporary project only, to reproduce the Linux hash.
    write='        f.write_bytes((normalize+txt).encode("utf-8"))'
    if source.count(write)!=1:raise SystemExit('Unexpected stage normalizer')
    old='files=sorted(p for p in out.rglob("*") if p.is_file())'
    new='files=sorted((p for p in out.rglob("*") if p.is_file()),key=lambda p:p.relative_to(out).as_posix())'
    source=source.replace(write, f'        if f.parent.name=="miteos_dependency_locked_soft": txt=txt.replace({old!r},{new!r})\n'+write)
ns={'__file__':str(script),'__name__':'watchy_stage'}
exec(compile(source,str(script),'exec'),ns)
mite=ns['check_deps'](args.mite,'https://github.com/Adammantium/MiteOS.git',ns['MITE'],False)
gfx=ns['check_deps'](args.gfx,'https://github.com/adafruit/Adafruit-GFX-Library.git',ns['GFX'],False)
sketch,src=ns['portable_stage'](args.work,mite,gfx)
target=args.work/'Zhiyu'
target.mkdir()
shutil.copytree(src,target/'src')
# Arduino automatically compiles all .cpp beneath src. The local v0.11 trick
# puts raw inputs outside src and makes one translation unit per selected file.
# Keep include tree separately as source-only (all nested cpp inert to Arduino).
shutil.move(target/'src',args.work/'dep_src')
(target/'src').mkdir()
for f in ('Zhiyu.ino','d67_panel.hpp','sleep_runtime.hpp'):
    shutil.copy2(args.entry/f,target/f)
# Extra module headers shipped alongside the .ino; they may use portable header(s).
for f in args.entry.glob('*.hpp'):
    if f.name not in ('d67_panel.hpp','sleep_runtime.hpp','frame_retention.hpp'):shutil.copy2(f,target/f.name)
units=[
'mite_dep/gfx/Adafruit_GFX.cpp','ui/mite_inspired/navigation.cpp','ui/mite_theme_stockface/home.cpp',
'ui/mite_theme_v2/navigation.cpp','ui/mite_theme_zh/adapter.cpp','ui/mite_theme_zh/zh_text.cpp',
'portable/firmware_core.cpp','portable/view_model.cpp','mite_dep/shim/host_globals.cpp',
'mite_dep/src/UI/AppPage.cpp','mite_dep/src/UI/Page.cpp','mite_dep/src/UI/TimerPage.cpp',
'mite_dep/src/UI/Watchfaces/SEG7Watchface.cpp']
for i,path in enumerate(units):
    if not (args.work/'dep_src'/path).is_file():raise SystemExit('Missing unit: '+path)
    (target/'src'/('unit%02d.cpp'%i)).write_text('#include "'+path+'"\n',encoding='utf-8')
# All paths in include flags use explicit absolute paths; source files are untouched.
paths=['','bridge/include','mite_dep/src','mite_dep/gfx','mite_dep/shim','ui/mite_theme_v2/upstream','ui/mite_theme_zh','ui/mite_theme_stockface']
include_paths=[str(args.work/"dep_src"/p) for p in paths]
if any(any(c.isspace() for c in p) for p in include_paths): raise SystemExit("Use a short ASCII working path without spaces (on Windows, a temporary subst drive is supported by the existing local build)")
flags=" ".join("-I"+p for p in include_paths)
if args.face != 'stock':
    from face_d.stage_face import install
    install(args.work/'dep_src/ui/mite_theme_stockface', integrated=args.face == 'integrated')
    flags += " -DWATCHY_D67_FACE_D=1"
    if args.face == 'integrated': flags += " -DWATCHY_DISPLAY_SETTINGS=1"
    if args.face == 'integrated':
        from ui_alignment.stage_alignment import install as install_alignment
        install_alignment(args.work/'dep_src')
from battery.stage_battery import install as install_battery
install_battery(args.work/'dep_src')
if args.ble_runtime:
    from ble.stage_ble import install as install_ble, patch_entry as patch_ble_entry
    flags += ' '+install_ble(args.base,args.work,target,shortcuts=args.weather_runtime)
    patch_ble_entry(target/'Zhiyu.ino')
if args.wifi_runtime:
    from wifi.stage_wifi import install as install_wifi, patch_entry as patch_wifi_entry
    flags += ' '+install_wifi(target)
    patch_wifi_entry(target/'Zhiyu.ino')
if args.face == 'integrated':
    from settings.stage_settings import patch_entry as patch_settings_entry
    patch_settings_entry(target/'Zhiyu.ino')
    if args.steps_runtime:
        from steps.stage_steps import install as install_steps, patch_entry as patch_steps_entry
        flags+=install_steps(args.work/'dep_src',target)
        patch_steps_entry(target/'Zhiyu.ino')
    if args.health_runtime:
        from health.stage_health import install as install_health, patch_entry as patch_health_entry, patch_home as patch_health_home
        flags+=' '+install_health(args.base,args.work,target)
        patch_health_home(args.work)
        patch_health_entry(target/'Zhiyu.ino')
        if args.ppg_capture: flags+=' -DWATCHY_PPG_CAPTURE=1'
    # Refresh policy must see the final navigation/settings/radio entry.
    from refresh.stage_refresh import patch_entry as patch_refresh_entry
    patch_refresh_entry(target/'Zhiyu.ino')
    if args.weather_runtime:
        from weather.stage_weather import install as install_weather, patch_entry as patch_weather_entry
        flags+=install_weather(args.work/'dep_src')
        patch_weather_entry(target/'Zhiyu.ino')
if args.face=='integrated':
    from notifications.stage_notifications import install as install_notices
    flags+=install_notices(args.work/'dep_src')
    if args.weather_runtime:
        from weather.stage_shortcuts import patch_view as patch_shortcut_view
        patch_shortcut_view(args.work/'dep_src')
    from info.stage_info import install as install_info, patch_entry as patch_info_entry
    flags+=install_info(args.work/'dep_src')
    patch_info_entry(target/'Zhiyu.ino')
from power.stage_power import patch_entry as patch_power_entry
patch_power_entry(target/'Zhiyu.ino')
if args.health_runtime:
    from health.stage_health import patch_frame_service
    patch_frame_service(target/'Zhiyu.ino')
    if args.ppg_capture:
        from health.stage_health import patch_capture_offline
        patch_capture_offline(target/'Zhiyu.ino')

if args.media_apps:
    from timing.stage_timing import install as install_timing, patch_entry as patch_timing_entry
    install_timing(target); patch_timing_entry(target/'Zhiyu.ino')
    from audio_record.stage_audio_record import install as install_recording
    install_recording(args.work)
    from music.stage_music import install as install_music, patch_entry as patch_music_entry
    flags+=install_music(target); patch_music_entry(target/'Zhiyu.ino')

if args.face=='integrated' and all((args.ble_runtime,args.wifi_runtime,args.steps_runtime,args.health_runtime,args.weather_runtime)):
    from fault_ui.stage_fault_ui import install as install_fault_ui
    install_fault_ui(args.work)

if args.face=='integrated':
    from face_original.stage_original import install as install_original, patch_entry as patch_original_entry
    install_original(args.work/'dep_src'); patch_original_entry(target/'Zhiyu.ino')
    from battery.stage_empirical import install as install_empirical
    install_empirical(args.work,all((args.ble_runtime,args.wifi_runtime,args.steps_runtime,args.health_runtime,args.weather_runtime)))
    from battery.stage_battery_icon import install as install_battery_icon
    install_battery_icon(args.work)
    if args.media_apps:
        from face_original.stage_picker import install as install_picker
        install_picker(args.work)

# Time reads reuse the already authorized native BLE host; only the complete daily build has all activity guards.
if args.face=='integrated' and args.media_apps:
    from time_sync.stage_time import install as install_time
    install_time(args.work)

if args.native422_blob:
    from steps.stage_native422 import install as install_native422, patch_entry as patch_native422_entry
    flags+=install_native422(args.native422_blob.resolve(),target)
    patch_native422_entry(target/'Zhiyu.ino')

if args.ebook:
    from ebook.stage_ebook import install as install_ebook
    install_ebook(args.work)

if args.daily:
    from tf_manager.stage_tf_manager import install as install_tf_manager
    install_tf_manager(args.work)
    from health.history.stage_history import install as install_history
    install_history(args.work)
    if not args.ppg_capture:
        from health.stage_d8b_daily import install as install_d8b, patch_entry as patch_d8b_entry
        flags+=install_d8b(target)
        patch_d8b_entry(target/'Zhiyu.ino')

if args.face=='integrated':
    from ui_alignment.stage_date_optical import install as install_date_optical
    install_date_optical(args.work/'dep_src')

link_flags=(args.work/'wifi_link_flags.txt').read_text(encoding='utf-8') if args.wifi_runtime else '-Wl,--wrap=nvs_flash_init'
(args.work/'link_flags.txt').write_text(link_flags,encoding='utf-8')
(args.work/'include_flags.txt').write_text(flags,encoding='utf-8')
print('TARGET',target)
print('FLAGS',flags)
print('LINK_FLAGS',link_flags)
print('No host patch, SDK or firmware flash applied.')
