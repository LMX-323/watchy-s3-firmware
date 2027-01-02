"""D5-lite feature numerical checks; research, not accuracy calibration."""
import pathlib, sys, subprocess, tempfile, io
import numpy as np
here=pathlib.Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent/'motion_spectrum'))
from wrist_integrated_d5 import reliability
from wrist_peak_correction import _spectrum

def expect(o,a,fs=50):
    mo,morph=reliability(o,a,fs)
    f=np.arange(.60,3.01,.025);sp,amp=_spectrum(o,fs,f)
    phase=np.real(sp[:,0]*np.conj(sp[:,1]))/np.maximum(abs(sp[:,0]*sp[:,1]),1e-12)
    power=amp**2/(2*np.maximum(np.mean(o*o,axis=0),1e-12))
    joint=np.sqrt(power[:,0]*power[:,1])*np.maximum(phase,0)
    spec=[];ac=[]
    for T in 60/np.arange(36.,181.):
        near=abs(f-1/T)<=max(.075,fs/len(o))
        spec.append(float(np.max(joint[near],initial=0)))
        lag=max(1,round(T*fs));x=o[:-lag]-o[:-lag].mean(axis=0);y=o[lag:]-o[lag:].mean(axis=0)
        ac.append(np.min(np.sum(x*y,axis=0)/np.maximum(np.sqrt(np.sum(x*x,axis=0)*np.sum(y*y,axis=0)),1e-12)))
    return np.c_[mo,morph],np.c_[spec,ac]
def run(exe,n,seed):
    rng=np.random.default_rng(seed);t=np.arange(n)/50.
    f=.75+(seed%7)*.32;mot=1.1+(seed%3)*.46
    pulse=np.sin(t*2*np.pi*f);mv=np.sin(t*2*np.pi*mot)
    alpha=[0,.05,.1,.4][seed%4]
    xyz=np.c_[alpha*50*mv,alpha*100*np.sin(2*np.pi*.9*t),1000+alpha*200*mv]+rng.normal(0,alpha*4,(n,3))
    o=np.c_[.03*pulse+.014*mv*alpha,.02*np.sin(t*2*np.pi*f+.14)+.018*mv*alpha]+rng.normal(0,.0005,(n,2))
    o[n//3]+=.05;xyz[n//2]+=alpha*75
    if seed%6==5:o*=.0001
    if seed%9==8:
        xyz += rng.normal(0,400,(n,3));o += rng.normal(0,.1,(n,2))
    dat=np.c_[o,xyz].astype(np.float32).astype(float)
    raw=io.StringIO();np.savetxt(raw,dat,fmt='%.10g')
    p=subprocess.run([exe],input=f"{n}\n"+raw.getvalue(),text=True,capture_output=True,check=True)
    lines=p.stdout.splitlines();features=np.loadtxt(lines[:n]);spec=np.loadtxt(lines[n:])
    ref0,ref1=expect(dat[:,:2],dat[:,2:])
    err0=np.max(abs(features-ref0),axis=0);err1=np.max(abs(spec-ref1),axis=0)
    return err0,err1,list(map(int,p.stderr.split()))

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as d:
        exe=str(pathlib.Path(d)/'features')
        subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',str(here/'test_prepared_features_lite.cpp'),'-o',exe],check=True)
        mx0=np.zeros(2);mx1=np.zeros(2);usecs=[]
        for j in range(18):
            a,b,info=run(exe,[300,500,700][j%3],j)
            mx0=np.maximum(mx0,a);mx1=np.maximum(mx1,b)
            if j%3==2:usecs.append(info[2])
        print('total workspace and scratch',info[:2], '700-sample host prepare us median/max',np.median(usecs),max(usecs))
        print('max abs errors [motion, morph]',mx0,'[spectrum, autocorrelation]',mx1)
        assert np.all(mx0<[.002,.002]),mx0
        assert np.all(mx1<[.001,.001]),mx1
        print('PASS D5-lite motion reliability, morphology, spectral/autocorrelation approximation (18 synthetic windows)')
