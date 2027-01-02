# D3 exploratory fuzzy dominant interval

D3 is an offline research algorithm, not an installed firmware feature or
validated HR measurement. D1 and D2 are retained. Raw R/SpO2 input and the
existing oxygen algorithm remain unchanged.

D2 motion correction operates on the separate HR waveform. D3 detects actual
red/IR local maxima and weights temporally coincident, similar-shaped peaks
more strongly than unmatched single-channel candidates. For each period from
36–180/min, a weighted dynamic-programming path fits observed peak spacing.
Edges spanning two or three proposed cycles are weaker than direct intervals;
skipped high-weight peaks penalize an artificially slow half-rate. No optical
samples or missing beats are invented. Soft optical spectral and autocorrelation
support contribute, with no post-correction accelerometer veto. Robust weighted
median refines the period in the selected path. Competing modes and boundary
fits remain ambiguous; experimental candidate outputs are distinguished from
insufficient evidence and stronger optical support. Neither is evidence of
medical accuracy. Moderate local baseline transitions split the window and
select the longest unaffected segment by length, never by desired rate; gross
shifts or loss of contact remain invalid.

Use the same complete raw-window integrity contract as D2. For a fixed ADC,
valid uninterrupted logged raw capture only, a software FLUSH flag caused by
old motion gating is not proof of lost optical samples: it can be retained in
offline analysis if the batch is complete, timing/indices and hardware
configuration continuous, and genuine warmup samples excluded. This is not a
change to device acquisition or its physical FIFO safety logic.

## Regression tests

Same fixed seed positive and basic negative test as D1/D2: 84/84 positive
candidates within 8 BPM, including 42/42 modeled medium/high motion cases;
84/84 basic negatives with no candidate. Six independent weak/missing/extra
peak challenge cases within 8 BPM. Hard counterexamples still produce loose
candidates: nonlinear pure motion 1/20, impulses 18/20, correlated colored
noise 20/20, changing-period+step 20/20 (all weaker optical support), periodic
pressure-only without coincident motion 20/20 higher support. Therefore never
use D3 as an unrestricted automatic HR result. The experiment specifically
does not promise to distinguish motion-generated pulses from true pulse in
the absence of independent reference. No real private waveforms in this source
branch.

Run test_wrist_fuzzy_period.py and test_adversarial_d3.py with NumPy/SciPy.
