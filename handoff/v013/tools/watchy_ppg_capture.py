#!/usr/bin/env python3
"""Local-only explicit USB export of a completed, armed engineering PPG trace."""
import argparse
import json
import os
from pathlib import Path
import sys
import time

META_FIELDS = ("schema","count","label","elapsed_ms","accepted","longest","resets","bpm","ratio_milli","failure","quality","stage","timing","settling_restarts","quiet","truncated","shutdown_verified")
ROW_FIELDS = ("index","red","ir","poll_ms","segment","position","batch_index","batch_size","adc","flags")
LABELS = {1:"wrist",2:"fingertip",3:"no_contact",4:"motion",5:"cancel"}
MOTION_VALID, STEADY, FLUSH, WARMING, CONTACT, COMPLETE, ADMITTED, QUIET = (1,2,4,8,16,32,64,128)
CAPACITY = 1024


class CaptureError(ValueError):
    pass


def parse_record(line, prefix, fields):
    if not line.startswith(prefix):
        raise CaptureError("unexpected capture record")
    parts = line[len(prefix):].split(",")
    if len(parts) != len(fields) or any(not x.isascii() or not x.isdigit() or len(x)>10 for x in parts):
        raise CaptureError("invalid capture fields")
    return dict(zip(fields, map(int, parts)))


def validate(meta, rows):
    if not isinstance(meta,dict) or not isinstance(rows,list) or set(meta)!=set(META_FIELDS) or any(type(v) is not int or v<0 for v in meta.values()):
        raise CaptureError("invalid metadata")
    if (meta["schema"]!=1 or meta["label"] not in LABELS or meta["shutdown_verified"]!=1 or
        meta["count"]!=len(rows) or not 0<=len(rows)<=CAPACITY or not 0<=meta["elapsed_ms"]<=65535 or
        meta["quiet"]>1 or meta["truncated"]>1 or meta["settling_restarts"]>1 or meta["longest"]>500 or
        meta["accepted"]>65535 or meta["resets"]>65535 or meta["failure"]>10 or
        meta["quality"]>11 or meta["stage"]>13 or meta["timing"]>15 or
        (meta["bpm"] and not 35<=meta["bpm"]<=200) or meta["ratio_milli"]>5000):
        raise CaptureError("unsupported or unsafe capture metadata")
    if meta["failure"] and (meta["bpm"] or meta["ratio_milli"]):
        raise CaptureError("failure contains a result")
    if meta["ratio_milli"] and not meta["bpm"]:
        raise CaptureError("ratio without heart result")
    previous=None
    admitted=0
    current_batch=[]
    for i,r in enumerate(rows):
        if not isinstance(r,dict) or set(r)!=set(ROW_FIELDS) or any(type(v) is not int or v<0 for v in r.values()):
            raise CaptureError("invalid row fields")
        if (r["index"]!=i or r["red"]>262143 or r["ir"]>262143 or
            r["poll_ms"]>=20000 or r["poll_ms"]>meta["elapsed_ms"] or r["segment"]>65535 or
            not 1<=r["batch_size"]<=6 or r["batch_index"]>=r["batch_size"] or
            r["adc"] not in (0x23,0x43) or r["flags"]>255 or r["position"]>500):
            raise CaptureError("invalid row value")
        f=r["flags"]
        if bool(f&CONTACT)!=(12000<=r["red"]<=240000 and 12000<=r["ir"]<=240000):
            raise CaptureError("contact flag inconsistent")
        if f&STEADY and not f&MOTION_VALID:
            raise CaptureError("steady without motion")
        eligible=(f&(MOTION_VALID|STEADY|CONTACT|COMPLETE))==(MOTION_VALID|STEADY|CONTACT|COMPLETE) and not f&(FLUSH|WARMING)
        if bool(f&ADMITTED)!=bool(r["position"]) or (f&ADMITTED and not eligible) or (f&QUIET and not f&ADMITTED):
            raise CaptureError("admission flag inconsistent")
        if previous and (r["poll_ms"]<previous["poll_ms"] or r["segment"]<previous["segment"]):
            raise CaptureError("nonmonotonic observed poll/segment")
        if r["batch_index"]==0:
            if current_batch and (len(current_batch)!=current_batch[0]["batch_size"] or not all(x["flags"]&COMPLETE for x in current_batch)):
                raise CaptureError("incomplete nonterminal batch")
            if previous and r["poll_ms"]<=previous["poll_ms"]:
                raise CaptureError("ambiguous batch clock")
            current_batch=[]
        if (r["batch_index"]!=len(current_batch) or
            (current_batch and any(r[k]!=current_batch[0][k] for k in ("batch_size","poll_ms","segment","adc")))):
            raise CaptureError("batch sequence mismatch")
        current_batch.append(r)
        admitted+=bool(f&ADMITTED)
        previous=r
    if current_batch:
        complete=all(x["flags"]&COMPLETE for x in current_batch)
        if complete and len(current_batch)!=current_batch[0]["batch_size"] and not meta["truncated"]:
            raise CaptureError("incomplete marked-complete batch")
        if not complete and any(x["flags"]&COMPLETE for x in current_batch):
            raise CaptureError("mixed completion in batch")
    if not meta["truncated"] and admitted!=meta["accepted"]:
        raise CaptureError("admitted count mismatch")


