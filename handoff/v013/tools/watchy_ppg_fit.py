#!/usr/bin/env python3
"""Offline engineering comparisons of private Watchy PPG traces. No device/network access."""
import argparse
from dataclasses import dataclass
import itertools
import json
import math
from pathlib import Path
import statistics
import subprocess
import tempfile
from zipfile import ZipFile

from watchy_ppg_capture import (validate, validate_motion, CaptureError, LABELS, MOTION_VALID, STEADY, CONTACT, COMPLETE, FLUSH, WARMING, ADMITTED, QUIET)

SAMPLES=500
HZ=50 # device register-derived nominal rate; no precise per-pair timestamp implied
ELIGIBLE=MOTION_VALID|STEADY|CONTACT|COMPLETE
NEGATIVE={"no_contact","motion","cancel"}


def read_capture(path):
    if path.stat().st_size>650000:
        raise CaptureError("capture file exceeds bounded size")
    obj=json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(obj,dict) or set(obj) not in ({"metadata","rows"},{"metadata","rows","motion"}):
        raise CaptureError("unsupported capture file")
    validate(obj["metadata"],obj["rows"])
    motion=obj.get("motion")
    if "motion" in obj:
        validate_motion(motion,obj["metadata"]["elapsed_ms"])
    return obj["metadata"],obj["rows"],motion


def timed(window):
    return len(window)==SAMPLES and 9400<=window[-1]["poll_ms"]-window[0]["poll_ms"]<=10600


def first_window(meta,rows):
    """Counterfactual first complete contact/motion/timing-valid 500-pair window.
    PR10 would stop at the first full window, even on quality failure.
    """
    if meta["truncated"]:
        return None,"truncated capture"
    group=[]
    for row in rows:
        f=row["flags"]
        ok=(f&ELIGIBLE)==ELIGIBLE and not f&(FLUSH|WARMING)
        if group and (row["segment"]!=group[-1]["segment"] or row["adc"]!=group[-1]["adc"] or row["poll_ms"]-group[-1]["poll_ms"]>120):
            group=[]
        if not ok:
            group=[];continue
        group.append(row)
        if len(group)==SAMPLES:
            return (group,"first full window") if timed(group) else (None,"first 500-pair gross timing failure")
    return None,"capture ends before 500 eligible contiguous pairs"


def actual_window(meta,rows):
    if meta["truncated"]:
        return None,"truncated capture"
    group=[]
    for row in rows:
        if row["flags"]&ADMITTED:
            if row["position"]==1:
                group=[]
            if row["position"]!=len(group)+1 or (group and
                (row["index"]!=group[-1]["index"]+1 or row["segment"]!=group[-1]["segment"] or
                 row["adc"]!=group[-1]["adc"] or row["poll_ms"]-group[-1]["poll_ms"]>120)):
                return None,"admitted sequence inconsistent/noncontiguous"
            group.append(row)
            if len(group)==SAMPLES:
                return (group,"actual terminal full window") if timed(group) else (None,"actual 500-pair gross timing failure")
    return None,"no complete admitted window"


def build_replay(directory,cxx):
    here=Path(__file__).resolve().parent
    archive=here.parent.parent/"Watchy-S3-v011-full.zip"
    # Extract one public header into a temporary directory, not a full checkout.
    with ZipFile(archive) as z:
        header=z.read("watchy-firmware/extensions/health/health.hpp")
    (directory/"health.hpp").write_bytes(header)
    executable=directory/"ppg-replay"
    subprocess.run([cxx,"-std=c++17","-O2","-Wall","-Wextra","-Werror","-I",str(directory),"-I",str(here.parent/"Zhiyu"),str(here/"ppg_capture_replay.cpp"),"-o",str(executable)],check=True)
    return executable


def exact(executable,window,manual=False,quiet=False):
    if window is None:
        return None
    data=f"{int(manual)} {int(quiet)}\n"+"\n".join(f'{r["red"]} {r["ir"]}' for r in window)+"\n"
    result=subprocess.run([str(executable)],input=data,text=True,capture_output=True,check=True,timeout=5)
    return json.loads(result.stdout)


