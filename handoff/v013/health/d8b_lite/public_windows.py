"""Deterministic public MW-PPG-HR benchmark windows (not Watchy recordings).

Source: Ray et al., Figshare record 30017974 version 2,
https://doi.org/10.6084/m9.figshare.30017974.v2
Companion paper: https://doi.org/10.1088/1361-6579/ae56ae

Obtain MAT files S0–S4; MD5 manifests below correspond to v2. Never unpickle.
The authors' collate_datasets.py uses 8-s reference HR windows with 2-s
stride. At PPG/ACC Fs=100, a 14-s window aligned on that grid contains
four entirely-contained HR labels; the benchmark reference is their median.
The 14-s signal is pairwise averaged (100 -> 50 Hz), simulating a simple
two-sample boxcar output rather than ideal antialias filtering. No motion
or waveform-based window selection, no cherry-picking of signal quality.

Optical counts are multiplied by exactly 0.5 to bridge the research device
range (~524k observed) and MAX30102 ADC ceiling (~262k); this preserves
AC/DC and leaves clipped/invalid values for original guards to reject.
This is NOT an optical calibration or a MAX30102 ground-truth dataset.
Accelerometer native counts' physical units could not be established from
the file/author repository. acc_scale defaults to 5.0 (an approximate
mg/count sensitivity since median native magnitude at quiet rest is ~200);
it must be stated, not represented as sensor calibration. Run acc_scale=1
as a sensitivity comparison if required. No per-subject or per-window
scaling is learned, even from development subjects. Only technical signals,
public pseudonyms, activity labels and ECG-derived HR are used.
"""
from pathlib import Path
import hashlib
import numpy as np
from scipy.io import loadmat

SUBJECTS = {
    'development': ('S0', 'S1'),
    'holdout': ('S2', 'S3', 'S4'),
}
FILES = {
    'S0': '677ae935e82df7bbd21e411bc6f0ced7',
    'S1': '0877e8927601eeb420edd13f25765499',
    'S2': '330a947ceb753eaeb29708cc7ee6be4d',
    'S3': '03b0359e70a0ec19c8428e14d2f1f7a3',
    'S4': '96d3ff681cf6e73c420728e3111217bb',
}
PHASES = ('Rest', 'Active_Rest', 'Cycling', 'Running')


def iter_windows(data_dir, split='development', per_phase=3, acc_scale=5.0):
    """Yield dict(opt[N,2], acc[N,3], fs=50, ref_bpm, subject, phase, start_s).

    Up to per_phase nonoverlapping windows in each phase per subject.
    Samples evenly across time; drops unknown/nonfinite reference only
    before any algorithm call. Signal fails are counted by caller, not
    filtered here. Training and holdout subjects are nonoverlapping.
    """
    if split not in SUBJECTS or type(per_phase) is not int or per_phase < 1:
        raise ValueError('invalid split/per_phase')
    if not np.isfinite(acc_scale) or acc_scale <= 0:
        raise ValueError('acc_scale must be positive and finite')
    for subject in SUBJECTS[split]:
        path = Path(data_dir) / (subject + '.mat')
        with path.open('rb') as f:
            digest = hashlib.md5(f.read()).hexdigest()
        if digest != FILES[subject]:
            raise ValueError(f'v2 MD5 mismatch: {subject}')
        record = loadmat(path, simplify_cells=True, variable_names=['pickle_data'])['pickle_data']
        w = record['signal']['wrist']
        if (float(w['PPG_Fs']), float(w['ACC_Fs']), float(record['Heart_Rate_Fs'])) != (100., 100., .5):
            raise ValueError(f'unexpected sample rate: {subject}')
        phase = np.char.strip(np.asarray(record['Phase'], dtype=str))
        hr = np.asarray(record['Heart_Rate'], dtype=float)
        red, ir = (np.asarray(w[k], dtype=float) for k in ('PPG_R_CH1', 'PPG_IR_CH1'))
        xyz = [np.asarray(w[f'ACC_{k}'], dtype=float) for k in 'XYZ']
        n = min(len(red), len(ir), *(len(v) for v in xyz))
        if len(hr) != len(phase) or n < 1400:
            raise ValueError(f'inconsistent source shapes: {subject}')
        for name in PHASES:
            starts = []
            # A candidate must include four same-phase reference windows.
            # Consecutive candidates in the pool are 14+ seconds apart.
            for i in range(len(hr)-3):
                j = i * 200
                if (j+1400 > n or np.any(phase[i:i+4] != name)
                        or not np.all(np.isfinite(hr[i:i+4]) & (hr[i:i+4] > 0))):
                    continue
                if starts and i < starts[-1]+7:
                    continue
                starts.append(i)
            if not starts:
                continue
            count = min(len(starts),per_phase)
            # For one window pick temporal middle, otherwise span phase.
            indices = [len(starts)//2] if count == 1 else np.rint(np.linspace(0,len(starts)-1,count)).astype(int)
            for z in indices:
                i = starts[int(z)]
                j = i*200
                optical = np.column_stack((red[j:j+1400], ir[j:j+1400])).reshape(700,2,2).mean(axis=1)*.5
                accel = np.column_stack(tuple(v[j:j+1400] for v in xyz)).reshape(700,2,3).mean(axis=1)*acc_scale
                yield dict(opt=optical, acc=accel, fs=50., ref_bpm=float(np.median(hr[i:i+4])),
                           subject=subject, phase=name, start_s=i*2)


if __name__ == '__main__':
    import argparse
    from collections import Counter
    parser = argparse.ArgumentParser()
    parser.add_argument('data_dir', type=Path)
    parser.add_argument('--per-phase', type=int, default=3)
    parser.add_argument('--acc-scale', type=float, default=5.)
    args = parser.parse_args()
    for split in SUBJECTS:
        windows = list(iter_windows(args.data_dir,split,args.per_phase,args.acc_scale))
        print(split, len(windows), Counter(w['phase'] for w in windows),
              'acc_scale', args.acc_scale, 'subjects', len(set(w['subject'] for w in windows)))
        assert all(w['opt'].shape==(700,2) and w['acc'].shape==(700,3) for w in windows)
