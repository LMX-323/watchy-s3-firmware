/*
 * AmoledOS - Step detector: pure C, no dependencies, so the same file runs
 * on the board (fed by the IMU poll) and on the desktop (tools/replay_steps.c and the upstream bench).
 * Tune against recorded and hand-counted walks.
 *
 * Time-based: Watch206 polls at 25 Hz; irregular samples and upstream
 * 10 Hz captures are supported. Orientation-free: the watch is worn on the
 * wrist or carried in a pocket: it works on the magnitude of the
 * acceleration. The shape (docs/STEP-COUNTER.md has the numbers):
 *
 *   gravity  = slow low-pass of the magnitude (2 s)
 *   dynamic  = magnitude - gravity, smoothed (0.16 s) so one stride is one
 *              hump and the impact and the toe-off of a pocket signal do
 *              not count twice
 *   a step   = a hump above max(THR_MIN, THR_FRAC * recent hump height),
 *              at least MIN_MS after the previous one
 *   a run    = candidate peaks plus a periodicity gate on filtered acceleration.
 *              Strong repeated rhythm can confirm a shorter run; weaker
 *              evidence needs longer confirmation. Pending peaks are credited
 *              only once. This reduces irregular arm-motion false positives.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#define AOS_STEP_TAU_G_MS    2000
#define AOS_STEP_TAU_LP_MS   160
#define AOS_STEP_TAU_WALK_MS 140 // only after confirmed recurring gait
#define AOS_STEP_THR_MIN     0.03f
#define AOS_STEP_THR_FRAC    0.30f
#define AOS_STEP_MIN_MS      330
#define AOS_STEP_MAX_MS      1500
#define AOS_STEP_NEED        5
#define AOS_STEP_LONG_NEED   10
#define AOS_STEP_PENDING_MAX 14
#define AOS_STEP_PENDING_MS  10000
#define AOS_STEP_GRID_MS     40
#define AOS_STEP_HISTORY     120
#define AOS_STEP_ENTER_STRONG 0.74f
#define AOS_STEP_ENTER_LONG   0.42f
#define AOS_STEP_KEEP         0.25f

typedef struct {uint32_t candidates,amplitudeRejects,cadenceRejects,deferredPeaks,lostRuns,qualifiedRuns,credited;} aos_step_stats_t;
typedef struct {
    bool     started;
    bool     adaptive; /* opt-in measured peak prominence after legacy gate */
    float    trough;
    uint32_t prev_t;
    float    g;             /* gravity estimate, g */
    float    lp;            /* smoothed dynamic part */
    float    prev_lp;
    bool     rising;
    float    peak_avg;      /* recent hump height */
    uint32_t last_peak;     /* ms */
    int      run;           /* accepted peak candidates in the current run */
    float    history[AOS_STEP_HISTORY]; /* filtered magnitude on a 25 Hz grid */
    uint32_t next_grid;
    uint8_t  hist_head, hist_count;
    uint32_t pending_at[AOS_STEP_PENDING_MAX];
    uint8_t  pending_head;
    uint8_t  pending, strong_hits, moderate_hits, previous_lag, misses;
    bool     walking;
    aos_step_stats_t stats; // aggregate-only, session diagnostics
} aos_step_detect_t;

void aos_step_detect_init(aos_step_detect_t *d);
void aos_step_detect_init_profile(aos_step_detect_t *d, bool adaptive);

/* One sample: the poll's time in ms and the acceleration magnitude in g.
 * Returns 0, 1, or the number of buffered candidates upon confirmation. */
int aos_step_detect_feed(aos_step_detect_t *d, uint32_t t_ms, float mag_g);
