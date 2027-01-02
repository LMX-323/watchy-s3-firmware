from pathlib import Path
import sys,json,pickle,itertools
from test_integrated_d5 import cache,run,metrics,objective
from wrist_integrated_d5b import refine
from wrist_integrated_d5c import local_features,refine_local

def evaluate_set(data,cfg,p):
    base=run(data,cfg)
    return [(k,i,t,refine(f,r,cfg,p),local_features(f)) for (k,i,t,f),(_,_,_,r) in zip(data,base)]

def main(path):
    cfg=json.loads((path/'locked_config.json').read_text())['config'];p=json.loads((path/'d5b_lock.json').read_text())['params']
    with (path/'dev_features.pkl').open('rb') as f:dev=pickle.load(f)
    d=evaluate_set(dev,cfg,p);results=[]
    for score,dur in itertools.product((.22,.27,.32), (3.,3.8,4.5)):
        par=dict(score=score,duration=dur);rr=[(k,i,t,refine_local(r,w,par)) for k,i,t,r,w in d];m=metrics(rr)
        results.append(dict(params=par,metrics=m,objective=objective(m)))
    results.sort(key=lambda x:x['objective'],reverse=True);best=results[0];base=metrics([(k,i,t,r) for k,i,t,r,w in d])
    print('D5c DEV',base,best,flush=True)
    (path/'d5c_lock.json').write_text(json.dumps(best,indent=2,default=lambda x:x.item()))
    if best['objective']<=objective(base):
        print('No development benefit; not promoting D5c',flush=True);return
    # New independent validation only if the alternative shows development value.
    val=cache(407121,6,5,path/'holdout3_features.pkl')
    base=evaluate_set(val,cfg,p);rr=[(k,i,t,refine_local(r,w,best['params'])) for k,i,t,r,w in base]
    res=dict(chosen=best,sweep=results,baseline=metrics([(k,i,t,r) for k,i,t,r,w in base]),candidate=metrics(rr),cases=[dict(kind=k,idx=i,truth=t,baseline=old,refined=r) for (k,i,t,r),(_,_,_,old,w) in zip(rr,base)])
    print('HOLDOUT3',res['baseline'],res['candidate'],flush=True);(path/'d5c_summary.json').write_text(json.dumps(res,indent=2,default=lambda x:x.item()))
if __name__=='__main__':main(Path(sys.argv[1]))
