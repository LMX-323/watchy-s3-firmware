#!/usr/bin/env python3
"""Synthetic-only capture protocol, exact replay and threshold sweep tests."""
import copy
import json
import math
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from watchy_ppg_capture import (META_FIELDS,ROW_FIELDS,MOTION_META_FIELDS,MOTION_ROW_FIELDS,CaptureError,ADMITTED,CONTACT,COMPLETE,MOTION_VALID,STEADY,QUIET,WARMING,validate,validate_motion,collect,write_private)
from watchy_ppg_fit import (build_replay,first_window,actual_window,exact,fit_features,candidate,analyze,POLICIES)


def fixture(label=1,count=500,drift=False,no_contact=False,blocked_motion=False):
    rows=[]
    for k in range(count):
        w=math.sin(2*math.pi*1.25*k/50)
        red=int(70000+1000*w+(11*k if drift else 0))
        ir=int(90000+1800*w+(14*k if drift else 0))
        if no_contact:
            red=ir=100
        flags=COMPLETE|MOTION_VALID
        if not no_contact:
            flags|=CONTACT
        if not blocked_motion:
            flags|=STEADY
        admitted=not no_contact and not blocked_motion
        if admitted:
            flags|=ADMITTED|QUIET
        rows.append(dict(zip(ROW_FIELDS,(k,red,ir,2000+20*k,0,(k+1 if admitted else 0),0,1,0x43,flags))))
    accepted=count if not no_contact and not blocked_motion else 0
    ok=accepted==500 and not drift
    meta=dict(zip(META_FIELDS,(1,count,label,12000,accepted,min(accepted,500),0,(75 if ok else 0),(714 if ok else 0),
        (0 if ok else 6 if drift else 8),(1 if ok else 4 if drift else 0),(13 if ok else 4 if drift else 0),0,0,int(ok),0,1)))
    return {"metadata":meta,"rows":rows}


class FakeSerial:
    def __init__(self,obj):
        self.obj=obj;self.out=[]
    def write(self,raw):
        key=raw.decode().strip()
        if key=="PPG CAP EXPORT":
            v=self.obj["metadata"];line="PPGCAP META "+",".join(str(v[k]) for k in META_FIELDS)
        elif key=="PPG CAP MEXPORT":
            v=self.obj["motion"]["metadata"];line="PPGCAP MOTMETA "+",".join(str(v[k]) for k in MOTION_META_FIELDS)
        elif key.startswith("PPG CAP MREAD "):
            v=self.obj["motion"]["rows"][int(key.split()[-1])];line="PPGCAP MOTROW "+",".join(str(v[k]) for k in MOTION_ROW_FIELDS)
        elif key.startswith("PPG CAP READ "):
            v=self.obj["rows"][int(key.split()[-1])];line="PPGCAP ROW "+",".join(str(v[k]) for k in ROW_FIELDS)
        else:
            raise AssertionError("unexpected command")
        self.out.append((line+"\n").encode())
    def readline(self,n):
        return self.out.pop(0) if self.out else b""


