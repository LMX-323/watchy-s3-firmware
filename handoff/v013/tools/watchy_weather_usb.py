#!/usr/bin/env python3
"""Get current weather from same Watch206 endpoint, then push only temp/sky/time via CDC.
Run once per wanted refresh, not continuously and never auto-open a network.
"""
import argparse, importlib.util, json, re, sys, time, urllib.request, urllib.error
from pathlib import Path

# Reuse the existing reviewed clock-tool USB identity/line handling; this
# weather helper never writes time, changes sleep preference or toggles modem lines.
_sync_path=Path(__file__).with_name("watchy_usb_sync.py")
_sync_spec=importlib.util.spec_from_file_location("watchy_usb_sync",_sync_path)
sync=importlib.util.module_from_spec(_sync_spec)
sys.modules[_sync_spec.name]=sync
_sync_spec.loader.exec_module(sync)
URL="https://wttr.in/?format=j2"
LIMIT=131072
def decode(obj):
    row=obj["current_condition"][0]
    values=[row["temp_C"],row["weatherCode"]]
    if not all(isinstance(v,str) and re.fullmatch(r"[+-]?[0-9]{1,3}",v) for v in values):
        raise ValueError("invalid provider values")
    temp,code=map(int,values)
    if not -90<=temp<=60 or not 113<=code<=395:raise ValueError("invalid provider values")
    return 1 if code==113 else 2 if code<176 or code in (248,260) else 3,temp
class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self,*args,**kwargs):return None
def fetch():
    with urllib.request.build_opener(NoRedirect).open(urllib.request.Request(URL,headers={"User-Agent":"Watchy-S3/1","Accept":"application/json"}),timeout=12) as r:
        if r.status!=200:raise ValueError("provider unavailable")
        data=r.read(LIMIT+1)
        if len(data)>LIMIT:raise ValueError("provider body oversized")
    return int(time.time()),*decode(json.loads(data))
def _send(ser, command):
    # Drop only queued host input, never reset the device or modem signals.
    sync.Session(ser).discard_old_input()
    if ser.write(command)!=len(command):raise sync.ProtocolError("short USB serial write")

def _lines(ser,deadline,monotonic,max_lines=sync.MAX_LINES):
    pending=bytearray();count=0
    while monotonic()<deadline and count<max_lines:
        chunk=ser.readline(sync.MAX_LINE+1)
        if not chunk:continue
        pending.extend(chunk)
        if len(pending)>sync.MAX_LINE:raise sync.ProtocolError("oversized USB response")
        if not pending.endswith(b"\n"):continue
        raw=bytes(pending).rstrip(b"\r\n");pending.clear();count+=1
        try:yield raw.decode("ascii")
        except UnicodeDecodeError:raise sync.ProtocolError("non-ASCII USB response")

def _safe_status(ser,monotonic,deadline,weather_only=False):
    _send(ser,b"STATUS\n")
    header=clock=ppg=step=weather=None
    for line in _lines(ser,deadline,monotonic):
        if line.startswith("Zhiyu "):
            if header is not None:raise sync.ProtocolError("duplicate device status header")
            epoch=sync.parse_header(line)
            header=sync.fields(line[len("Zhiyu v013 staged "):])
        elif line.startswith("sleep="):
            if header is None:raise sync.ProtocolError("sleep status without device identity")
            if clock is not None:raise sync.ProtocolError("duplicate sleep status")
            clock=sync.parse_status(line,epoch);sleep=sync.fields(line)
        elif line.startswith("PPG phase="):
            if clock is None:raise sync.ProtocolError("PPG status before verified clock status")
            if ppg is not None:raise sync.ProtocolError("duplicate PPG status")
            ppg=sync.fields(line[len("PPG "):])
        elif line.startswith("STEP scope="):
            if clock is None:raise sync.ProtocolError("STEP status before verified clock status")
            if step is not None:raise sync.ProtocolError("duplicate STEP status")
            step=sync.fields(line[len("STEP "):])
        elif line.startswith("weather_known="):
            if clock is None:raise sync.ProtocolError("weather status before verified clock status")
            if weather is not None:raise sync.ProtocolError("duplicate weather status")
            weather=sync.fields(line)
        elif line.startswith("D67 trace "):
            if header is None or clock is None or weather is None:return None
            # Full firmware reports both owners. An intentionally weather-only
            # build is explicit and still cannot waive any sensor flags present.
            if not weather_only and (ppg is None or step is None):return None
            trace=sync.fields(line[len("D67 trace "):])
            frame=header.get("frame","")
            match=re.fullmatch(r"([0-9]+)/([0-9]+)",frame)
            if not match:raise sync.ProtocolError("invalid frame status")
            healthy=(sync.bit(header,"panel") and not sync.bit(header,"busy") and
                not sync.bit(header,"fault") and not sync.bit(header,"pattern") and
                int(match[1])>0 and match[1]==match[2] and sync.bit(trace,"ack") and
                clock.valid and sync.bit(sleep,"usb_host") and sleep.get("fault")=="none" and
                not sync.bit(weather,"weather_busy") and
                (ppg is None or (not sync.bit(ppg,"awake") and not sync.bit(ppg,"shutdown_required"))) and
                (step is None or (not sync.bit(step,"running") and not sync.bit(step,"stop_unverified"))))
            return clock,healthy
    return None

