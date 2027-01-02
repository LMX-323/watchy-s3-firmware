from pathlib import Path
import json,sys
from test_local_consensus_d7 import data
from test_integrated_d5 import metrics
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline,run_stage
from wrist_modulated_motion_d7f import alternative
from wrist_segment_vote_d7g import segment_vote
def main(p,seed,n,nt):
 rows=[]
 for k,i,(o,a,fs,t) in data(seed,n,nt):
    raw=o.tobytes();f=prepare(o,a,fs);g=alternative(f,a)
    vs=dict(base=baseline(f),previous_no_motion=run_stage(f,shape=True,soft=True,local=True),
            modulated=baseline(g),modulated_shape_local=run_stage(g,shape=True,local=True),segmented=segment_vote(f,a),modulated_segmented=segment_vote(g,a))
    row=dict(kind=k,i=i,truth=t,chosen=g.get('correction_model','original'),results=vs);rows.append(row)
    assert raw==o.tobytes()
    for v in vs.values():
      if k in ('contact','saturation'):assert v.get('candidate_bpm') is None
    if i==0: print(k,flush=True)
 def mt(key,rr):
    return metrics([('pressure_only' if r['kind'].endswith('pressure_only') else r['kind'],r['i'],r['truth'],r['results'][key]) for r in rr])
 m={key:mt(key,rows) for key in rows[0]['results']}
 p.write_text(json.dumps(dict(seed=seed,summary=m,rows=rows),indent=2,default=lambda x:x.item()),encoding='utf8')
 print(json.dumps(m,indent=2,default=lambda x:x.item()))
if __name__=='__main__':main(Path(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