def ordinary_fit(x,weights):
    center=(len(x)-1)/2
    sw=sum(weights);tx=sum(w*(i-center) for i,w in enumerate(weights));ys=sum(w*y for w,y in zip(weights,x))
    tt=sum(w*(i-center)**2 for i,w in enumerate(weights));ty=sum(w*(i-center)*x[i] for i,w in enumerate(weights))
    denom=sw*tt-tx*tx
    slope=(sw*ty-tx*ys)/denom if denom else 0.
    intercept=(ys-slope*tx)/sw
    return intercept,slope


def robust_linear(x):
    """Huber fit, bounded iterations, not deployed to the watch."""
    weights=[1.]*len(x)
    center=(len(x)-1)/2
    for _ in range(4):
        dc,slope=ordinary_fit(x,weights)
        residue=[v-dc-slope*(i-center) for i,v in enumerate(x)]
        mid=statistics.median(residue)
        mad=statistics.median(abs(z-mid) for z in residue)
        scale=max(1.,mad*1.4826);limit=1.345*scale
        weights=[min(1.,limit/max(abs(z-mid),1e-12)) for z in residue]
    # Same bounded linear detrend model, robust estimation only; diagnostic.
    smoothed=[sum(residue[max(0,i-2):min(len(x),i+3)])/len(residue[max(0,i-2):min(len(x),i+3)]) for i in range(len(x))]
    rms=math.sqrt(sum(z*z for z in smoothed)/len(x))
    ordinary_dc,ordinary_slope=ordinary_fit(x,[1.]*len(x))
    drift=max(abs(slope)*len(x)/max(dc,1.),abs(ordinary_slope)*len(x)/max(ordinary_dc,1.))
    return smoothed,drift,rms/max(dc,1.),rms


def corr(x,y):
    dot=sum(a*b for a,b in zip(x,y));xx=sum(a*a for a in x);yy=sum(b*b for b in y)
    return dot/math.sqrt(xx*yy) if xx and yy else -1.


def peak_period(x):
    score={lag:corr(x[lag:],x[:-lag]) for lag in range(14,88)}
    peaks=[(lag,score[lag]) for lag in range(15,87) if score[lag]>=score[lag-1] and score[lag]>score[lag+1] and len(x)>=2*lag+20]
    if not peaks:
        return None
    best=max(s for _,s in peaks)
    if best<.66:
        return None
    lag,strength=next((l,s) for l,s in peaks if s>=.66 and s>=.85*best)
    return 3000/lag,strength,lag


@dataclass
class Signal:
    residuals: list
    drift: float
    pi: float
    rms: float
    period: object


def signal(x):
    residue,drift,pi,rms=robust_linear(x)
    return Signal(residue,drift,pi,rms,peak_period(residue))


def fit_features(window):
    if window is None:
        return None
    red=[r["red"] for r in window];ir=[r["ir"] for r in window]
    groups=[]
    for x in (red,ir):
        groups.append([signal(x),signal(x[:250]),signal(x[250:])])
    jump=max(max(abs(b-a)/max(min(a,b),1) for a,b in zip(x,x[1:])) for x in (red,ir))
    return groups,jump


def candidate(features,drift,pi,strength):
    """One dual-channel offline policy; never calculates R or SpO2."""
    if features is None:
        return None
    groups,jump=features
    if jump>.08: # abrupt sample jump, not a detrend permission
        return None
    allsignals=groups[0]+groups[1]
    if any(v.drift>drift or not pi<=v.pi<=.10 or v.rms<20 or v.period is None or v.period[1]<strength for v in allsignals):
        return None
    # Both full and half estimates must agree with IR full; retain strict
    # cross-channel disagreement rejection; no single-channel extrapolation.
    bpm=groups[1][0].period[0]
    rates=[v.period[0] for v in allsignals]
    if any(abs(v-bpm)>8 for v in rates) or any(corr(a.residuals,b.residuals)<.60 for a,b in zip(*groups)):
        return None
    lag=groups[1][0].period[2]
    return {"bpm":round(bpm,1),"half_channel_span_bpm":[round(min(rates),1),round(max(rates),1)],
            "nominal_lag_rounding_span_bpm":[round(3000/(lag+.5),1),round(3000/(lag-.5),1)]}


