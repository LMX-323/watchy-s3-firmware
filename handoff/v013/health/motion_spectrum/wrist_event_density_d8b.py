"""D8b event-density estimator, no accepted period chain.
Local-normalized event proposals, actual optical shapes, fractional shoulders.
"""
import numpy as np
from scipy import signal
from wrist_statistical_count_d8 import _local_envelope
from wrist_peak_correction import _mad

def event_features(f,local=True,soft_discovery=False):
    if not f.get('data_valid'):return dict(valid=False,reason=f.get('reason','invalid'))
    y=f['y'];fs=f['fs'];n=f['n'];env=_local_envelope(y,fs) if local else np.broadcast_to(np.maximum(_mad(y),.0015),y.shape)
    zz=y/env;z=signal.savgol_filter(np.mean(zz,axis=1),5,2)
    ticks,pr=signal.find_peaks(z,distance=round((.20 if soft_discovery else .245)*fs),prominence=.10 if soft_discovery else .30,height=.03 if soft_discovery else .15)
    h=round(.18*fs);evt=[];patch=[]
    for k,prom in zip(ticks,pr['prominences']):
        if k<h or k+h>=n:continue
        a=y[k-h:k+h+1];a0=a-a.mean(axis=0)
        cc=np.sum(a0[:,0]*a0[:,1])/max(np.sqrt(np.sum(a0[:,0]**2)*np.sum(a0[:,1]**2)),1e-12)
        side=np.maximum(a[:h+1].min(axis=0),a[h:].min(axis=0))
        # Each channel can have a small time displacement relative to the
        # shared peak. Accept a real measured maximum within +-60 ms.
        near=a[h-3:h+4];amp=np.maximum(0,near.max(axis=0)-side)
        if min(amp)<(.0006 if soft_discovery else .0012):continue
        nrm=amp/env[k]
        bal=float(np.sqrt(min(nrm)/max(max(nrm),1e-12)))
        if cc<-.10:continue
        vv=z[k-h:k+h+1];base=max(vv[:h+1].min(),vv[h:].min())
        width=np.sum(vv>=base+.5*max(vv[h]-base,1e-9))/fs
        pen=np.clip(width/.10,.2,1)
        optical=float((.35+.65*np.clip(cc,0,1))*(.45+.55*bal)*(.65+.35*pen))
        patch.append(a0/np.maximum(np.linalg.norm(a0,axis=0),1e-9))
        evt.append(dict(prominence=float(prom),peak=int(k),amplitude=float(np.sqrt(np.prod(amp))),optical=optical,corr=float(cc),balance=bal,width=float(width)))
    if len(evt)<4:return dict(valid=False,reason='few_observed_events')
    # Peak shape comparison over all event pairs; independent of event
    # spacing. Only recurring local shapes contribute more confidence.
    P=np.array(patch);sim=np.clip(np.einsum('itc,jtc->ij',P,P)/2,0,1);np.fill_diagonal(sim,0)
    rep=np.mean(np.sort(sim,axis=1)[:,-min(3,len(evt)-1):],axis=1)
    for i,e in enumerate(evt):e['repeat']=float(rep[i])
    # Shallow short-separated shoulders count fractionally. Retain both
    # observed timestamps; no inferred/missing timestamp is created.
    for i,v in enumerate(evt):
        shoulder=1.
        if i>0:
            a=evt[i-1]['peak'];b=v['peak'];dt=(b-a)/fs
            if dt<.40:
                valley=float(z[a:b+1].min())
                trough=(min(z[a],z[b])-valley)/max(.15,min(abs(z[a]),abs(z[b])))
                # Wider time separation and deeper valley make genuine
                # distinct pulses more plausible.
                evidence=np.clip((dt-.245)/.155,0,1)*.4+.6*np.clip(trough/.9,0,1)
                if z[b]<z[a]:shoulder=.20+.80*evidence
        v['shoulder']=float(shoulder)
    return dict(valid=True,f=f,env=env,events=evt,soft_discovery=soft_discovery)

