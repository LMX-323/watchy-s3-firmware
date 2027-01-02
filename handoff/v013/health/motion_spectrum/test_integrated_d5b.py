from pathlib import Path
import sys,json,pickle,itertools
from test_integrated_d5 import cache,run,metrics,objective
from wrist_integrated_d5b import refine
def main(path):
    cfg=json.loads((path/'locked_config.json').read_text())['config']
    with (path/'dev_features.pkl').open('rb') as f:dev=pickle.load(f)
    base=run(dev,cfg)
    results=[]
    for gamma,bonus,tol in itertools.product((.45,.70,1.),(.17,.24,.32),(.14,.22)):
        params=dict(gamma=gamma,min_bonus=bonus,tolerance=tol)
        rows=[(k,i,t,refine(feat,v,cfg,params)) for (k,i,t,feat),(_,_,_,v) in zip(dev,base)]
        met=metrics(rows);results.append(dict(params=params,metrics=met,objective=objective(met),overlap_metrics=metrics([q for q in rows if q[0]=='overlap'])))
    results.sort(key=lambda v:(v['objective'],v['overlap_metrics']['good']),reverse=True)
    best=results[0];print('D5b LOCKED',best,'baseline',metrics(base),flush=True)
    (path/'d5b_lock.json').write_text(json.dumps(best,indent=2,default=lambda x:x.item()))
    # New independent test seed, separate from D5's development and first
    # holdout. No subsequent tuning on this report.
    val=cache(806311,8,6,path/'holdout2_features.pkl');vb=run(val,cfg)
    both=[(k,i,t,refine(feat,v,cfg,best['params'])) for (k,i,t,feat),(_,_,_,v) in zip(val,vb)]
    result=dict(chosen=best,sweep=results,baseline=metrics(vb),candidate=metrics(both),
      by_class={k:dict(d5=metrics([v for v in vb if v[0]==k]),d5b=metrics([v for v in both if v[0]==k])) for k in set(v[0] for v in both)},cases=[dict(kind=k,idx=i,truth=t,baseline=old,refined=r) for (k,i,t,r),(_,_,_,old) in zip(both,vb)])
    print('HOLDOUT2',result['baseline'],result['candidate'],flush=True);print('CLASS',result['by_class'],flush=True)
    (path/'d5b_summary.json').write_text(json.dumps(result,indent=2,default=lambda x:x.item()))
if __name__=='__main__':main(Path(sys.argv[1]))