POLICIES=tuple(itertools.product((.04,.06,.08,.10),(.0005,.001,.0015),(.66,.80,.90)))


def analyze(paths,reference,executable):
    trials=[];summaries=[]
    for path in paths:
        meta,rows,motion=read_capture(path)
        first,first_reason=first_window(meta,rows); actual,actual_reason=actual_window(meta,rows)
        # Exact estimators receive only genuinely contiguous 500-pair windows.
        # Counterfactual motion-anchor quiet history is not complete; report
        # strict route only. Actual manual replay can use the final observed quiet bit.
        baseline=exact(executable,first)
        actual_strict=exact(executable,actual)
        actual_manual=exact(executable,actual,True,bool(meta["quiet"])) if actual is not None else None
        outcome=meta["bpm"],meta["ratio_milli"]
        actual_agrees=(actual_manual["pr14"]["bpm"],actual_manual["pr14"]["ratio_milli"])==outcome if actual_manual is not None and meta["failure"] in (0,6) else None
        local_ref=reference.get(path.name)
        feature=fit_features(first)
        trials.append((LABELS[meta["label"]],local_ref,feature))
        # No interpolation or motion-based estimation here. Preserve separately
        # observed clocks and expose coverage/truncation for a future fit.
        motion_summary=None
        if motion is not None:
            motion_summary=dict(motion["metadata"])
            motion_summary["first_window_observed_overlap"]=sum(first[0]["poll_ms"]<=r["sample_ms"]<=first[-1]["poll_ms"] for r in motion["rows"]) if first else None
        summaries.append({"file":path.name,"label":LABELS[meta["label"]],"firmware_failure":meta["failure"],"motion_observations":motion_summary,
                          "baseline_window":first_reason,"baseline_vs_pr14_strict_on_first":baseline,
                          "actual_window":actual_reason,"actual_strict":actual_strict,"actual_manual":actual_manual,
                          "exact_replay_agrees_with_terminal":actual_agrees,
                          "reference_bpm":local_ref,"offline_candidate_example":candidate(feature,.08,.001,.80)})
    sweep=[]
    for policy in POLICIES:
        pos=neg=accepted=neg_accepted=referenced=0;errors=[]
        for label,ref,features in trials:
            got=candidate(features,*policy)
            if label in NEGATIVE:
                neg+=1;neg_accepted+=got is not None
            else:
                pos+=1;accepted+=got is not None
                if ref is not None:
                    referenced+=1
                    if got is not None:
                        errors.append(abs(got["bpm"]-ref))
        sweep.append({"drift_bound":policy[0],"pi_floor":policy[1],"min_periodicity":policy[2],
                      "positive_trials":pos,"positive_accepted":accepted,"negative_trials":neg,"negative_accepted":neg_accepted,
                      "reference_trials":referenced,"reference_accepted":len(errors),
                      "reference_mae_bpm":round(sum(errors)/len(errors),2) if errors else None})
    return {"trials":summaries,"fixed_grid":sweep,
            "note":"Local engineering comparison only. Candidate HR uses nominal 50Hz and bounded robust detrend; span is disagreement/quantization, not confidence interval. Negative acceptance measured only on provided controls. No chosen production threshold, no oxygen percentage, no clinical accuracy. Independent held-out trials needed."}


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("captures",nargs="+",type=Path)
    p.add_argument("--reference",type=Path,help="optional private JSON mapping each unique capture basename to concurrently measured independent HR")
    p.add_argument("--cxx",default="c++",help="local C++17 compiler; no downloads")
    a=p.parse_args(argv)
    if len({x.name for x in a.captures})!=len(a.captures):
        p.error("give each capture a unique basename")
    ref=json.loads(a.reference.read_text()) if a.reference else {}
    if not isinstance(ref,dict) or any(k not in {x.name for x in a.captures} or type(v) not in (int,float) or not 35<=v<=200 for k,v in ref.items()):
        p.error("reference must map listed local filenames to independent bpm in estimator range")
    with tempfile.TemporaryDirectory(prefix="watchy-replay-") as d:
        exe=build_replay(Path(d),a.cxx)
        print(json.dumps(analyze(a.captures,ref,exe),indent=2))
    return 0


if __name__=="__main__":
    raise SystemExit(main())