def request(serial, command, prefix):
    # Existing explicit port helper disables DTR/RTS before open. No reset,
    # time-setting, configuration or start is performed by this export tool.
    serial.write((command+"\n").encode("ascii"))
    deadline=time.monotonic()+3
    while time.monotonic()<deadline:
        raw=serial.readline(512)
        if not raw:
            continue
        if len(raw)>=512 or b"\n" not in raw:
            raise CaptureError("capture line too long/incomplete")
        try:
            line=raw.decode("ascii").strip()
        except UnicodeDecodeError:
            # Unrelated debug/UI lines are not stored.
            continue
        if line=="PPGCAP REJECTED":
            raise CaptureError("capture not ready, expired, unsafe or unavailable")
        if line.startswith(prefix):
            return line
    raise CaptureError("capture response timed out")


def collect(serial):
    meta=parse_record(request(serial,"PPG CAP EXPORT","PPGCAP META "),"PPGCAP META ",META_FIELDS)
    if meta["schema"]!=1 or not 0<=meta["count"]<=CAPACITY or meta["shutdown_verified"]!=1:
        raise CaptureError("unsafe or unsupported export")
    rows=[]
    for i in range(meta["count"]):
        rows.append(parse_record(request(serial,"PPG CAP READ "+str(i),"PPGCAP ROW "),"PPGCAP ROW ",ROW_FIELDS))
    validate(meta,rows)
    return {"metadata":meta,"rows":rows}


def write_private(path,obj):
    # Explicit path, no overwrite, no automatic remote transfer. Mode 0600
    # applies on POSIX; Windows inherits permissions from the chosen directory.
    fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
    with os.fdopen(fd,"w",encoding="utf-8") as f:
        json.dump(obj,f,separators=(",",":"))
        f.write("\n")


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--port",required=True,help="explicit verified Watchy USB COM/tty")
    p.add_argument("--output",required=True,type=Path,help="new local private JSON outside Git checkout")
    a=p.parse_args(argv)
    # Reject writing into a Git tree, including this source checkout.
    path=a.output.resolve()
    if any((d/".git").exists() for d in (path.parent,*path.parents)):
        p.error("choose a private output directory outside any Git checkout")
    if path.exists():
        p.error("refuse overwrite")
    from watchy_usb_sync import open_serial, check_usb_port, SyncError
    import serial
    from serial.tools import list_ports
    try:
        check_usb_port(a.port,list_ports.comports())
        with open_serial(a.port,serial) as conn:
            obj=collect(conn)
            write_private(path,obj)
            # Erase device RAM buffer only after verified local file creation.
            try:
                request(conn,"PPG CAP CLEAR","PPGCAP CLEARED")
            except (CaptureError,OSError):
                print("Private capture saved; device erase not confirmed. Clear or disconnect the device.",file=sys.stderr);return 2
        print("Private capture saved. Keep it local; no upload.")
    except (CaptureError,OSError,SyncError) as exc:
        print(str(exc),file=sys.stderr);return 1
    return 0


if __name__=="__main__":
    raise SystemExit(main())
