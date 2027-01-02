"""Sequence-level overlap estimates; paired pulses, random amplitude and noise."""
from wrist_overlap_weight import weighted_count
from wrist_peak_correction import _band
from test_overlap_weight import pulse
import numpy as np
rng=np.random.default_rng(353153)
def run():
    fs=50.;t=np.arange(650)/fs
    for width in (.12,.18,.23):
        for sep in (.32,.42,.56):
            centers=np.array([v for i in range(7) for v in (.65+i*1.7,.65+i*1.7+sep)])
            z=np.zeros(len(t))
            for i,c in enumerate(centers):z+=rng.uniform(.8,1.2)*pulse(t,c,width,1.23,2.05)
            y=np.c_[z*.036,z*.047]+rng.normal(0,.0005,(len(t),2))
            y=_band(y,fs)
            r=weighted_count(y,fs)
            truth=60*(len(centers)-1)/(centers[-1]-centers[0])
            print(width,sep,'truth',round(truth,1),'plain',None if r['raw_rate'] is None else round(r['raw_rate'],1),'weighted',None if r['weighted_rate'] is None else round(r['weighted_rate'],1),'extra',round(r.get('fractional_bonus',0),2),flush=True)
if __name__=='__main__':run()
