"""Independent synthetic ablations. No device/private or reference data."""
import json,sys
from pathlib import Path
import numpy as np
from test_integrated_d5 import make,metrics,POS,NEG,pulse
from test_peak_confidence_d6 import contaminated,KINDS
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import alternate_motion,baseline,run_stage,stages
from wrist_integrated_d5b import LOCKED_D5,LOCKED_D5B
from wrist_spectral_consensus_d7 import spectral_hypothesis

def near_motion(kind,rng):
    # Identical/near cadence, moving coupling, and no true pulse controls.
    fs=50.; t=np.arange(650)/fs
    hr=rng.uniform(50,130); f=hr/60
    fm=f+rng.uniform(-.12,.12)
    centers=np.arange(rng.uniform(.3,.6),12.8,1/f)
    base=sum((rng.uniform(.015,.05)*pulse(t,c,rng.uniform(.08,.15)) for c in centers),np.zeros(len(t)))
    env=.6+.4*np.sin(2*np.pi*.12*t+rng.uniform(0,6.28))
    phase=2*np.pi*fm*t+rng.uniform(0,6.28)
    mag=rng.uniform(25,250)
    ax=mag*env*np.sin(phase); ay=.7*mag*env*np.cos(phase+.5); az=.35*mag*np.sin(phase*.85+.2)
    acc=np.c_[ax,ay,az+1000]+rng.normal(0,2,(len(t),3))
    # Independently varying signed coupling with amplitude modulation.
    coupling=.7+.6*np.sin(2*np.pi*.19*t+rng.uniform(0,6.28))
    artifact=coupling*(.0005*ax+.00015*ay+.000001*ax*ay)
    if kind=='near_motion_negative':base*=0; hr=None
    if kind=='near_motion_burst':base*=.2+.8*np.cos(.21*t)**2
    x=np.c_[base+artifact,base*rng.uniform(.8,1.3)+artifact*rng.uniform(.85,1.15)]
    x+=rng.normal(0,.002,x.shape)
    return (1+x/100)*np.array([106000,154000]),acc,fs,hr

def data(seed,n,nt):
    rng=np.random.default_rng(seed)
    for k in POS+NEG:
        for i in range(n):yield k,i,make(k,rng)
    for k in KINDS:
        for i in range(nt):yield 'target_'+k,i,contaminated(k,rng)
    for k in ('near_motion','near_motion_burst','near_motion_negative'):
        for i in range(nt):yield k,i,near_motion(k,rng)

def main(output,seed,n,nt):
    results={};rows=[]
    for k,i,(o,a,fs,t) in data(seed,n,nt):
        raw=o.tobytes();f=prepare(o,a,fs);g=alternate_motion(f,a)
        # Individual operations, then combinations.
        vs=dict(base=baseline(f),motion=baseline(g),shape_only=run_stage(f,shape=True),
                rescue_only=run_stage(f,soft=True),local_only=run_stage(f,local=True),
                motion_shape=run_stage(g,shape=True),
                motion_shape_rescue=run_stage(g,shape=True,soft=True),
                all=run_stage(g,shape=True,soft=True,local=True),
                no_motion=run_stage(f,shape=True,soft=True,local=True),
                motion_local=run_stage(g,local=True),spectral_base=spectral_hypothesis(f),spectral_motion=spectral_hypothesis(g))
        assert o.tobytes()==raw
        for v in vs.values():
            assert v['research_only']
            if k in ('contact','saturation'):assert v.get('candidate_bpm') is None
        rows.append(dict(kind=k,i=i,truth=t,results=vs))
        if i==0:print(k,flush=True)
    def mt(key,rr):
        # pressure controls remain distinct no matter the provenance.
        return metrics([('pressure_only' if r['kind'].endswith('pressure_only') else r['kind'],r['i'],r['truth'],r['results'][key]) for r in rr])
    summary={key:mt(key,rows) for key in rows[0]['results']}
    by={kind:{key:mt(key,[r for r in rows if r['kind']==kind]) for key in summary} for kind in sorted(set(r['kind'] for r in rows))}
    output.write_text(json.dumps(dict(seed=seed,summary=summary,by_kind=by,rows=rows),indent=2,default=lambda x:x.item()),encoding='utf8')
    print(json.dumps(summary,indent=2,default=lambda x:x.item()))
if __name__=='__main__':main(Path(sys.argv[1]),int(sys.argv[2]),int(sys.argv[3]),int(sys.argv[4]))
