#!/usr/bin/env python3
"""Get current weather from same Watch206 endpoint, then push only temp/sky/time via CDC.
Run once per wanted refresh, not continuously and never auto-open a network.
"""
import argparse, json, re, time, urllib.request, urllib.error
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
def push(ser,stamp,sky,temp,timeout=6):
    if not 1577836800<=stamp<4102444800 or not 1<=sky<=3 or not -90<=temp<=60:raise ValueError("invalid weather data")
    ser.reset_input_buffer()
    command=f"WEATHER {stamp} {sky} {temp}\n".encode("ascii")
    assert len(command)<32
    ser.write(command);ser.flush()
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        line=ser.readline().strip()
        if line==b"WEATHER OK":return True
        if line==b"WEATHER REJECTED":return False
    raise TimeoutError("watch did not acknowledge weather")
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("port",help="CDC serial port, e.g. COM3")
    p.add_argument("--json",help="offline provider JSON for test only")
    a=p.parse_args()
    if a.json:
        with open(a.json,"rb") as f:
            body=f.read(LIMIT+1)
        if len(body)>LIMIT:raise ValueError("oversized file")
        stamp,sky,temp=int(time.time()),*decode(json.loads(body))
    else:stamp,sky,temp=fetch()
    import serial
    with serial.Serial(a.port,115200,timeout=0.2,write_timeout=2) as ser:
        if not push(ser,stamp,sky,temp):raise SystemExit("Weather rejected: connect USB, and verify firmware/time validity.")
    print("Weather acknowledged; appears at next regular Home redraw.")
if __name__=="__main__":main()
