#!/usr/bin/env python3
"""Local USB provisioning; no credential command-line args, files or echo."""
import argparse
import getpass
import sys
import time
import warnings

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--port",required=True,help="Watchy USB CDC serial port (COM4 etc.)")
    args=p.parse_args()
    try:import serial
    except ImportError:raise SystemExit("Requires pyserial in your local Python environment.")
    print("Enter credentials locally; after this, arm Settings > Wi-Fi > Enable on watch.")
    warnings.simplefilter("error",getpass.GetPassWarning)
    try:
        # Read both fields without echo. No persistence and no logging.
        ssid=getpass.getpass("Wi-Fi SSID (hidden): ").encode("utf-8")
        key=getpass.getpass("Wi-Fi password (hidden): ").encode("ascii")
    except (UnicodeError,EOFError,KeyboardInterrupt,getpass.GetPassWarning):raise SystemExit("Cancelled or unsupported password.")
    if not 1<=len(ssid)<=32 or 0 in ssid or not 8<=len(key)<=63 or any(not 32<=x<=126 for x in key):
        raise SystemExit("Unsupported SSID or WPA2 password length/characters.")
    try:input("When watch shows USB provisioning, press Enter to send once: ")
    except (EOFError,KeyboardInterrupt):raise SystemExit("Cancelled.")
    # Open only the explicitly provided port, no probing or broadcast. pyserial
    # may toggle modem control on some platforms; don't use esptool/download.
    try:
        ser=serial.Serial(port=None,baudrate=115200,timeout=1,write_timeout=3,dsrdtr=False,rtscts=False)
        ser.dtr=False; ser.rts=False; ser.port=args.port
        with ser:
            ser.reset_input_buffer()
            ser.write(b"WIFI SET "+ssid.hex().encode()+b" "+key.hex().encode()+b"\n")
            ser.flush()
            del ssid,key
            # Only print fixed, explicitly recognized result labels. Never
            # echo arbitrary device or host logs.
            deadline=time.monotonic()+32
            known={b"WIFI CONNECTING",b"WIFI CONNECTED",b"WIFI REJECTED",b"WIFI ERROR",b"WIFI TIMEOUT",b"WIFI EXPIRED",b"WIFI LINK LOST"}
            while time.monotonic()<deadline:
                line=ser.readline().strip()
                if line in known:
                    print(line.decode("ascii"))
                    if line==b"WIFI CONNECTED":return 0
                    if line not in (b"WIFI CONNECTING",b"WIFI LINK LOST"):return 1
            print("No confirmed result; inspect the watch and re-arm if needed.")
            return 1
    except (serial.SerialException,OSError):raise SystemExit("USB provisioning failed. Check port and re-arm; no credentials logged.")
if __name__=="__main__":sys.exit(main())
