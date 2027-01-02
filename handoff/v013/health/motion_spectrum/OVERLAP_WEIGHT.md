# D4 experimental fractional peak cluster weighting

Offline research only. D1/D2/D3 and device firmware are retained; raw input
and R/SpO2 calculation are unchanged. A count weight 1.2 is a morphological
additional-peak score 0.2, NOT a detected fifth of a physiological heartbeat,
calibrated probability, or an invented pulse timestamp.

On the corrected HR copy, find continuous positive lobes in jointly scaled
red/IR; require basic dual-channel support. Resolve separately observed lobes
as separate clusters. For a broad lobe, compare two nonlinear shared-time
models: (1) a skewed single beat with a plausible shoulder/rebound component,
(2) two overlapping pulses with longer minimum delay and nontrivial relative
amplitude. Channel amplitudes and constant baselines are independently fitted
but timing is shared. Use bounded least-squares, several initial centers and
width limits. Fractional second weight comes from relative and absolute
residual improvement, observed center separation, amplitude ratio, optical
channel agreement, and fitted residual. No new sample, beat or time stamp is
inserted. D4 only calculates approximate count per observed center span with
half endpoint weights; compare against independent D3 interval estimate.
Conflicting or unsupported estimates are diagnostic only, no forced fusion.

## Synthetic evidence

The isolated waveform test uses randomized noise and shapes differing from
the fit family: 12 ordinary single, 24 one beat with dicrotic-like shoulder,
72 overlapping double pulses (four relative separations, three widths, three
amplitude ratios and two repeats). All 36 one-beat cases weigh 1.00. Average
two-beat cluster weight is 1.513, versus plain count 1; mean absolute count
error goes from 1 to 0.487. Mean weights by separation 0.32s/0.42s/0.56s/0.70s
are 1.072/1.477/1.744/1.757; ambiguous close overlap is not guaranteed to be
recoverable. Nine separate pulse-train tests (vary width and separation,
randomized amplitudes, 50 Hz, bandpass) show average absolute rate error
28.34 BPM naive versus 16.15 BPM weighted. Some severely merged pulses remain
unresolved. Synthetic waveforms are not real PPG or medical validation.

Actual movement can produce a plausible wide shape unrelated to pulse; D4
cannot make this distinction reliably and must not be used as a clinical or
automatic unrestricted HR output. It is an exploratory count statistic.
No personal recordings, private output or identifiers in source control.
Run test_overlap_weight.py and test_overlap_sequence.py using SciPy/NumPy.
