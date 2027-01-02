#!/usr/bin/env python3
"""Local-only raw aligned-window comparison. No raw/case output, no networking.

Use --npz with one file containing arrays opt[N,2], acc[N,3], optional fs=50,
or stacked arrays opt[K,N,2], acc[K,N,3]. Windows must already be verified
contiguous/aligned and in physical ADC counts + accelerometer mg.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path
os.environ.setdefault("OPENBLAS_NUM_THREADS","1")
os.environ.setdefault("OMP_NUM_THREADS","1")
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from wrist_integrated_d5 import prepare
from wrist_statistical_d8_frozen import B
from wrist_event_density_d8b import event_features,evaluate_events

def evaluate(exe,cases):
    totals=dict(windows=0,python_accepted=0,cpp_accepted=0,bpm_agree=0,quality_agree=0,
      same_preparation=0,exact_event_count=0,max_quality_error=0.,max_stat_error=0.,
      max_elapsed_ms=0.,workspace_bytes=0,large_rate_diff=0)
    for opt,acc in cases:
        opt=np.asarray(opt,np.float32).astype(float);acc=np.asarray(acc,np.float32).astype(float)
        if not (300<=len(opt)<=700 and opt.shape==(len(opt),2) and acc.shape==(len(opt),3)):
            raise ValueError("invalid already-aligned window")
        f=prepare(opt,acc,50.); py=evaluate_events(event_features(f),**B)
        rows=np.column_stack([opt,acc]); stream=f'{len(opt)} 50\n'+'\n'.join(' '.join(f'{v:.9g}' for v in r) for r in rows)+'\n'
        cpp=json.loads(subprocess.run([str(exe.resolve())],input=stream,text=True,capture_output=True,check=True,timeout=30).stdout)
        p=py.get("candidate_bpm") or 0;c=cpp.get("bpm") or 0
        totals["windows"]+=1;totals["python_accepted"]+=bool(p);totals["cpp_accepted"]+=bool(c);totals["bpm_agree"]+=p==c
        totals["same_preparation"]+=bool(f.get("data_valid"))==cpp["valid"]
        totals["max_elapsed_ms"]=max(totals["max_elapsed_ms"],cpp.get("elapsed_ms",0))
        totals["workspace_bytes"]=max(totals["workspace_bytes"],cpp.get("workspace_bytes",0))
        if "quality" in py and "quality" in cpp:
            q=abs(py["quality"]-cpp["quality"]);d=abs(py["statistical_bpm"]-cpp["statistical"])
            totals["quality_agree"]+=q<=.002;totals["max_quality_error"]=max(totals["max_quality_error"],q);totals["max_stat_error"]=max(totals["max_stat_error"],d);totals["large_rate_diff"]+=d>2
            totals["exact_event_count"]+=py["observed_events"]==cpp["events"]
    return totals

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--exe",type=Path,required=True);p.add_argument("--npz",type=Path,action="append");p.add_argument("--synthetic",action="store_true");a=p.parse_args()
    if bool(a.npz)==a.synthetic:p.error("choose exactly one input kind")
    if a.synthetic:
        from test_integrated_d5 import make
        rng=np.random.default_rng(81091)
        kinds=["regular","variable_weak","linear_motion","nonlinear_motion","bursts","overlap","pure_motion","colored_noise","pressure_only","contact","saturation","impulses"]
        # Generic deterministic valid and adverse windows from frozen generators.
        cases=[]
        for kind in kinds:
            for _ in range(1):
                o,x,fs,_=make(kind,rng)
                if fs!=50:raise ValueError("unexpected synthetic sample rate")
                cases.append((o[:700],x[:700]))
    else:
        cases=[]
        for file in a.npz:
            with np.load(file,allow_pickle=False) as z:
                o,x=z["opt"],z["acc"]
                if "fs" in z and float(z["fs"])!=50:raise ValueError("unsupported sample rate")
                if o.ndim==2:cases.append((o,x))
                elif o.ndim==3 and x.ndim==3 and len(o)==len(x):cases.extend(zip(o,x))
                else:raise ValueError("bad NPZ shapes")
    result=evaluate(a.exe,cases)
    print(json.dumps(result,sort_keys=True))
    if a.synthetic and (result["bpm_agree"]!=result["windows"] or result["same_preparation"]!=result["windows"] or result["max_quality_error"]>.002 or result["max_stat_error"]>2):
        raise SystemExit("frozen synthetic parity failed")
if __name__=="__main__":main()