class Tools(unittest.TestCase):
    def test_protocol_and_privacy_file(self):
        obj=fixture()
        self.assertEqual(collect(FakeSerial(obj)),obj)
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"private.json"
            write_private(p,obj);self.assertEqual(json.loads(p.read_text()),obj)
            with self.assertRaises(FileExistsError):
                write_private(p,obj)

    def test_motion_extension(self):
        obj=fixture()
        ext={"metadata":dict(zip(MOTION_META_FIELDS,(1,3,2,1,12,0,1,80,0))),
             "rows":[dict(zip(MOTION_ROW_FIELDS,(0,-20,30,990,2000,2001))),
                     dict(zip(MOTION_ROW_FIELDS,(1,35,-70,1005,2040,2040))),
                     dict(zip(MOTION_ROW_FIELDS,(2,0,0,1000,2120,2125)))]}
        obj["motion"]=ext
        self.assertEqual(collect(FakeSerial(obj),True),obj)
        # Older/default schema-1 remains available and no extra export requested.
        self.assertEqual(collect(FakeSerial(obj)),{k:v for k,v in obj.items() if k!="motion"})
        for mutate in (lambda q:q["rows"][1].update(sample_ms=2000),
                       lambda q:q["rows"][0].update(x_mg=-40000),
                       lambda q:q["rows"][1].update(poll_ms=3000),
                       lambda q:q["metadata"].update(gaps=0)):
            q=copy.deepcopy(ext);mutate(q)
            with self.assertRaises(CaptureError):validate_motion(q,12000)
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);f=p/"synth_offline.json";write_private(f,obj)
            exe=build_replay(p,"c++")
            report=analyze([f],{},exe)
            self.assertEqual(report["trials"][0]["motion_observations"]["count"],3)
            self.assertEqual(report["trials"][0]["motion_observations"]["first_window_observed_overlap"],3)

    def test_malformed(self):
        for mutate in (lambda q:q["metadata"].update(shutdown_verified=0),lambda q:q["rows"][2].update(index=0),
                       lambda q:q["rows"][3].update(flags=ADMITTED),lambda q:q["rows"][4].update(red=999999),
                       lambda q:q["rows"][6].update(batch_index=1),lambda q:q["metadata"].update(accepted=2)):
            q=fixture();mutate(q)
            with self.assertRaises(CaptureError):
                validate(q["metadata"],q["rows"])

    def test_incomplete_batches_and_timing(self):
        q=fixture(count=499);self.assertIsNone(first_window(q["metadata"],q["rows"])[0])
        q=fixture();q["rows"][-1].update(flags=COMPLETE|MOTION_VALID|STEADY|CONTACT,position=0)
        q["metadata"].update(accepted=499,longest=499,failure=7,bpm=0,ratio_milli=0)
        self.assertIsNotNone(first_window(q["metadata"],q["rows"])[0]);self.assertIsNone(actual_window(q["metadata"],q["rows"])[0])
        q=fixture();q["rows"][-1].update(batch_size=2,flags=MOTION_VALID|STEADY|CONTACT,position=0)
        q["metadata"].update(accepted=499,longest=499,failure=4,bpm=0,ratio_milli=0)
        validate(q["metadata"],q["rows"])
        self.assertIsNone(first_window(q["metadata"],q["rows"])[0])
        q=fixture();q["metadata"].update(truncated=1)
        self.assertIsNone(first_window(q["metadata"],q["rows"])[0])
        q=fixture();q["rows"][-1].update(poll_ms=14000)
        q["metadata"].update(elapsed_ms=15000)
        self.assertIsNone(first_window(q["metadata"],q["rows"])[0])

    def test_replay_and_sweep(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);exe=build_replay(p,"c++")
            q=fixture();window,_=first_window(q["metadata"],q["rows"])
            result=exact(exe,window)
            self.assertTrue(result["baseline"]["hr"] and result["pr14"]["hr"])
            self.assertEqual(result["baseline"]["bpm"],result["pr14"]["bpm"])
            self.assertIsNotNone(candidate(fit_features(window),.06,.001,.80))
            q=fixture(drift=True);window,_=first_window(q["metadata"],q["rows"])
            self.assertFalse(exact(exe,window)["baseline"]["hr"])
            self.assertIsNone(candidate(fit_features(window),.06,.001,.80))
            self.assertIsNotNone(candidate(fit_features(window),.10,.001,.80))
            objs=[fixture(),fixture(label=3,no_contact=True),fixture(label=4,blocked_motion=True),fixture(label=4),fixture(label=5,count=50)]
            paths=[]
            for i,obj in enumerate(objs):
                f=p/f"synth-{i}.json";write_private(f,obj);paths.append(f)
            out=analyze(paths,{paths[0].name:75},exe)
            self.assertEqual(len(out["fixed_grid"]),len(POLICIES))
            self.assertEqual(len(POLICIES),36)
            # Negative control with valid-looking motion/pulse must count as
            # false accept, not silently absolve the proposed policy.
            self.assertTrue(any(r["negative_accepted"]>0 for r in out["fixed_grid"]))
            self.assertEqual(out["fixed_grid"][0]["reference_trials"],1)


if __name__=="__main__":
    unittest.main()
