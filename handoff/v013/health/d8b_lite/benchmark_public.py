#!/usr/bin/env python3
"""Run selected D8B-lite versus locked D8B on public participant-heldout data.

Requires separately obtained public MW-PPG-HR MATs, NumPy/SciPy. No raw output.
The older D8B is an engineering teacher, ECG-derived HR is the reference.
Do not tune model after seeing the public holdout metrics.
"""
import os
os.environ.setdefault("OPENBLAS_NUM_THREADS","1")
os.environ.setdefault("OMP_NUM_THREADS","1")
import argparse
import json
import sys
import subprocess
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from wrist_integrated_d5 import prepare,prepare_waveform
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_statistical_d8_frozen import B
from motion_lite import correct_lite,raw_window
from public_windows import iter_windows
def eval_student(opt,acc):
    r=raw_window(opt,acc,50.)
    if r is None:return dict(candidate_bpm=None,reason="contact/window")
    x,a=r
    y,pred,model,gains=correct_lite(x,a,50.,design="quad10")
    f=prepare_waveform({},x,y,pred,a,50.)
    return evaluate_events(event_features(f),**B)
def run_cpp(exe,opt,acc):
    rows=np.column_stack([opt,acc]).astype(np.float32)
    data=f"{len(rows)} 50\n"+"\n".join(" ".join(f"{v:.9g}" for v in row) for row in rows)+"\n"
    return json.loads(subprocess.run([str(exe.resolve())],input=data,text=True,capture_output=True,check=True,timeout=30).stdout)
def summarize(vals):
    teacher=[v[0] for v in vals];student=[v[1] for v in vals];truth=[v[2] for v in vals]
    def metrics(x):
        err=[abs(v-t) for v,t in zip(x,truth) if v is not None]
        return dict(accepted=len(err),mae=round(float(np.mean(err)),3) if err else None,
          within5=sum(e<=5 for e in err),within10=sum(e<=10 for e in err))
    shared=[(abs(a-b),abs(a-t),abs(b-t)) for a,b,t in vals if a is not None and b is not None]
    return dict(windows=len(vals),teacher=metrics(teacher),student=metrics(student),
        agreement=sum((a is None)==(b is None) for a,b in zip(teacher,student)),
        exact_bpm_or_both_reject=sum(a==b for a,b in zip(teacher,student)),shared=len(shared),
        student_only=sum(a is None and b is not None for a,b in zip(teacher,student)),
        teacher_only=sum(a is not None and b is None for a,b in zip(teacher,student)),
        common_bpm_delta_mae=round(float(np.mean([v[0] for v in shared])),3) if shared else None,
        common_within5=sum(v[0]<=5 for v in shared),
        common_teacher_mae=round(float(np.mean([v[1] for v in shared])),3) if shared else None,
        common_student_mae=round(float(np.mean([v[2] for v in shared])),3) if shared else None)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('data',type=Path);p.add_argument('--split',choices=['development','holdout'],required=True);p.add_argument('--per-phase',type=int,default=2);p.add_argument('--acc-scale',type=float,default=1);p.add_argument('--cpp',type=Path);a=p.parse_args()
    vals=[];phases={};cppvals=[];parity=[]
    for w in iter_windows(a.data,split=a.split,per_phase=a.per_phase,acc_scale=a.acc_scale):
        o=w["opt"];acc=w["acc"];truth=float(w["ref_bpm"])
        if w["fs"]!=50:raise ValueError("unexpected sample rate")
        t=prepare(o,acc,50.);tr=evaluate_events(event_features(t),**B);st=eval_student(o,acc)
        v=(tr.get("candidate_bpm"),st.get("candidate_bpm"),truth);vals.append(v)
        phases.setdefault(w["phase"],[]).append(v)
        if a.cpp:
            cp=run_cpp(a.cpp,o,acc);c=cp.get("bpm") or None
            cppvals.append((v[0],c,truth));parity.append((v[1],c,cp,st))
    result=dict(split=a.split,acc_scale=a.acc_scale,overall=summarize(vals),phases={str(k):summarize(v) for k,v in phases.items()})
    if a.cpp:
        result["cpp_overall"]=summarize(cppvals)
        result["cpp_parity"]=dict(exact_candidate=sum(p==q for p,q,_,_ in parity),windows=len(parity),
             max_quality_error=max((abs(c.get("quality",0)-s["quality"]) for _,_,c,s in parity if "quality" in s),default=0),
             max_statistical_error=max((abs(c.get("statistical",0)-s["statistical_bpm"]) for _,_,c,s in parity if s.get("statistical_bpm") is not None),default=0),
             max_host_ms=max((c["elapsed_ms"] for _,_,c,_ in parity),default=0),
             workspace_bytes=max((c["workspace_bytes"] for _,_,c,_ in parity),default=0))
    print(json.dumps(result,sort_keys=True))
if __name__=='__main__':main()
