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
a.add_argument('--weather-runtime',action='store_true',help='compile optional USB and existing-WiFi weather update, default radio OFF')
a.add_argument('--wifi-runtime',action='store_true',help='compile guarded real WiFi candidate, radio starts OFF')
a.add_argument('--battery-log',action='store_true',help='dedicated bounded RTC battery diagnostic profile; default firmware unchanged')
a.add_argument('--battery-persist',action='store_true',help='opt-in non-formatting file backend; locked unless verified geometry flags supplied')
a.add_argument('--battery-full',action='store_true',help='guarded natural full-test mode; requires explicit physical evidence before enabling runtime gates')
a.add_argument("--battery-trend",action="store_true",help="TF raw probe, separate storage verification, supervised bounded ADC trend")
a.add_argument("--battery-cpu-test",action="store_true",help="independent supervised CPU-only RTC battery profile; 3400 mV candidate and verification gates")
a.add_argument("--battery-cutoff-3400",action="store_true",help="candidate 3400 mV battery-side software stop; full gates remain locked")
a.add_argument("--battery-cutoff-3200",action="store_true",help="candidate 3200 mV battery-side software stop; full gates remain locked")
a.add_argument("--battery-sd-enable40-low",action="store_true",help="explicit raw-probe-only GPIO40 low enable; default untouched")
args=a.parse_args()
if args.battery_cpu_test and (not args.battery_log or args.battery_persist or args.battery_full or args.battery_trend or args.ble_runtime or args.wifi_runtime or args.steps_runtime or args.health_runtime or args.weather_runtime or args.face!="integrated"): raise SystemExit("--battery-cpu-test requires independent --battery-log integrated no radio/sensor/TF runtime")
if args.battery_cutoff_3400 and (not args.battery_full or args.battery_cutoff_3200): raise SystemExit("--battery-cutoff-3400 requires --battery-full and excludes old preset")
if args.battery_sd_enable40_low and not args.battery_trend: raise SystemExit("--battery-sd-enable40-low requires --battery-trend probe profile")
if args.battery_cutoff_3200 and not args.battery_full: raise SystemExit("--battery-cutoff-3200 requires --battery-full and its original gates")
if args.battery_trend and (not args.battery_persist or args.battery_full): raise SystemExit("--battery-trend requires --battery-log --battery-persist and excludes --battery-full")
if args.battery_full and not args.battery_persist: raise SystemExit('--battery-full needs --battery-persist')
if args.battery_persist and not args.battery_log: raise SystemExit('--battery-persist needs --battery-log')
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
if args.battery_sd_enable40_low: flags+=" -DWATCHY_BAT_SD_ENABLE40_LOW=1"
if args.battery_cutoff_3400: flags+=" -DWATCHY_BAT_FULL_CUTOFF_PRESET_3400=1"
if args.battery_cutoff_3200: flags+=" -DWATCHY_BAT_FULL_CUTOFF_PRESET_3200=1"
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
    flags += ' '+install_ble(args.base,args.work,target)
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
        from health.stage_health import install as install_health, patch_entry as patch_health_entry
        flags+=' '+install_health(args.base,args.work,target)
        patch_health_entry(target/'Zhiyu.ino')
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
from power.stage_power import patch_entry as patch_power_entry
patch_power_entry(target/'Zhiyu.ino')
if args.battery_log:
    from battery.stage_log import patch_entry as patch_log_entry
    patch_log_entry(target/'Zhiyu.ino')
if args.battery_cpu_test:
    from battery.stage_cpu import patch_entry as patch_cpu_entry,patch_runtime as patch_cpu_runtime
    from battery.stage_full import patch_sleep
    patch_cpu_entry(target/'Zhiyu.ino')
    patch_sleep(target/'sleep_runtime.hpp')
    patch_cpu_runtime(target/'battery_runtime.hpp')
if args.battery_persist:
    from battery.stage_persist import patch_entry as patch_persist_entry
    patch_persist_entry(target/'Zhiyu.ino')
if args.battery_trend:
    from battery.stage_trend import patch_entry as patch_trend_entry
    from battery.stage_full import patch_sleep
    patch_trend_entry(target/'Zhiyu.ino')
    patch_sleep(target/'sleep_runtime.hpp')
if args.battery_full:
    from battery.stage_full import patch_entry as patch_full_entry, patch_sleep, patch_runtime
    patch_full_entry(target/'Zhiyu.ino')
    patch_sleep(target/'sleep_runtime.hpp')
    patch_runtime(target/'battery_runtime.hpp')
if args.health_runtime:
    from health.stage_health import patch_frame_service
    patch_frame_service(target/'Zhiyu.ino')

link_flags=(args.work/'wifi_link_flags.txt').read_text(encoding='utf-8') if args.wifi_runtime else '-Wl,--wrap=nvs_flash_init'
(args.work/'link_flags.txt').write_text(link_flags,encoding='utf-8')
(args.work/'include_flags.txt').write_text(flags,encoding='utf-8')
print('TARGET',target)
print('FLAGS',flags)
print('LINK_FLAGS',link_flags)
print('No host patch, SDK or firmware flash applied.')



