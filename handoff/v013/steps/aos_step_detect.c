/* AmoledOS - Step detector, adapted for Watch206.
 * Keep upstream peak detection and gate candidates with recurring waveform
 * evidence. Run at the existing poll rate, no gyro or additional wakeups.
 * See docs/STEP-COUNTER.md for replay measurements and limitations. */
#include "aos_step_detect.h"

#include <math.h>
#include <string.h>

void aos_step_detect_init(aos_step_detect_t *d) { aos_step_detect_init_profile(d,false); }

void aos_step_detect_init_profile(aos_step_detect_t *d, bool adaptive)
{
    memset(d, 0, sizeof *d);
    d->last_peak = (uint32_t)-1000000;
    d->adaptive=adaptive;
}

static float lerp_step(float dt_ms, float tau_ms)
{
    float k = dt_ms / tau_ms;
    return k > 1.0f ? 1.0f : k;
}

static void history_push(aos_step_detect_t *d, float value)
{
    d->history[d->hist_head] = value;
    if (++d->hist_head == AOS_STEP_HISTORY) d->hist_head = 0;
    if (d->hist_count < AOS_STEP_HISTORY) ++d->hist_count;
}

/* Linearly interpolate onto an elapsed-time grid, so timing jitter does
 * not turn into a spurious periodicity or change the lag range. */
static void history_feed(aos_step_detect_t *d, uint32_t t, uint32_t dt)
{
    while ((int32_t)(t - d->next_grid) >= 0) {
        uint32_t offset = t - d->next_grid;
        float f = 1.0f - (float)offset / dt;
        history_push(d, d->prev_lp + f * (d->lp - d->prev_lp));
        d->next_grid += AOS_STEP_GRID_MS;
    }
}

/* Pearson autocorrelation on the dynamic magnitude. Seek a local maximum,
 * not the boundary of a slow transient. 0.36..1.60 s spans walking step
 * and stride periods; adjacent lag values test for a genuine maximum.
 * Only evaluate on accepted peak candidates, at most three times a second. */
static float periodicity(const aos_step_detect_t *d, uint8_t *lag_out)
{
    *lag_out = 0;
    unsigned n = d->hist_count;
    if (n < AOS_STEP_HISTORY * 3 / 4) return 0;
    float v[AOS_STEP_HISTORY];
    unsigned idx = (d->hist_head + AOS_STEP_HISTORY - n) % AOS_STEP_HISTORY;
    float avg = 0;
    for (unsigned i = 0; i < n; ++i) {
        v[i] = d->history[idx];
        avg += v[i];
        if (++idx == AOS_STEP_HISTORY) idx = 0;
    }
    avg /= n;
    // Remove residual gravity-filter drift before comparing waveform cycles.
    float trend = 0;
    const float mid = (n-1)*0.5f;
    for (unsigned i = 0; i < n; ++i) trend += ((float)i-mid)*(v[i]-avg);
    trend /= (float)n*((float)n*n-1.f)/12.f;
    for (unsigned i = 0; i < n; ++i) v[i] -= avg + trend*((float)i-mid);
    float best = 0, older = -2, prev = -2;
    for (unsigned lag = 7; lag <= 41; ++lag) {
        float sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
        unsigned pairs = n - lag;
        for (unsigned i = 0; i < pairs; ++i) {
            float x = v[i], y = v[i+lag];
            sx += x; sy += y;
            sxx += x*x; syy += y*y; sxy += x*y;
        }
        float xx = sxx - sx*sx/pairs;
        float yy = syy - sy*sy/pairs;
        float num = sxy - sx*sy/pairs;
        float c = 0;
        if (xx > 1e-6f && yy > 1e-6f) c = num / sqrtf(xx*yy);
        if (lag >= 10 && prev >= older && prev >= c && prev > best) {
            best = prev;
            *lag_out = (uint8_t)(lag-1);
        }
        older = prev; prev = c;
    }
    return best;
}

static void reset_run(aos_step_detect_t *d)
{
    d->pending_head = d->pending = d->strong_hits = d->moderate_hits = d->previous_lag = d->misses = 0;
    d->walking = false;
}

