"""Stage the locally acquired Bosch BMA422 stream; never redistribute it.
The payload is the validated Sony/Bosch BMA422 1.3.0 configuration, not BMA423.
"""
from pathlib import Path
import hashlib, re, zlib

PIN = "fc4839cc3708fe0342c1890f656fdcaeb563bb1e92b9b3210bf34bde3837dd39"
SIZE, CRC = 6144, 0x69DBBDC0

def local_bytes(path: Path):
    data = path.read_bytes()
    if len(data) != SIZE:
        try:
            text = data.decode("utf-8-sig")
        except UnicodeDecodeError:
            raise SystemExit("native422: expected 6144 raw bytes or a C Config[] initializer")
        # Accept only a named array, never parse unrelated hex in source.
        m = re.search(r"\b(?:Config|bma422_config_file)\s*\[\s*(?:6144)?\s*\]\s*=\s*\{([^}]+)\}", text)
        if not m:
            raise SystemExit("native422: no supported named feature array")
        tokens = re.findall(r"0[xX][0-9A-Fa-f]+", m.group(1))
        try: data = bytes(int(x, 16) for x in tokens)
        except ValueError: raise SystemExit("native422: invalid byte")
    if len(data)!=SIZE or hashlib.sha256(data).hexdigest()!=PIN or zlib.crc32(data)!=CRC:
        raise SystemExit("native422: rejected incorrect model/config SHA256 or CRC")
    return data

def install(path: Path,target: Path):
    data=local_bytes(path)
    out=target/"native422_blob_local.hpp"
    # Only the individually selected build output ever contains the stream.
    with out.open("x", encoding="ascii") as f:
        f.write("#pragma once\n#include <stdint.h>\nnamespace lab { namespace native422blob {\nstatic constexpr uint8_t Config[] = {\n")
        for i in range(0,len(data),16):
            f.write(",".join(f"0x{x:02x}" for x in data[i:i+16])+",\n")
        f.write("};\n}}\n")
    return " -DWATCHY_NATIVE422_DAILY=1"

def patch_entry(path: Path):
    s=path.read_text(encoding="utf-8")
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise SystemExit("native422 stage drift: "+a[:110])
        s=s.replace(a,b)
    edit("RTC_NOINIT_ATTR StepJournal rtcSteps;","RTC_NOINIT_ATTR StepJournal rtcSteps;\nRTC_NOINIT_ATTR native422::Journal rtcNativeDaily;")
    edit("if(!stepRuntime.recoverPower(retained))","stepRuntime.bindNativeJournal(rtcNativeDaily);\n if(!stepRuntime.recoverPower(retained))")
    # Legacy schedule is intentionally off: all sensor work is native and a
    # background schedule/PPG/MP3 conflict must not pause the hardware count.
    edit("stepSchedule.restore(rtcStepSchedule,retained&&sleep.timeValid(),now);saveStepSchedule();","stepSchedule.off();saveStepSchedule();")
    edit("peripherals.steps.backgroundFace=stepSchedule.enabled();","peripherals.steps.backgroundFace=stepRuntime.nativeEnabled();")
    edit("newView.backgroundFace=stepSchedule.enabled();","newView.backgroundFace=stepRuntime.nativeEnabled();")
    edit("STEP scope=observed-not-all-day algorithm=PROMINENCE","STEP scope=native-daily algorithm=BMA422")
    edit(" const auto d=stepRuntime.diagnostics();"," Serial.printf(\"STEP NATIVE enabled=%d active=%d phase=%u native_config=0x04cd sampling=100Hz range=2g\\n\",stepRuntime.nativeEnabled(),stepRuntime.nativeActive(),stepRuntime.nativePhase());\n const auto d=stepRuntime.diagnostics();")
    # Replace only complete old function definitions; retain downstream call
    # sites and shared health/raw-motion API with their hard safety guards.
    a=s.index("void stepPauseBackground(){"); start=s.index("void stepStart(){",a)
    b=s.index("\n}",start)+2
    old=s[a:b]
    if "void stepStart()" not in old or "void stepBackgroundTick(uint64_t epoch)" not in old:raise SystemExit("native422 legacy block drift")
    s=s[:a]+'''void stepPauseBackground(){} // native count continues while ESP/BLE/audio/PPG are idle or active
void stepStop(){stepSchedule.off();saveStepSchedule();if(!stepRuntime.configureNative(false,sleep.epoch()))sleep.inhibit("BMA-stop-unverified");stepSync(sleep.epoch(),true);dirty=true;}
void stepBackgroundTick(uint64_t epoch){(void)epoch;} // no legacy sampled-count scheduler
void stepConfigure(StepMode mode){
 if(mode==StepMode::Off){stepStop();stepStatus();return;}
 if(!stepRuntime.configureNative(true,sleep.epoch()))Serial.println("STEP NATIVE enable rejected");
 stepSync(sleep.epoch(),true);dirty=true;stepStatus();
}
void stepStart(){stepConfigure(StepMode::Every1);}
''' +s[b:]
    edit('if(!strcmp(b,"STEP ALGO")){Serial.println("STEP ALGO PROMINENCE fixed");return;}','if(!strcmp(b,"STEP ALGO")){Serial.println("STEP ALGO BMA422 native fixed");return;}')
    edit('Serial.println("STEP ALGO rejected: only PROMINENCE is available; no selection");','Serial.println("STEP ALGO rejected: hardware native is fixed; no selection");')
    edit("  stepRuntime.tick(epoch,millis());stepSync(epoch);",'''  // No native step wake source or CPU sampling. Use the existing minute
  // wake/render window. ADC cache on a normal minute wake may be briefly stale.
  const bool nativePowerReady=sleep.usbConnected()||(state.batteryBarsKnown&&state.batteryBars>0)||
      (state.batteryEstimateKnown&&state.batteryEstimatePct>=20);
  const bool nativePowerLow=(state.batteryBarsKnown&&state.batteryBars==0)||
      (state.batteryEstimateKnown&&state.batteryEstimatePct<20);
  stepRuntime.setNativePower(nativePowerReady&&!nativePowerLow,nativePowerLow,epoch);
  stepRuntime.tick(epoch,millis());stepSync(epoch);''')
    # Existing UI start/stop toggles stay available. Do not call software stop
    # on leaving Steps, since running() is false for native hardware.
    path.write_text(s,encoding="utf-8")
