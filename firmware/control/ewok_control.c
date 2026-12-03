#include "ewok_control.h"

#include <math.h>
#include <stddef.h>

static bool finite_number(double value) { return isfinite(value) != 0; }

static double clamp_value(double value, double minimum, double maximum) {
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

bool ewok_motion_limits_valid(const ewok_motion_limits_t *limits) {
    return limits != NULL && finite_number(limits->min_position) &&
           finite_number(limits->max_position) &&
           finite_number(limits->max_velocity) &&
           finite_number(limits->max_acceleration) &&
           finite_number(limits->max_jerk) &&
           limits->min_position <= limits->max_position &&
           limits->max_velocity > 0.0 && limits->max_acceleration > 0.0 &&
           limits->max_jerk > 0.0;
}

bool ewok_reference_clamp(double requested, double minimum, double maximum,
                          double *bounded) {
    if (bounded == NULL || !finite_number(requested) ||
        !finite_number(minimum) || !finite_number(maximum) || minimum > maximum)
        return false;
    *bounded = clamp_value(requested, minimum, maximum);
    return true;
}

bool ewok_quintic_start(ewok_quintic_trajectory_t *trajectory,
                        double start_position, double target_position,
                        const ewok_motion_limits_t *limits) {
    double distance;
    double by_velocity;
    double by_acceleration;
    double by_jerk;
    if (trajectory == NULL || !ewok_motion_limits_valid(limits) ||
        !finite_number(start_position) || !finite_number(target_position) ||
        start_position < limits->min_position || start_position > limits->max_position ||
        target_position < limits->min_position || target_position > limits->max_position)
        return false;
    distance = fabs(target_position - start_position);
    trajectory->start_position = start_position;
    trajectory->target_position = target_position;
    trajectory->elapsed_s = 0.0;
    trajectory->direction = target_position >= start_position ? 1.0 : -1.0;
    if (distance == 0.0) {
        trajectory->duration_s = 0.0;
        trajectory->active = false;
        return true;
    }
    by_velocity = 1.875 * distance / limits->max_velocity;
    by_acceleration = sqrt(5.773502691896258 * distance / limits->max_acceleration);
    by_jerk = cbrt(60.0 * distance / limits->max_jerk);
    trajectory->duration_s = fmax(by_velocity, fmax(by_acceleration, by_jerk));
    if (!finite_number(trajectory->duration_s) || trajectory->duration_s <= 0.0)
        return false;
    trajectory->active = true;
    return true;
}

bool ewok_quintic_sample(const ewok_quintic_trajectory_t *trajectory,
                         double elapsed_seconds, ewok_motion_sample_t *sample) {
    double distance;
    double u;
    double u2;
    double u3;
    double u4;
    double blend;
    double blend_velocity;
    double blend_acceleration;
    double blend_jerk;
    if (trajectory == NULL || sample == NULL ||
        !finite_number(trajectory->start_position) ||
        !finite_number(trajectory->target_position) ||
        !finite_number(elapsed_seconds) || elapsed_seconds < 0.0 ||
        !finite_number(trajectory->duration_s) || trajectory->duration_s < 0.0)
        return false;
    distance = fabs(trajectory->target_position - trajectory->start_position);
    if (distance == 0.0 || trajectory->duration_s == 0.0 ||
        elapsed_seconds >= trajectory->duration_s) {
        sample->position = trajectory->target_position;
        sample->velocity = 0.0;
        sample->acceleration = 0.0;
        sample->jerk = 0.0;
        return true;
    }
    u = elapsed_seconds / trajectory->duration_s;
    u = clamp_value(u, 0.0, 1.0);
    u2 = u * u;
    u3 = u2 * u;
    u4 = u3 * u;
    blend = 10.0 * u3 - 15.0 * u4 + 6.0 * u4 * u;
    blend_velocity = 30.0 * u2 - 60.0 * u3 + 30.0 * u4;
    blend_acceleration = 60.0 * u - 180.0 * u2 + 120.0 * u3;
    blend_jerk = 60.0 - 360.0 * u + 360.0 * u2;
    sample->position = trajectory->start_position +
        (trajectory->target_position - trajectory->start_position) * blend;
    sample->velocity = trajectory->direction * distance * blend_velocity /
        trajectory->duration_s;
    sample->acceleration = trajectory->direction * distance * blend_acceleration /
        (trajectory->duration_s * trajectory->duration_s);
    sample->jerk = trajectory->direction * distance * blend_jerk /
        (trajectory->duration_s * trajectory->duration_s * trajectory->duration_s);
    return finite_number(sample->position) && finite_number(sample->velocity) &&
           finite_number(sample->acceleration) && finite_number(sample->jerk);
}

bool ewok_quintic_advance(ewok_quintic_trajectory_t *trajectory,
                          double dt_seconds, ewok_motion_sample_t *sample) {
    if (trajectory == NULL || !finite_number(dt_seconds) || dt_seconds < 0.0)
        return false;
    if (trajectory->active) {
        trajectory->elapsed_s += dt_seconds;
        if (!finite_number(trajectory->elapsed_s)) return false;
        if (trajectory->elapsed_s >= trajectory->duration_s) {
            trajectory->elapsed_s = trajectory->duration_s;
            trajectory->active = false;
        }
    }
    return ewok_quintic_sample(trajectory, trajectory->elapsed_s, sample);
}

bool ewok_slew_init(ewok_slew_limiter_t *state, double initial,
                    double max_rate_per_second) {
    if (state == NULL || !finite_number(initial) ||
        !finite_number(max_rate_per_second) || max_rate_per_second <= 0.0)
        return false;
    state->value = initial;
    state->max_rate_per_second = max_rate_per_second;
    return true;
}

bool ewok_slew_update(ewok_slew_limiter_t *state, double target,
                      double dt_seconds, double *result) {
    double step;
    double next;
    if (state == NULL || result == NULL || !finite_number(target) ||
        !finite_number(dt_seconds) || dt_seconds < 0.0 ||
        !finite_number(state->value) || !finite_number(state->max_rate_per_second) ||
        state->max_rate_per_second <= 0.0)
        return false;
    step = state->max_rate_per_second * dt_seconds;
    if (!finite_number(step)) return false;
    if (target > state->value) {
        next = state->value + step;
        state->value = !finite_number(next) || next >= target ? target : next;
    } else if (target < state->value) {
        next = state->value - step;
        state->value = !finite_number(next) || next <= target ? target : next;
    }
    *result = state->value;
    return true;
}

bool ewok_acceleration_init(ewok_acceleration_limiter_t *state,
                            double initial_velocity, double max_acceleration) {
    if (state == NULL || !finite_number(initial_velocity) ||
        !finite_number(max_acceleration) || max_acceleration <= 0.0)
        return false;
    state->velocity = initial_velocity;
    state->max_acceleration = max_acceleration;
    return true;
}

bool ewok_acceleration_update(ewok_acceleration_limiter_t *state,
                              double target_velocity, double dt_seconds,
                              double *result) {
    double step;
    double candidate;
    if (state == NULL || result == NULL || !finite_number(target_velocity) ||
        !finite_number(dt_seconds) || dt_seconds < 0.0 ||
        !finite_number(state->velocity) || !finite_number(state->max_acceleration) ||
        state->max_acceleration <= 0.0)
        return false;
    step = state->max_acceleration * dt_seconds;
    if (!finite_number(step)) return false;
    if (target_velocity > state->velocity) {
        candidate = state->velocity + step;
        state->velocity = !finite_number(candidate) || candidate >= target_velocity
            ? target_velocity : candidate;
    } else if (target_velocity < state->velocity) {
        candidate = state->velocity - step;
        state->velocity = !finite_number(candidate) || candidate <= target_velocity
            ? target_velocity : candidate;
    }
    *result = state->velocity;
    return true;
}

bool ewok_jerk_init(ewok_jerk_limiter_t *state, double initial_acceleration,
                    double max_jerk) {
    if (state == NULL || !finite_number(initial_acceleration) ||
        !finite_number(max_jerk) || max_jerk <= 0.0)
        return false;
    state->acceleration = initial_acceleration;
    state->max_jerk = max_jerk;
    return true;
}

bool ewok_jerk_update(ewok_jerk_limiter_t *state, double target_acceleration,
                      double dt_seconds, double *result) {
    double step;
    double candidate;
    if (state == NULL || result == NULL || !finite_number(target_acceleration) ||
        !finite_number(dt_seconds) || dt_seconds < 0.0 ||
        !finite_number(state->acceleration) || !finite_number(state->max_jerk) ||
        state->max_jerk <= 0.0)
        return false;
    step = state->max_jerk * dt_seconds;
    if (!finite_number(step)) return false;
    if (target_acceleration > state->acceleration) {
        candidate = state->acceleration + step;
        state->acceleration = !finite_number(candidate) || candidate >= target_acceleration
            ? target_acceleration : candidate;
    } else if (target_acceleration < state->acceleration) {
        candidate = state->acceleration - step;
        state->acceleration = !finite_number(candidate) || candidate <= target_acceleration
            ? target_acceleration : candidate;
    }
    *result = state->acceleration;
    return true;
}

bool ewok_iir1_init(ewok_iir1_t *state, double pole, bool has_initial,
                    double initial_value) {
    if (state == NULL || !finite_number(pole) || pole < 0.0 || pole >= 1.0 ||
        (has_initial && !finite_number(initial_value))) return false;
    state->pole = pole;
    state->state = initial_value;
    state->initialized = has_initial;
    return true;
}

bool ewok_iir1_update(ewok_iir1_t *state, double input, double *result) {
    double next;
    if (state == NULL || result == NULL || !finite_number(input) ||
        !finite_number(state->pole) || state->pole < 0.0 || state->pole >= 1.0)
        return false;
    next = state->initialized ? state->pole * state->state +
        (1.0 - state->pole) * input : input;
    if (!finite_number(next)) return false;
    state->state = next;
    state->initialized = true;
    *result = next;
    return true;
}
