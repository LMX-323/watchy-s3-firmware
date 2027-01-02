"""Pre-declared comparison list, frozen before any new device blind log is read."""
from wrist_integrated_d5 import prepare
from wrist_local_consensus_d7 import baseline,alternate_motion,run_stage
from wrist_modulated_motion_d7f import alternative
from wrist_segment_vote_d7g import segment_vote
from wrist_contact_window_d7h import recover
from wrist_spectral_consensus_d7 import spectral_hypothesis

def analyze(o,a,fs=50.):
    f=prepare(o,a,fs);g=alternate_motion(f,a);p=alternative(f,a)
    return {
        'D5b':baseline(f),
        'D7A_D':run_stage(g,local=True),
        'D7B_C_D':run_stage(f,shape=True,soft=True,local=True),
        'D7E':spectral_hypothesis(f),
        'D7F_B_D':run_stage(p,shape=True,local=True),
        'D7G':segment_vote(f,a),
        'D7H':recover(f,o,a,fs),
    }
