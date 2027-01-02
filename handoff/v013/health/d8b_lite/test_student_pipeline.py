"""Integrated C++ student vs locked Python student, independent synthetic seed."""
import os
os.environ.setdefault("OPENBLAS_NUM_THREADS","1")
os.environ.setdefault("OMP_NUM_THREADS","1")
from pathlib import Path
import sys
import json
import numpy as np
from benchmark_public import run_cpp,eval_student
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'motion_spectrum'))
from test_integrated_d5 import make,POS,NEG
rng=np.random.default_rng(299167)
data=[]
for kind in POS+NEG:
 for j in range(3):
  o,a,fs,t=make(kind,rng)
  o=o.astype(np.float32).astype(float);a=a.astype(np.float32).astype(float)
  p=eval_student(o,a);c=run_cpp(Path(sys.argv[1]),o,a)
  data.append((p,c,t))
ag=sum((p.get("candidate_bpm") or 0)==c["bpm"] for p,c,_ in data)
paired=[(p,c) for p,c,_ in data if "quality" in p]
print(json.dumps(dict(n=len(data),exact_candidate=ag,exact_events=sum(p.get("observed_events",0)==c["events"] for p,c in paired),
      with_quality=len(paired),quality_max=max(abs(p["quality"]-c["quality"]) for p,c in paired),
      statistical_max=max(abs(p["statistical_bpm"]-c["statistical"]) for p,c in paired),
      max_host_ms=max(c["elapsed_ms"] for p,c,_ in data),workspace_bytes=data[0][1]["workspace_bytes"],
      phase_bytes=data[0][1]["phase_bytes"])))
# Quality score and rate parity should survive quantization, but a real borderline
# decision may differ. Keep any difference explicit instead of adjusting thresholds.
assert ag>=len(data)-1
assert max(abs(p["quality"]-c["quality"]) for p,c in paired)<.01
assert max(abs(p["statistical_bpm"]-c["statistical"]) for p,c in paired)<1.