def evaluate_events(g,motion_strength=1.3,cred_strength=.5,threshold=.50,activity_floor=.30,median_blend=.20,shape_repeat=.4,spectral_weight=.12,lobe_mix=.0,lobes=None,weak_weight=.65):
    r=dict(candidate_bpm=None,statistical_bpm=None,support='none',research_only=True,reason='window')
    if not g.get('valid'):r['reason']=g.get('reason','invalid');return r
    f=g['f'];ev=g['events'];fs=f['fs'];n=f['n'];env=g['env']
    act=np.sqrt(np.prod(env,axis=1));ref=max(.002,float(np.quantile(act,.65)))
    q=np.clip((.35+.65*f['morph'])*np.exp(-motion_strength*f['mo']**2)*np.clip(np.sqrt(act/ref),activity_floor,1.),.08,1.)
    margin=round(.20*fs);q[:margin]=0;q[n-margin:]=0
    eff=float(q.sum()/fs)
    tk=np.array([e['peak'] for e in ev]);opt=np.array([e['optical'] for e in ev]);rep=np.array([e['repeat'] for e in ev]);amp=np.array([e['amplitude'] for e in ev]);should=np.array([e['shoulder'] for e in ev]);corr=np.array([e['corr'] for e in ev]);bal=np.array([e['balance'] for e in ev])
    quality_event=opt*(1-shape_repeat+shape_repeat*rep)
    cred=np.clip((quality_event/max(.35,float(np.quantile(quality_event,.75))*.85))**cred_strength,.15,1.)
    ampref=max(.0015,float(np.median(amp)));spike=1/np.sqrt(1+(np.maximum(0,amp/ampref-3.)/4.)**2)
    h=round(.10*fs);qt=np.array([np.mean(q[max(0,k-h):min(n,k+h+1)]) for k in tk])
    w=cred*spike*should
    if g.get('soft_discovery'):
        prom=np.array([e['prominence'] for e in ev]); soft=np.clip((prom/.33)**weak_weight,.12,1.)
        w*=soft
    cts=w*qt
    total=float(cts.sum());glob=60*total/max(eff,1e-9)
    rr=[]
    for ix in np.array_split(np.arange(margin,n-margin),3):
        ss=q[ix].sum()/fs
        if ss>=1:rr.append(float(60*cts[(tk>=ix[0])&(tk<=ix[-1])].sum()/ss))
    med=float(np.median(rr)) if len(rr)>=2 else glob
    rate=(1-median_blend)*glob+median_blend*np.clip(med,.75*glob,1.25*glob)
    # Lobe density is complementary shape evidence, never a period chain.
    if lobes and lobes.get('statistical_bpm') is not None:
        lobe_rate=lobes['statistical_bpm'];rate=(1-lobe_mix)*rate+lobe_mix*lobe_rate
    bp=f['bpms'];k=int(np.argmin(abs(bp-rate)));near=abs(bp-rate)<=max(5,rate*.11)
    if np.any(near):
        s=f['spec']+.20*np.maximum(f['ac'],0);j=int(np.argmax(np.where(near,s,-1)));b=spectral_weight*np.clip(s[j],0,1);rate=(1-b)*rate+b*bp[j]
    optc=float(np.clip(np.mean(np.clip(corr,0,1)*bal),0,1));motion_res=float(np.average(f['mo'],weights=np.maximum(q,1e-6)))
    stability=float(np.clip(1-np.median(abs(np.array(rr)-med))/max(med,1),0,1)) if len(rr)>=2 else .3
    spec=float(f['spec'][k]);ac=max(0,float(f['ac'][k]))
    # Local waveform recurrence does not penalize irregular spacing.
    qual=float(.35*opt.mean()+.16*optc+.17*rep.mean()+.12*(1-motion_res)+.10*stability+.10*min(1,spec+ac))
    r.update(statistical_bpm=float(rate),global_count_bpm=float(glob),weighted_count=total,effective_s=eff,observed_events=len(ev),quality=qual,
       event_ticks=tk.tolist(),event_weights=w.tolist(),exposure_weights=qt.tolist(),local_count_bpm=rr,
       optical_concordance=optc,residual_motion=motion_res,stability=stability,spectrum=spec,autocorrelation=ac)
    if eff<3.5 or total<2.5 or optc<.22 or min(_mad(f['y']))<.0012:r['reason']='insufficient_optical_evidence';return r
    if not 35<=rate<=185:r['reason']='outside_count_range';return r
    if qual<threshold:r['reason']='low_count_confidence';return r
    high=(qual>=max(.66,threshold+.15) and eff>=5 and optc>=.60 and spec>=.12 and ac>=.22 and stability>=.65)
    r.update(candidate_bpm=int(5*round(rate/5)),support='higher' if high else 'weak',reason='event_density')
    return r
LOCKED=dict(motion_strength=1.3,cred_strength=.5,threshold=.50,activity_floor=.30,median_blend=.20,shape_repeat=.4,spectral_weight=.12,lobe_mix=.0)
