from pathlib import Path
import sys,pickle,itertools
from test_peak_confidence_d6 import prepare_rows,base,run,metrics,objective,dump,cache,contaminated_cache

def main(path,old):
    with (old/'dev_features.pkl').open('rb') as s:d0=pickle.load(s)
    with (path/'dev_targeted.pkl').open('rb') as s:d1=pickle.load(s)
    rows=prepare_rows(d0+d1);bb=metrics(base(rows));print('BASE DEV',bb,flush=True)
    results=[]
    for softness,cut,motion,threshold in itertools.product((.7,1.4),(.7,.95),(.0,.8),(.24,.26)):
        p=dict(mode='relative',softness=softness,motion=motion,threshold=threshold,cut=cut,overlap=True)
        r=run(rows,p);m=metrics(r);results.append(dict(config=p,metrics=m,objective=objective(m)))
        print('DEV REL',p,m,flush=True)
    best=max(results,key=lambda r:(r['objective'],r['metrics']['stronggood'],r['metrics']['good']))
    dump(path/'relative_lock.json',best);print('LOCKED REL',best,flush=True)
    # Independent new seed. Absolute-weight validation never enters this sweep.
    d0=cache(1073193,6,5,path/'relative_test_general.pkl');d1=contaminated_cache(1073194,6,path/'relative_test_targeted.pkl')
    v=prepare_rows(d0+d1);b=base(v);rr=run(v,best['config'])
    result=dict(chosen=best,sweep=results,development_baseline=bb,baseline=metrics(b),candidate=metrics(rr),
        general=dict(baseline=metrics(b[:len(d0)]),candidate=metrics(rr[:len(d0)])),targeted=dict(baseline=metrics(b[len(d0):]),candidate=metrics(rr[len(d0):])),
        by_class={k:dict(baseline=metrics([x for x in b if x[0]==k]),candidate=metrics([x for x in rr if x[0]==k])) for k in sorted(set(x[0] for x in v))},
        cases=[dict(kind=k,idx=i,truth=t,baseline=old,candidate=new) for (k,i,t,old),(_,_,_,new) in zip(b,rr)])
    dump(path/'relative_summary.json',result);print('REL HOLDOUT',result['baseline'],result['candidate'],flush=True);print('GENERAL',result['general'],'TARGETED',result['targeted'],flush=True)

if __name__=='__main__':main(Path(sys.argv[1]),Path(sys.argv[2]))
