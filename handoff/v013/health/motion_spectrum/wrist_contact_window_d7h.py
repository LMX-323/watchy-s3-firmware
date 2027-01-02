"""Bounded, contiguous window recovery for drift only; no contact/saturation bypass."""
import numpy as np
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline
from wrist_modulated_motion_d7f import alternative

def stable_window(o,a,fs):
    o=np.asarray(o,float);a=np.asarray(a,float);n=len(o)
    if not (300<=n<=1024 and o.shape==(n,2) and a.shape==(n,3) and 47<=fs<=53):return None
    if not np.isfinite(o).all() or not np.isfinite(a).all() or np.any(o<12000) or np.any(o>240000) or np.any(abs(a)>4000):return None
    # Subwindow selection is independent of pulse rate and optical AC peaks.
    # Half-second optical DC medians; exclude both sides adjacent to a
    # detected contact discontinuity, never stitch windows across it.
    parts=np.array_split(np.arange(n),max(2,round(n/(fs*.5))))
    dc=np.array([np.median(o[i],axis=0) for i in parts])
    best=None
    for start in range(len(parts)):
      for end in range(start+1,len(parts)+1):
        lo=int(parts[start][0]);hi=int(parts[end-1][-1])+1
        if hi-lo<max(300,round(.5*n)):continue
        med=np.median(dc[start:end],axis=0)
        if np.any(np.ptp(dc[start:end],axis=0)/med>.045):continue
        if np.any(abs(np.diff(dc[start:end],axis=0))/med>.012):continue
        if start and np.any(abs(dc[start]-dc[start-1])/med>.015):continue
        if end<len(parts) and np.any(abs(dc[end]-dc[end-1])/med>.015):continue
        if best is None or hi-lo>best[1]-best[0]:best=(lo,hi)
    return best

def recover(f,o,a,fs,use_modulated=False):
    r=baseline(f)
    if f.get('data_valid') or f.get('reason')!='contact_shift':return r
    span=stable_window(o,a,fs)
    if span is None:return r
    lo,hi=span
    if hi-lo>=len(o):return r
    sub=prepare(o[lo:hi],a[lo:hi],fs)
    if use_modulated:sub=alternative(sub,a[lo:hi])
    v=baseline(sub)
    if v.get('candidate_bpm') is None:return r
    # Keep conservative independent evidence for a contact-shift recovery.
    if (v.get('support')!='higher' or v.get('paired',0)<5 or v.get('direct_matches',0)<5 or
        v.get('coverage',0)<.65 or v.get('autocorrelation',0)<.28):return r
    v.update(reason='stable_contiguous_recovery',support='weak',research_only=True,
             recovered_offset=lo,recovered_samples=hi-lo)
    return v

def analyze(o,a,fs=50.):
    return recover(prepare(o,a,fs),o,a,fs)