def wait_ready(ser,stamp,timeout=7.0,monotonic=time.monotonic,pause=time.sleep,weather_only=False):
    """Bounded read-only readiness; not clock recovery or preference restoration."""
    if not sync.valid_epoch(stamp):raise ValueError("invalid weather timestamp")
    end=monotonic()+timeout
    invalid=False
    while monotonic()<end:
        result=_safe_status(ser,monotonic,min(end,monotonic()+0.55),weather_only)
        if result:
            clock,healthy=result
            if not clock.valid:invalid=True
            elif clock.epoch>stamp+10:raise sync.ProtocolError("weather timestamp stale or watch clock ahead; verify clocks")
            elif healthy and stamp<=clock.epoch<=stamp+10:return
        pause(min(0.15,max(0,end-monotonic())))
    if invalid:raise sync.ProtocolError("watch clock invalid/reset; no weather sent; use watchy_usb_sync with explicit clock consent, then rerun")
    raise sync.ProtocolError("watch not ready (trusted clock, host, frame ACK, idle sensors/worker) within 7 s; no weather sent")

def push(ser,stamp,sky,temp,timeout=6,monotonic=time.monotonic):
    if not sync.valid_epoch(stamp) or not 1<=sky<=3 or not -90<=temp<=60:raise ValueError("invalid weather data")
    command=f"WEATHER {stamp} {sky} {temp}\n".encode("ascii")
    assert len(command)<32
    _send(ser,command)
    for line in _lines(ser,monotonic()+timeout,monotonic):
        if line=="WEATHER OK":return True
        if line=="WEATHER REJECTED":return False
        if line.startswith("Zhiyu "):
            # A new firmware status/header while awaiting ACK is ambiguous.
            raise sync.ProtocolError("weather outcome uncertain (unexpected firmware status/reset); no retry")
    raise TimeoutError("weather outcome uncertain (ACK absent); no automatic retry")

def deliver(port,data,ports,serial_module,monotonic=time.monotonic,pause=time.sleep,weather_only=False):
    sync.check_usb_port(port,ports())
    with sync.open_serial(port,serial_module) as ser:
        wait_ready(ser,data[0],monotonic=monotonic,pause=pause,weather_only=weather_only)
        if not push(ser,*data,monotonic=monotonic):
            raise sync.ProtocolError("weather rejected (clock, old record or device state); no retry; verify STATUS")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("port",help="CDC serial port, e.g. COM3")
    p.add_argument("--json",help="offline provider JSON for test only")
    p.add_argument("--weather-only",action="store_true",help="explicitly built without sensor runtimes; still checks any sensor status present")
    a=p.parse_args()
    if not re.fullmatch(r"COM[1-9][0-9]*",a.port,re.IGNORECASE):p.error("explicit Windows COM port required")
    try:
        import serial
        from serial.tools import list_ports
        # Match port identity before networking or opening it.
        sync.check_usb_port(a.port,list_ports.comports())
        if a.json:
            with open(a.json,"rb") as f:body=f.read(LIMIT+1)
            if len(body)>LIMIT:raise ValueError("oversized file")
            data=int(time.time()),*decode(json.loads(body))
        else:data=fetch()
        deliver(a.port,data,list_ports.comports,serial,weather_only=a.weather_only)
    except (sync.SyncError, OSError, ValueError, KeyError, IndexError, ImportError) as exc:
        raise SystemExit("Weather stopped safely: "+str(exc))
    print("Weather acknowledged; appears at next regular Home redraw.")
if __name__=="__main__":main()
