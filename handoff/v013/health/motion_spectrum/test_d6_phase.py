from pathlib import Path
import sys,pickle,itertools
from test_peak_confidence_d6 import prepare_rows,base,metrics,objective,dump,cache,contaminated_cache
from wrist_peak_phase_d6c import phase_evidence,arbitrate

def ph(rows,path):
    if path.exists():
        with path.open('rb') as s:return pickle.load(s)
    out=[]
    for k,i,t,f,v,b in rows:
        out.append((k,i,t,f,b,phase_evidence(f,v)))
    with path.open('wb') as s:pickle.dump(out,s)
    return out
def run(rows,p):return [(k,i,t,arbitrate(f,b,e,**p)) for k,i,t,f,b,e in rows]
def baseph(rows):return [(k,i,t,b) for k,i,t,f,b,e in rows]
def main(path,old):
    with (old/'dev_features.pkl').open('rb') as s:d0=pickle.load(s)
    with (path/'dev_targeted.pkl').open('rb') as s:d1=pickle.load(s)
    rows=ph(prepare_rows(d0+d1),path/'phase_dev.pkl');b=baseph(rows);bb=metrics(b);print('PHASE DEV BASE',bb,flush=True)
    results=[]
    for minimum,margin,require,recover in itertools.product((.18,.24,.30,.36),(1.15,1.35),(.76,.86),(False,True)):
        p=dict(minimum=minimum,margin=margin,require=require,recover=recover)
        rr=run(rows,p);m=metrics(rr);results.append(dict(config=p,metrics=m,objective=objective(m),changed=sum(x[3].get('phase_used',False) for x in rr)))
    best=max(results,key=lambda r:(r['objective'],r['metrics']['stronggood'],r['metrics']['good']))
    dump(path/'phase_lock.json',best);print('LOCKED PHASE',best,flush=True)
    # No testing data used in any threshold selection.
    d0=cache(168195,5,4,path/'phase_test_general.pkl');d1=contaminated_cache(168196,5,path/'phase_test_targeted.pkl')
    v=ph(prepare_rows(d0+d1),path/'phase_val.pkl');b=baseph(v);rr=run(v,best['config'])
    result=dict(chosen=best,sweep=results,development_baseline=bb,baseline=metrics(b),candidate=metrics(rr),
        general=dict(baseline=metrics(b[:len(d0)]),candidate=metrics(rr[:len(d0)])),targeted=dict(baseline=metrics(b[len(d0):]),candidate=metrics(rr[len(d0):])),
        cases=[dict(kind=k,idx=i,truth=t,baseline=old,candidate=new) for (k,i,t,old),(_,_,_,new) in zip(b,rr)])
    dump(path/'phase_summary.json',result);print('PHASE HOLDOUT',result['baseline'],result['candidate'],flush=True);print('GENERAL',result['general'],'TARGETED',result['targeted'],flush=True)
if __name__=='__main__':main(Path(sys.argv[1]),Path(sys.argv[2]))
