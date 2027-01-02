"""D8d reuses D8b count structure; subthreshold peaks are soft observations."""
from pathlib import Path
import sys,json,itertools
import numpy as np
from test_event_density_d8b import data,additional,met,score,dump
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_event_density_d8b import event_features,evaluate_events,LOCKED
def build(seed,n,nt):
 rng=np.random.default_rng(seed+327);cases=list(data(seed,n,nt))
 for k in ('weak_spike','regular_spike','noisy_spike'):
  for i in range(nt):cases.append((k,i,additional(k,rng)))
 out=[]
 for k,i,(o,a,fs,t) in cases:
  f=prepare(o,a,fs);g=event_features(f,True,True);out.append((k,i,t,baseline(f),g))
  if i==0:print(k,flush=True)
 return out
def run(ds,p):return [(k,i,t,evaluate_events(g,**p)) for k,i,t,_,g in ds]
def main(path,mode,seed,n,nt):
 ds=build(seed,n,nt);base=[(k,i,t,b) for k,i,t,b,g in ds]
 if mode=='dev':
  z=[]
  for mo,cr,ww in itertools.product((1.3,2.4),(.15,.5),(.4,.8,1.2)):
   cfg=dict(LOCKED,motion_strength=mo,cred_strength=cr,shape_repeat=.15,weak_weight=ww,threshold=0.)
   raw=run(ds,cfg)
   for th in (.48,.56,.64,.72,.78):
    rr=[]
    for k,i,t,v in raw:
     q=v.copy()
     if q.get('candidate_bpm') is not None:
      if q['quality']<th:q.update(candidate_bpm=None,support='none',reason='low_count_confidence')
      elif q['quality']<max(.66,th+.15):q['support']='weak'
     rr.append((k,i,t,q))
    z.append(dict(config=dict(cfg,threshold=th),metrics=met(rr),objective=score(rr)))
  z.sort(key=lambda r:r['objective'],reverse=True);dump(path/'d8d_locked.json',z[0]['config']);dump(path/'dev_d8d_grid.json',dict(baseline=met(base),grid=z));print(z[0],flush=True)
 else:
  cfg=json.loads((path/'d8d_locked.json').read_text());r=run(ds,cfg);loose=run(ds,dict(cfg,threshold=0.))
  dump(path/f'{mode}_d8d.json',dict(seed=seed,baseline=met(base),new=met(r),loose=met(loose),rows=[dict(kind=k,i=i,truth=t,base=b,new=v,loose=u) for (k,i,t,b),(_,_,_,v),(_,_,_,u) in zip(base,r,loose)]))
  print('BASE',met(base));print('NEW',met(r));print('LOOSE',met(loose))
if __name__=='__main__':main(Path(sys.argv[1]),sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]))
