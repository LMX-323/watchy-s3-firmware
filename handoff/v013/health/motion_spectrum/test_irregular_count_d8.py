"""Independent irregular beat-count stress cases, including pure artifacts."""
import json,sys
from pathlib import Path
import numpy as np
from test_integrated_d5 import pulse,metrics
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_statistical_count_d8 import features,evaluate_count

def make(kind,rng):
 fs=50.;n=650;t=np.arange(n)/fs;duration=n/fs
 # Arbitrary individual intervals rather than fixed sinusoid.
 centers=[];at=rng.uniform(.25,.6)
 while at<duration-.2:
  centers.append(at);at+=rng.uniform(.43,1.28)
 hr=60*len(centers)/duration
 base=np.zeros(n)
 for i,at in enumerate(centers):
  amp=rng.uniform(.009,.045);width=rng.uniform(.075,.15)
  base+=amp*pulse(t,at,width)
  if i%4==0:base+=amp*.25*pulse(t,at+.17,width*.65)
 if kind in ('irregular_motion','irregular_burst','motion_only'):
  mag=rng.uniform(35,240);f=rng.uniform(.8,2.2);phase=2*np.pi*f*t
  x=mag*np.sin(phase);yy=.6*mag*np.cos(phase);z=.4*mag*np.sin(phase*.8)
  art=.00032*x+.00020*yy+.0000012*x*yy
 else:x=yy=z=np.zeros(n);art=np.zeros(n)
 if kind in ('irregular_burst','noisy_burst'):
  for at in rng.uniform(.5,12.4,3):
   p=rng.uniform(.10,.40)*pulse(t,at,.10);art+=p;x+=1000*p
 if kind in ('motion_only','noisy_burst'):base*=0;hr=None
 a=np.c_[x,yy,z+1000]+rng.normal(0,2,(n,3))
 o=(1+(np.c_[base+art,1.10*base+.95*art]+rng.normal(0,.0015,(n,2)))/100)*np.array([106000,154000])
 return o,a,fs,hr

def main(path):
 cfg=json.loads((path/'d8_locked.json').read_text());local=cfg.pop('local');rng=np.random.default_rng(526405)
 rows=[]
 for k in ('irregular','irregular_motion','irregular_burst','motion_only','noisy_burst'):
  for i in range(12):
   o,a,fs,t=make(k,rng);orig=o.tobytes();f=prepare(o,a,fs);g=features(f,local);b=baseline(f);v=evaluate_count(g,**cfg)
   assert o.tobytes()==orig;rows.append(dict(kind=k,i=i,truth=t,base=b,new=v))
  print(k,flush=True)
 out={}
 for name in ('base','new'):
  out[name]=metrics([(r['kind'],r['i'],r['truth'],r[name]) for r in rows])
 print(out)
 (path/'irregular_d8.json').write_text(json.dumps(dict(summary=out,rows=rows),indent=2,default=lambda x:x.item()),encoding='utf8')
if __name__=='__main__':main(Path(sys.argv[1]))
