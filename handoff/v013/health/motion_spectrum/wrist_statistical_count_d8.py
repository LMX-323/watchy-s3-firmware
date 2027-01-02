"""D8 count-first wrist PPG research estimator.
No period-chain acceptance criterion. Raw optical data, R and SpO2 untouched.
Weights are heuristic event evidence, not calibrated physiological probabilities.
"""
import numpy as np
from scipy import signal,ndimage
from wrist_integrated_d5 import prepare
from wrist_overlap_weight import fit_cluster
from wrist_peak_correction import _mad

def _local_envelope(y,fs):
    win=max(15,int(round(2.3*fs))|1)
    # Median absolute band-passed amplitude is less affected by isolated spikes.
    v=ndimage.median_filter(np.abs(y),size=(win,1),mode='nearest')
    return np.maximum(v,.0015)

def _regions(y,fs,local):
    env=_local_envelope(y,fs) if local else np.broadcast_to(np.maximum(_mad(y),.0015),y.shape)
    z=y/env
    v=signal.savgol_filter(np.mean(z,axis=1),5,2)
    # Count connected positive optical lobes, not every shoulder.
    mask=v>.16
    starts=np.flatnonzero(np.diff(np.r_[False,mask,False].astype(int))==1)
    ends=np.flatnonzero(np.diff(np.r_[False,mask,False].astype(int))==-1)
    out=[];n=len(y)
    for lo,hi in zip(starts,ends):
        if lo<round(.18*fs) or hi>n-round(.18*fs) or hi-lo<round(.10*fs):continue
        k=lo+int(np.argmax(v[lo:hi]))
        if v[k]<.40:continue
        l=max(0,lo-round(.08*fs));u=min(n,hi+round(.08*fs))
        yy=y[l:u];corr=float(np.corrcoef(yy.T)[0,1])
        if not np.isfinite(corr):continue
        # A low-amplitude pulse is retained if apparent in both channels.
        amps=np.maximum(0,np.max(y[lo:hi],axis=0))
        if min(amps)<.0012:continue
        norm=amps/np.maximum(env[k],.0015)
        bal=float(np.sqrt(min(norm)/max(max(norm),1e-9)))
        width=(hi-lo)/fs
        # Sub-peak morphology fitting uses the actual, un-normalized optical
        # residual waveform; scaling for event proposal does not change shape.
        overlap=fit_cluster(np.arange(u-l)/fs,y[l:u]) if hi-lo>=round(.32*fs) else dict(extra=0.,weight=1.)
        out.append(dict(start=int(lo),end=int(hi),peak=int(k),corr=corr,balance=bal,width=width,
                        norm_amp=float(np.sqrt(np.prod(norm))),amplitude=float(np.sqrt(np.prod(amps))),
                        extra=float(overlap['extra']),qshape=float(np.clip((corr+.1)/1.1,0,1)*bal)))
    return out,env

def prepare_count(o,a,fs=50.,local=True):
    f=prepare(o,a,fs)
    if not f.get('data_valid'):return dict(valid=False,reason=f.get('reason','invalid'))
    y=f['y'];regs,env=_regions(y,fs,local)
    return dict(valid=True,f=f,regions=regs,env=env)

def features(f,local=True):
    if not f.get('data_valid'):return dict(valid=False,reason=f.get('reason','invalid'))
    regs,env=_regions(f['y'],f['fs'],local)
    return dict(valid=True,f=f,regions=regs,env=env)

