"""Ground-truth isolated pulse and overlapped pulse synthetic evaluation."""
import numpy as np,json
from wrist_overlap_weight import fit_cluster, weighted_count
from pathlib import Path
rng=np.random.default_rng(20270102)
def pulse(t,c,w,skew,power):
    s=np.where(t<c,w,w*skew)
    return np.exp(-.5*abs((t-c)/s)**power)
def synth(kind,w,sep,ratio,noise=.01,rng=rng):
    t=np.arange(100)/50;cc=.54
    # Shape intentionally differs from fit family, plus noise and baseline drift.
    y=pulse(t,cc,w,1.24,2.15)
    if kind=='dicrotic':y+=ratio*pulse(t,cc+sep,w*.55,1.1,2.0)
    elif kind=='two':y+=ratio*pulse(t,cc+sep,w*.9,1.31,1.85)
    y1=.035*(y+.016*(t-1)+rng.normal(0,noise,len(t)))
    y2=.048*(np.interp(t-.008,t,y)+.013*(t-1)+rng.normal(0,noise,len(t)))
    return t,np.c_[y1,y2]
def main():
    cases=[]
    for w in (.09,.15,.23):
        for repeat in range(4):
            cases.append(('single',w,0.,0.,repeat))
        for delay in (.16,.24):
            for ratio in (.25,.48):
                for repeat in range(2):
                    cases.append(('dicrotic',w,delay,ratio,repeat))
        for delay in (.32,.42,.56,.70):
            for ratio in (.35,.65,.95):
                for repeat in range(2):
                    cases.append(('two',w,delay,ratio,repeat))
    out=[]
    for kind,w,sep,ratio,rep in cases:
        t,y=synth(kind,w,sep,ratio);r=fit_cluster(t,y)
        out.append(dict(kind=kind,width=w,separation=sep,ratio=ratio,repeat=rep,truth=2 if kind=='two' else 1,**r))
    if __name__=='__main__':
        for kind in ('single','dicrotic','two'):
            q=[v for v in out if v['kind']==kind];err=np.mean([abs(v['weight']-v['truth']) for v in q]);weights=[v['weight'] for v in q]
            print(kind,len(q),'mean weight',round(np.mean(weights),3),'MAE',round(float(err),3),'p10-90',np.round(np.percentile(weights,[10,90]),3),'fractional>1.5',sum(v['weight']>1.5 for v in q),flush=True)
        for sep in (.32,.42,.56,.70):
            q=[v for v in out if v['kind']=='two' and v['separation']==sep]
            print('two gap',sep,'weighted mean',round(np.mean([v['weight'] for v in q]),3))
        assert all(1<=v['weight']<=2 for v in out)
        # Negative single/dicrotic false split and gain versus one-per-cluster.
        assert np.mean([v['weight'] for v in out if v['kind']!='two'])<1.25
        assert np.mean([v['weight'] for v in out if v['kind']=='two'])>1.25
    return out
if __name__=='__main__':
    out=main()
    import sys
    if len(sys.argv)>1:Path(sys.argv[1]).write_text(json.dumps(out,indent=2),encoding='utf8')
