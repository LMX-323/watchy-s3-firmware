"""D2 evaluation with identical seeds/inputs to D1, immutable R source."""
import numpy as np
import wrist_peak_correction_d2 as d
import wrist_peak_correction as prev
import test_wrist_peak_correction as t
def raw_ratio(opt):
    # Independent, illustrative AC/DC RMS ratio, not a calibrated SpO2 routine.
    v=np.asarray(opt,float);dc=v.mean(axis=0);ac=np.sqrt(np.mean((v-dc)**2,axis=0))
    return (ac[0]/dc[0])/(ac[1]/dc[1]) if ac[1]>0 else None
def one(opt,acc,fs):
    raw=opt.copy();r=raw_ratio(opt);out=d.analyze(opt,acc,fs)
    assert opt.dtype==raw.dtype and opt.shape==raw.shape and opt.tobytes()==raw.tobytes() and r==raw_ratio(opt)
    return out
def main():
    cases=[(hr,mo,t.make(hr,mo,noise=.0015,pulse=.024)) for hr in (48,60,72,90,108,132,156) for mo in (0,20,80,150) for q in range(3)]
    result=[(hr,mo,one(*v)) for hr,mo,v in cases]
    for mo in (0,20,80,150):
        rows=[(hr,r) for hr,m,r in result if m==mo]
        print(mo,'correct',sum(r['valid'] and abs(r['bpm']-hr)<=8 for hr,r in rows),'wrong',sum(r['valid'] and abs(r['bpm']-hr)>8 for hr,r in rows),'rejected',sum(not r['valid'] for hr,r in rows),flush=True)
    for hr in (48,60,72,90,108,132,156):
        print(hr,[(mo,[r['bpm'] if r['valid'] else r['reason'] for h,m,r in result if h==hr and m==mo]) for mo in (80,150)])
    for kind in ('pure_motion','overlap','noise','flat','contact','step','saturation'):
        results=[one(*t.make(60+i*4,120 if kind in ('pure_motion','overlap') else 0,kind=kind)) for i in range(12)]
        print(kind,'false accept',sum(r['valid'] for r in results),flush=True)
        assert not any(r['valid'] for r in results)
    # Corrected HR optical-only stage never sees acceleration. Source array is unmodified.
    assert sum(r['valid'] and abs(r['bpm']-hr)<=8 for hr,mo,r in result if mo>=80)>=30
    assert not any(r['valid'] and abs(r['bpm']-hr)>8 for hr,mo,r in result)
    print('R input invariance: all 168 original arrays and illustrative ratio unchanged',flush=True)
if __name__=='__main__':main()
