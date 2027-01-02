from pathlib import Path
import sys,json,itertools
from test_event_density_d8b import data,additional,met,score,dump
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_statistical_count_d8 import features,evaluate_count
from wrist_event_density_d8b import event_features,evaluate_events
from wrist_count_consensus_d8c import combine
import numpy as np
def build(path,seed,n,nt):
 cfg=json.loads((path/'d8_locked.json').read_text());loc=cfg.pop('local')
 cf2=json.loads((path/'d8b_locked.json').read_text());loc2=cf2.pop('local')
 rng=np.random.default_rng(seed+327);cases=list(data(seed,n,nt))
 for k in ('weak_spike','regular_spike','noisy_spike'):
  for i in range(nt):cases.append((k,i,additional(k,rng)))
 out=[]
 for k,i,(o,a,fs,t) in cases:
  f=prepare(o,a,fs);g=features(f,loc);g2=event_features(f,loc2)
  a1=evaluate_count(g,**dict(cfg,threshold=0.));b1=evaluate_events(g2,**dict(cf2,threshold=0.))
  out.append((k,i,t,baseline(f),a1,b1));
  if i==0:print('prepared',k,flush=True)
 return out

def run(ds,p):return [(k,i,t,combine(a,b,**p)) for k,i,t,_,a,b in ds]

def stats(rows):
 pos=[r for r in rows if r[2] is not None];withrange=[(t,v['descriptive_range']) for k,i,t,v in pos if v.get('descriptive_range') is not None]
 accepted=[(t,v['descriptive_range']) for k,i,t,v in pos if v.get('candidate_bpm') is not None]
 def q(x):
  return dict(n=len(x),contains=sum(lo<=t<=hi for t,(lo,hi) in x),median_width=float(np.median([hi-lo for t,(lo,hi) in x])) if x else None)
 return dict(metrics=met(rows),range_all=q(withrange),range_accepted=q(accepted))
def main(path,mode,seed,n,nt):
 ds=build(path,seed,n,nt);base=[(k,i,t,v) for k,i,t,v,*_ in ds]
 if mode=='dev':
  result=[]
  for m,t,l in itertools.product((.60,.66,.72,.78),(.12,.20,.30),(30.,45.)):
   cfg=dict(minimum=m,tolerance=t,range_limit=l);rr=run(ds,cfg);result.append(dict(config=cfg,stats=stats(rr),objective=score(rr)))
  result.sort(key=lambda r:r['objective'],reverse=True);dump(path/'d8c_locked.json',result[0]['config']);dump(path/'dev_d8c_grid.json',dict(baseline=met(base),grid=result));print(result[0],flush=True)
 else:
  cfg=json.loads((path/'d8c_locked.json').read_text());new=run(ds,cfg)
  dump(path/f'{mode}_d8c.json',dict(seed=seed,config=cfg,baseline=met(base),new=stats(new),rows=[dict(kind=k,i=i,truth=t,base=v,count_a=a,count_b=b,new=c) for (k,i,t,v,a,b),(_,_,_,c) in zip(ds,new)]))
  print('BASE',met(base));print('NEW',stats(new))
if __name__=='__main__':main(Path(sys.argv[1]),sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]))