static int qualify_peak(aos_step_detect_t *d)
{
    uint8_t lag;
    float score = periodicity(d, &lag);
    if (d->walking) {
        if (score >= (d->adaptive?0.48f:AOS_STEP_KEEP)) d->misses = 0;
        else if (++d->misses > 1) {
            ++d->stats.lostRuns;reset_run(d);
            return 0;
        }
        return 1;
    }
    /* Bound delayed credits by count and elapsed time; do not retroactively
     * count unrelated movements from an older part of a long candidate run. */
    while (d->pending) {
        unsigned oldest = (d->pending_head + AOS_STEP_PENDING_MAX - d->pending) % AOS_STEP_PENDING_MAX;
        if (d->last_peak - d->pending_at[oldest] <= AOS_STEP_PENDING_MS) break;
        --d->pending;
    }
    d->pending_at[d->pending_head] = d->last_peak;
    if (++d->pending_head == AOS_STEP_PENDING_MAX) d->pending_head = 0;
    if (d->pending < AOS_STEP_PENDING_MAX) ++d->pending;
    if (score >= AOS_STEP_ENTER_STRONG) {
        int difference = (int)lag - d->previous_lag;
        if (d->strong_hits && difference >= -3 && difference <= 3) {
            if (d->strong_hits < 2) ++d->strong_hits;
        } else d->strong_hits = 1;
    } else d->strong_hits = 0;
    d->moderate_hits = (uint8_t)(((d->moderate_hits << 1) | (score >= AOS_STEP_ENTER_LONG)) & 31u);
    unsigned moderate = 0;
    for (unsigned bits = d->moderate_hits; bits; bits &= bits-1) ++moderate;
    d->previous_lag = lag;
    if ((d->pending >= AOS_STEP_NEED && d->strong_hits >= 2) ||
        (d->pending >= AOS_STEP_LONG_NEED && moderate >= 3)) {
        int added = d->pending;
        d->pending = 0;
        ++d->stats.qualifiedRuns;d->walking = true;
        d->misses = 0;
        return added;
    }
    ++d->stats.deferredPeaks;return 0;
}

int aos_step_detect_feed(aos_step_detect_t *d, uint32_t t_ms, float mag_g)
{
    if (d->started && t_ms - d->prev_t > 160) { const aos_step_stats_t stats=d->stats; aos_step_detect_init_profile(d,d->adaptive);d->stats=stats; }
    if (!d->started) {
        d->started = true;
        d->prev_t  = t_ms;
        d->g       = mag_g;
        d->next_grid = t_ms + AOS_STEP_GRID_MS;
        history_push(d, 0);
        return 0;
    }
    uint32_t dt = t_ms - d->prev_t;
    if (dt == 0) return 0;
    d->prev_t = t_ms;

    d->g  += (mag_g - d->g) * lerp_step((float)dt, AOS_STEP_TAU_G_MS);
    float dyn = mag_g - d->g;
    // Do not relax the initial office rejection or peak threshold. Once
    // recurring gait is established, preserve slightly faster genuine wrist
    // dynamics with 140ms smoothing instead of 160ms. No synthetic peaks,
    // stride-to-step multiplier, or guesses across data gaps.
    // Experimental profile retains the strict legacy entry gate. Once gait
    // qualifies, measure real local peak prominence (rather than magnitude
    // alone), with shorter smoothing and stronger continuing periodicity.
    if(d->adaptive&&d->walking&&t_ms-d->last_peak>AOS_STEP_MAX_MS){++d->stats.lostRuns;reset_run(d);}
    const bool prominence=d->adaptive&&d->walking;
    d->lp += (dyn - d->lp) * lerp_step((float)dt, prominence?80:(d->walking?AOS_STEP_TAU_WALK_MS:AOS_STEP_TAU_LP_MS));
    history_feed(d, t_ms, dt);

    int added = 0;
    if (d->lp > d->prev_lp) {
        d->rising = true;
    } else if (d->rising && d->lp < d->prev_lp) {
        d->rising = false;
        float h = prominence?d->prev_lp-d->trough:d->prev_lp;
        if(d->adaptive)d->trough=d->lp;
        float thr = (prominence?0.12f:AOS_STEP_THR_FRAC) * d->peak_avg;
        const float floor=prominence?0.045f:AOS_STEP_THR_MIN;
        if(thr<floor)thr=floor;
        if (h > thr) {
            uint32_t gap = t_ms - d->last_peak;
            if (gap >= (prominence?320:AOS_STEP_MIN_MS)) {
                if (gap > AOS_STEP_MAX_MS) {
                    if(d->walking)++d->stats.lostRuns;
                    d->run = 0;
                    reset_run(d);
                }
                if (d->run < 1000) d->run++;
                d->last_peak = t_ms;
                d->peak_avg = d->peak_avg == 0.0f ? h : d->peak_avg + 0.2f * (h - d->peak_avg);
                ++d->stats.candidates;added = qualify_peak(d);
            } else ++d->stats.cadenceRejects;
        } else ++d->stats.amplitudeRejects;
    }
    if(d->adaptive&&!d->rising&&d->lp<d->trough)d->trough=d->lp;
    d->prev_lp = d->lp;d->stats.credited+=(uint32_t)added;
    return added;
}
