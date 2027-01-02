from pathlib import Path
import json,sys,itertools
import numpy as np
from test_statistical_count_d8 import data,additional,met,score,dump
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_event_density_d8b import event_features,evaluate_events,LOCKED
def build(seed,n,nt):
 rng=np.random.default_rng(seed+327);cases=list(data(seed,n,nt))
 for k in ('weak_spike','regular_spike','noisy_spike'):
  for i in range(nt):cases.append((k,i,additional(k,rng)))
 out=[]
 for k,i,(o,a,fs,t) in cases:
  raw=o.tobytes();f=prepare(o,a,fs);g0=event_features(f,False);g1=event_features(f,True)
  assert raw==o.tobytes();out.append((k,i,t,baseline(f),g0,g1))
  if i==0:print('prepared',k,flush=True)
 return out
def run(ds,cfg):
 p=cfg.copy();loc=p.pop('local')
 return [(k,i,t,evaluate_events(g1 if loc else g0,**p)) for k,i,t,b,g0,g1 in ds]
def main(path,mode,seed,n,nt):
 ds=build(seed,n,nt);base=[(k,i,t,b) for k,i,t,b,g0,g1 in ds]
 if mode=='dev':
  result=[]
  for loc,motion,cred,repeat in itertools.product((False,True),(.5,1.3,2.4),(.15,.5,.85),(.15,.4)):
   cfg=dict(LOCKED,local=loc,motion_strength=motion,cred_strength=cred,shape_repeat=repeat,threshold=0.)
   raw=run(ds,cfg)
   for th in (.40,.48,.56,.64,.72,.78):
    rows=[]
    for k,i,t,v in raw:
     q=v.copy()
     if q.get('candidate_bpm') is not None:
      if q['quality']<th:q.update(candidate_bpm=None,support='none',reason='low_count_confidence')
      elif q['quality']<max(.66,th+.15):q['support']='weak'
     rows.append((k,i,t,q))
    p=dict(cfg,threshold=th);result.append(dict(cfg=p,metrics=met(rows),objective=score(rows)))
  result.sort(key=lambda r:(r['objective'],r['metrics']['good'],-r['metrics']['wrong']),reverse=True)
  dump(path/'dev_d8b_grid.json',dict(seed=seed,baseline=met(base),selected=result[0],grid=result));dump(path/'d8b_locked.json',result[0]['cfg'])
  print('BASE',met(base));print('LOCKED',result[0])
 else:
  cfg=json.loads((path/'d8b_locked.json').read_text());new=run(ds,cfg);loose=run(ds,dict(cfg,threshold=0.))
  kinds=sorted(set(x[0] for x in base));by={k:dict(base=met([x for x in base if x[0]==k]),new=met([x for x in new if x[0]==k])) for k in kinds}
  dump(path/f'{mode}_d8b.json',dict(seed=seed,config=cfg,baseline=met(base),new=met(new),loose=met(loose),by_kind=by,rows=[dict(kind=k,i=i,truth=t,base=b,new=c,loose=d) for (k,i,t,b),(_,_,_,c),(_,_,_,d) in zip(base,new,loose)]))
  print('BASE',met(base));print('NEW',met(new));print('LOOSE',met(loose))
if __name__=='__main__':main(Path(sys.argv[1]),sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]))
