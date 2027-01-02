"""Private/local-only portable teacher/student replay, aggregate output.

Run both host exes on verified contiguous/aligned 50Hz inputs from NPZ files:
opt shape N×2 or K×N×2, acc shape N×3 or K×N×3 (ADC counts and mg).
Optional true ECG bpm arrays; absence is never replaced with teacher labels.
Measured effective fs is optional and is separately evaluated in the Python
teacher oracle, never silently treated as equivalent to fixed 50Hz.
"""
import os
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
os.environ.setdefault('OMP_NUM_THREADS','1')
import argparse
import json
from pathlib import Path
import sys
import numpy as np
from benchmark_public import run_cpp,summarize
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from wrist_integrated_d5 import prepare
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_statistical_d8_frozen import B
def evaluate(teacher_exe,student_exe,cases):
    # cases are (opt,acc,measured_fs or None,independent_HR or None)
    a=[];b=[];refs=[];statdiff=[];qdiff=[];measured=0;measured_diff=0;measured_accept=0
    phase=0;workspace=0;teacher_workspace=0;times_t=[];times_s=[]
    prep_t=prep_s=both_prepared=0
    for opt,acc,fs,ref in cases:
        opt=np.asarray(opt,float);acc=np.asarray(acc,float)
        if not (300<=len(opt)<=700 and opt.shape==(len(opt),2) and acc.shape==(len(opt),3)):
            raise ValueError('bad contiguous aligned window')
        t=run_cpp(teacher_exe,opt,acc);s=run_cpp(student_exe,opt,acc)
        ta=t.get('bpm') or None;sb=s.get('bpm') or None;a.append(ta);b.append(sb);refs.append(ref)
        prep_t+=bool(t.get('valid'));prep_s+=bool(s.get('valid'))
        both_prepared+=bool(t.get('valid') and s.get('valid'))
        if t.get('events',0)>=4 and s.get('events',0)>=4:
            statdiff.append(abs(t['statistical']-s['statistical']))
            qdiff.append(abs(t['quality']-s['quality']))
        if fs is not None:
            f=prepare(opt,acc,float(fs));p=evaluate_events(event_features(f),**B);measured+=1
            y=p.get('candidate_bpm') or None;measured_diff+=y!=ta;measured_accept+=bool(y)
        phase=max(phase,s.get('phase_bytes',0));workspace=max(workspace,s.get('workspace_bytes',0))
        teacher_workspace=max(teacher_workspace,t.get('workspace_bytes',0))
        if t.get('valid'):times_t.append(t.get('elapsed_ms',0))
        if s.get('valid'):times_s.append(s.get('elapsed_ms',0))
    shared=[abs(x-y) for x,y in zip(a,b) if x is not None and y is not None]
    def mean(v):return float(np.mean(v)) if v else None
    result=dict(windows=len(a),teacher_accepted=sum(x is not None for x in a),student_accepted=sum(x is not None for x in b),
      teacher_prepared=prep_t,student_prepared=prep_s,both_prepared=both_prepared,
      agreement=sum((x is None)==(y is None) for x,y in zip(a,b)),exact_bpm_or_both_none=sum(x==y for x,y in zip(a,b)),
      teacher_only=sum(x is not None and y is None for x,y in zip(a,b)),student_only=sum(x is None and y is not None for x,y in zip(a,b)),
      shared=len(shared),shared_bpm_mae=mean(shared),shared_within5=sum(x<=5 for x in shared),
      statistical_pairs=len(statdiff),statistical_mae=mean(statdiff),quality_mae=mean(qdiff),
      teacher_host_ms_mean=mean(times_t),student_host_ms_mean=mean(times_s),
      teacher_host_ms_max=max(times_t,default=0),student_host_ms_max=max(times_s,default=0),
      workspace_bytes=workspace,phase_bytes=phase,teacher_workspace_bytes=teacher_workspace,
      measured_fs_rounds=measured,measured_fs_teacher_accepted=measured_accept,measured_vs_fixed_teacher_diff=measured_diff)
    truth=[(x,y,float(z)) for x,y,z in zip(a,b,refs) if z is not None]
    if truth:result['independent_reference']=summarize(truth)
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--teacher',type=Path,required=True);p.add_argument('--student',type=Path,required=True);p.add_argument('--npz',type=Path,action='append',required=True);args=p.parse_args()
    cases=[]
    for file in args.npz:
        with np.load(file,allow_pickle=False) as z:
            o,x=z['opt'],z['acc']
            if o.ndim==2:o=o[None,...];x=x[None,...]
            if o.ndim!=3 or x.ndim!=3 or len(o)!=len(x):raise ValueError('bad input shape')
            fs=np.broadcast_to(z['measured_fs'],(len(o),)) if 'measured_fs' in z else [None]*len(o)
            hr=np.broadcast_to(z['ref_bpm'],(len(o),)) if 'ref_bpm' in z else [None]*len(o)
            cases.extend(zip(o,x,fs,hr))
    print(json.dumps(evaluate(args.teacher,args.student,cases),sort_keys=True))
if __name__=='__main__':main()