def evaluate_count(g,motion_strength=1.3,cred_strength=.65,overlap_gamma=.65,threshold=.45,activity_floor=.30,median_blend=.20,spectral_weight=.12):
    r=dict(candidate_bpm=None,statistical_bpm=None,support='none',research_only=True,reason='window')
    if not g.get('valid'):r['reason']=g.get('reason','invalid');return r
    f=g['f'];regs=g['regions'];y=f['y'];fs=f['fs'];n=f['n'];env=g['env']
    if len(regs)<4:r['reason']='few_observed_lobes';return r
    # Exposure weights: same time weights appear in numerator and denominator.
    # The rate isn't inflated by dividing by only the time around accepted peaks.
    activity=np.sqrt(np.prod(env,axis=1));ref=max(.002,float(np.quantile(activity,.65)))
    local_activity=np.clip(np.sqrt(activity/ref),activity_floor,1.)
    q=np.clip((.35+.65*f['morph'])*np.exp(-motion_strength*f['mo']**2)*local_activity,.08,1.)
    margin=round(.20*fs);q[:margin]=0.;q[n-margin:]=0.
    eff=float(q.sum()/fs)
    ticks=np.array([v['peak'] for v in regs]);ampl=np.array([v['amplitude'] for v in regs]);corr=np.array([v['corr'] for v in regs]);bal=np.array([v['balance'] for v in regs]);width=np.array([v['width'] for v in regs]);extra=np.array([v['extra'] for v in regs])
    optical=np.clip((.35+.65*np.clip(corr,0,1))*(.45+.55*bal)*(.65+.35*np.clip(width/.13,0,1)),.05,1)
    # Relative confidence retains consistent weak peaks; absolute quality
    # still enters the output support score. Large isolated excursions are
    # discounted, not normalized into equal evidence.
    cred=np.clip((optical/max(.45,float(np.quantile(optical,.75))))**cred_strength,.12,1.)
    ampref=max(.0015,float(np.median(ampl)));spike=1./np.sqrt(1.+(np.maximum(0,ampl/ampref-3.)/4.)**2)
    # The fractional extra counts overlap shape evidence; it is not a
    # manufactured additional timestamp. A suspect lobe is weighted as a whole.
    countw=cred*spike*(1.+np.power(np.clip(extra,0,1),overlap_gamma))
    qw=np.array([np.mean(q[v['start']:v['end']]) for v in regs])
    counts=countw*qw;total=float(counts.sum());global_rate=60*total/max(eff,1e-9)
    # Three disjoint exposure blocks, aggregate by quality and use a bounded
    # median correction for localized bursts. No requirement of equal periods.
    local_rates=[];local_times=[]
    for ix in np.array_split(np.arange(margin,n-margin),3):
        seconds=float(q[ix].sum()/fs)
        if seconds<1.:continue
        sel=(ticks>=ix[0])&(ticks<=ix[-1])
        local_rates.append(float(60*counts[sel].sum()/seconds));local_times.append(seconds)
    med=float(np.median(local_rates)) if len(local_rates)>=2 else global_rate
    rate=(1-median_blend)*global_rate+median_blend*np.clip(med,.75*global_rate,1.25*global_rate)
    # Frequency may slightly correct count density, never introduce a
    # half/double-rate hypothesis or require a coherent period chain.
    bp=f['bpms']; near=abs(bp-rate)<=max(5,rate*.11)
    k=int(np.argmin(abs(bp-rate)))
    if np.any(near):
        s=f['spec']+.20*np.maximum(f['ac'],0);j=int(np.argmax(np.where(near,s,-1)))
        gain=min(1,float(max(0,s[j])))*spectral_weight
        rate=(1-gain)*rate+gain*float(bp[j])
    concord=float(np.clip(np.mean(np.clip(corr,0,1)*bal),0,1))
    motion_res=float(np.average(f['mo'],weights=np.maximum(q,1e-6)))
    stability=float(np.clip(1-np.median(abs(np.array(local_rates)-med))/max(med,1),0,1)) if len(local_rates)>=2 else .3
    spec=float(f['spec'][k]);ac=max(0,float(f['ac'][k]))
    # More support for real dual-channel shape evidence; periodicity is
    # merely a modest positive bonus (no negative veto).
    quality=float(.48*np.mean(optical)+.17*concord+.13*(1-motion_res)+.12*stability+.10*min(1,spec+ac))
    r.update(statistical_bpm=float(rate),global_count_bpm=float(global_rate),local_count_bpm=local_rates,
             effective_s=eff,weighted_count=total,observed_lobes=len(regs),quality=quality,
             lobe_ticks=ticks.tolist(),lobe_weights=countw.tolist(),exposure_weights=qw.tolist(),
             optical_concordance=concord,residual_motion=motion_res,stability=stability,spectrum=spec,autocorrelation=ac)
    if eff<3.5 or total<2.5 or concord<.22 or min(_mad(y))<.0012:
        r['reason']='insufficient_optical_evidence';return r
    if not 35<=rate<=185:r['reason']='outside_count_range';return r
    if quality<threshold:r['reason']='low_count_confidence';return r
    high=(quality>=max(.66,threshold+.15) and eff>=5 and concord>=.60 and spec>=.12 and ac>=.22 and stability>=.65)
    r.update(candidate_bpm=int(5*round(rate/5)),support='higher' if high else 'weak',
             reason='statistical_count')
    return r

# Settings subject to synthetic development only, freeze before holdout.
LOCKED=dict(motion_strength=1.3,cred_strength=.65,overlap_gamma=.65,threshold=.45,activity_floor=.30,median_blend=.20,spectral_weight=.12)
def analyze(o,a,fs=50.):
    return evaluate_count(prepare_count(o,a,fs),**LOCKED)
