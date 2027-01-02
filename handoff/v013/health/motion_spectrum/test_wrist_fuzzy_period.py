"""Seeded offline evaluation. A candidate is not a clinical measurement."""
import numpy as np
import wrist_fuzzy_period as d
import test_wrist_peak_correction as t
def check(opt,acc,fs):
    raw=opt.tobytes()
    r=d.analyze(opt,acc,fs)
    assert opt.tobytes()==raw
    return r
def main():
    cases=[(hr,mo,t.make(hr,mo,noise=.0015,pulse=.024)) for hr in (48,60,72,90,108,132,156) for mo in (0,20,80,150) for q in range(3)]
    result=[(hr,mo,check(*x)) for hr,mo,x in cases]
    for mo in (0,20,80,150):
        rows=[(h,r) for h,m,r in result if m==mo]
        print(mo,'correct',sum(r['candidate_bpm'] is not None and abs(r['candidate_bpm']-h)<=8 for h,r in rows),'wrong',sum(r['candidate_bpm'] is not None and abs(r['candidate_bpm']-h)>8 for h,r in rows),'none',sum(r['candidate_bpm'] is None for h,r in rows),'higher',sum(r.get('support')=='higher' for h,r in rows),flush=True)
    for kind in ('pure_motion','overlap','noise','flat','contact','step','saturation'):
        rs=[check(*t.make(60+i*4,120 if kind in ('pure_motion','overlap') else 0,kind=kind)) for i in range(12)]
        print(kind,'candidates',sum(r['candidate_bpm'] is not None for r in rs),'higher',sum(r.get('support')=='higher' for r in rs),flush=True)
        if kind in ('flat','contact','step','saturation'):assert all(r['candidate_bpm'] is None for r in rs)
    # Irregular amplitude and missing/extra peaks: true rate unchanged, not
    # synthesized by the estimator. Independent random seed.
    rng=np.random.default_rng(6903); fs=50;n=650;tt=np.arange(n)/fs
    for hr in (48,72,108):
        truth=2*np.pi*hr/60*tt
        for kind in ('missing','extras'):
            w=.024*np.sin(truth)
            if kind=='missing':w*=1-.92*np.exp(-((tt-4.5)/.4)**2)-.88*np.exp(-((tt-9)/.4)**2)
            else:
                for at in (2.3,6.5,10.1):w+=.045*np.exp(-((tt-at)/.09)**2)
            y=np.c_[w,1.2*w]+rng.normal(0,.0015,(n,2))
            r=d.fit_period(y,fs)
            print(kind,hr,r['candidate_bpm'],r['reason'],r.get('direct_matches'),r.get('selected_multiple'),flush=True)
            assert r['candidate_bpm'] is not None and abs(r['candidate_bpm']-hr)<=8
if __name__=='__main__':main()
