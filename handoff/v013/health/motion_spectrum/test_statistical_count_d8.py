"""D8 count-first research development; labels only used for scoring."""
import json,sys,itertools
from pathlib import Path
import numpy as np
from test_integrated_d5 import make,pulse,metrics,objective
from test_local_consensus_d7 import data
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_statistical_count_d8 import features,evaluate_count,LOCKED

def additional(kind,rng):
    o,a,fs,t=make('variable_weak' if kind=='weak_spike' else 'regular',rng)
    tt=np.arange(len(o))/fs
    if kind=='noisy_spike':
        t=None
        o=(1+np.c_[rng.normal(0,.002,len(o)),rng.normal(0,.002,len(o))]/100)*np.array([106000,154000])
    for at in rng.uniform(.5,12.4,rng.integers(1,4)):
        p=rng.uniform(.12,.55)*pulse(tt,at,rng.uniform(.04,.16))
        o=o*(1+np.c_[p,p*rng.uniform(.65,1.4)]/100)
        a=a+np.c_[p,-.5*p,.25*p]*rng.uniform(200,1200)
    return o,a,fs,t

def build(seed,n,nt):
    rng=np.random.default_rng(seed+327)
    cases=list(data(seed,n,nt))
    for k in ('weak_spike','regular_spike','noisy_spike'):
        for i in range(nt):cases.append((k,i,additional(k,rng)))
    out=[]
    for k,i,(o,a,fs,t) in cases:
        raw=o.tobytes();f=prepare(o,a,fs)
        g0=features(f,local=False);g1=features(f,local=True)
        assert raw==o.tobytes()
        out.append((k,i,t,baseline(f),g0,g1))
        if i==0:print('prepared',k,flush=True)
    return out

def met(rows):
    return metrics([('pressure_only' if r[0].endswith('pressure_only') else r[0],r[1],r[2],r[3]) for r in rows])
def score(rows):
    m=met(rows)
    # Wrong or unsupported values cost more than abstaining.
    return objective(m)-.60*m['pressure_candidates']-.20*m['pressure_higher']
def run(ds,cfg):
    p=cfg.copy();local=p.pop('local')
    return [(k,i,t,evaluate_count(g1 if local else g0,**p)) for k,i,t,b,g0,g1 in ds]
def dump(p,r):p.write_text(json.dumps(r,indent=2,default=lambda x:x.item()),encoding='utf8')
def main(path,mode,seed,n,nt):
    ds=build(seed,n,nt);base=[(k,i,t,b) for k,i,t,b,g0,g1 in ds]
    if mode=='dev':
        result=[];cfgs=[]
        # Cache fixed candidate rates/scores then sweep only the decision threshold.
        for local,motion,cred,gamma,floor in itertools.product((False,True),(.5,1.3,2.4),(.40,.80),(.45,.85),(.30,.60)):
            cfg=dict(LOCKED,local=local,motion_strength=motion,cred_strength=cred,overlap_gamma=gamma,activity_floor=floor,threshold=0.)
            raw=run(ds,cfg)
            for th in (.40,.48,.56,.64,.72):
                rows=[]
                for k,i,t,v in raw:
                    q=v.copy()
                    if q.get('candidate_bpm') is not None:
                        if q['quality']<th:q.update(candidate_bpm=None,support='none',reason='low_count_confidence')
                        elif q['quality']<max(.66,th+.15):q['support']='weak'
                    rows.append((k,i,t,q))
                p=dict(cfg,threshold=th);result.append(dict(cfg=p,metrics=met(rows),objective=score(rows)))
        result.sort(key=lambda r:(r['objective'],r['metrics']['good'], -r['metrics']['wrong']),reverse=True)
        dump(path/'dev_d8_grid.json',dict(seed=seed,baseline=met(base),selected=result[0],grid=result))
        dump(path/'d8_locked.json',result[0]['cfg'])
        print('BASE DEV',met(base));print('SELECTED',result[0],flush=True)
    else:
        cfg=json.loads((path/'d8_locked.json').read_text());new=run(ds,cfg);loose=run(ds,dict(cfg,threshold=0.))
        baseline_m=met(base);new_m=met(new);loose_m=met(loose)
        kinds=sorted(set(x[0] for x in base))
        by={k:dict(base=met([x for x in base if x[0]==k]),new=met([x for x in new if x[0]==k])) for k in kinds}
        dump(path/f'{mode}_d8.json',dict(seed=seed,config=cfg,baseline=baseline_m,new=new_m,loose=loose_m,by_kind=by,rows=[dict(kind=k,i=i,truth=t,base=b,new=c,loose=d) for (k,i,t,b),(_,_,_,c),(_,_,_,d) in zip(base,new,loose)]))
        print('BASE',baseline_m);print('NEW',new_m);print('LOOSE',loose_m)
if __name__=='__main__':main(Path(sys.argv[1]),sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),int(sys.argv[5]))
