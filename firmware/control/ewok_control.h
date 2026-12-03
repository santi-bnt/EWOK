#ifndef EWOK_CONTROL_H
#define EWOK_CONTROL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double min_position;
    double max_position;
    double max_velocity;
    double max_acceleration;
    double max_jerk;
} ewok_motion_limits_t;

typedef struct {
    double start_position;
    double target_position;
    double duration_s;
    double elapsed_s;
    double direction;
    bool active;
} ewok_quintic_trajectory_t;

typedef struct {
    double position;
    double velocity;
    double acceleration;
    double jerk;
} ewok_motion_sample_t;

typedef struct {
    double value;
    double max_rate_per_second;
} ewok_slew_limiter_t;

typedef struct {
    double velocity;
    double max_acceleration;
} ewok_acceleration_limiter_t;

typedef struct {
    double acceleration;
    double max_jerk;
} ewok_jerk_limiter_t;

typedef struct {
    double state;
    double pole;
    bool initialized;
} ewok_iir1_t;

bool ewok_motion_limits_valid(const ewok_motion_limits_t *limits);
bool ewok_reference_clamp(double requested, double minimum, double maximum,
                          double *bounded);

/* Rest-to-rest quintic reference. Duration is chosen from analytic maxima:
 * max |s'|=1.875, max |s''|=5.773502691896258, max |s'''|=60.
 * No filtering is applied to this time-critical trajectory. */
bool ewok_quintic_start(ewok_quintic_trajectory_t *trajectory,
                        double start_position, double target_position,
                        const ewok_motion_limits_t *limits);
bool ewok_quintic_advance(ewok_quintic_trajectory_t *trajectory,
                          double dt_seconds, ewok_motion_sample_t *sample);
bool ewok_quintic_sample(const ewok_quintic_trajectory_t *trajectory,
                         double elapsed_seconds, ewok_motion_sample_t *sample);

bool ewok_slew_init(ewok_slew_limiter_t *state, double initial,
                    double max_rate_per_second);
bool ewok_slew_update(ewok_slew_limiter_t *state, double target,
                      double dt_seconds, double *result);
bool ewok_acceleration_init(ewok_acceleration_limiter_t *state,
                            double initial_velocity, double max_acceleration);
bool ewok_acceleration_update(ewok_acceleration_limiter_t *state,
                              double target_velocity, double dt_seconds,
                              double *result);
bool ewok_jerk_init(ewok_jerk_limiter_t *state, double initial_acceleration,
                    double max_jerk);
bool ewok_jerk_update(ewok_jerk_limiter_t *state, double target_acceleration,
                      double dt_seconds, double *result);

/* IIR y[n] = (1-pole)x[n] + pole*y[n-1]. A fresh state passes input through. */
bool ewok_iir1_init(ewok_iir1_t *state, double pole, bool has_initial,
                    double initial_value);
bool ewok_iir1_update(ewok_iir1_t *state, double input, double *result);

#ifdef __cplusplus
}
#endif

#endif
