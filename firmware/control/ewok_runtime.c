#include "ewok_runtime.h"

#include <string.h>

bool ewok_runtime_init(ewok_runtime_t *runtime,
                       const ewok_runtime_config_t *config) {
    size_t i;
    if (runtime == NULL) return false;
    memset(runtime, 0, sizeof(*runtime));
    if (config == NULL || !config->persistent_state_valid ||
        !config->calibration_valid) return false;
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i) {
        if (!ewok_motion_limits_valid(&config->limits[i]) ||
            config->initial_position[i] < config->limits[i].min_position ||
            config->initial_position[i] > config->limits[i].max_position)
            return false;
        runtime->position[i] = config->initial_position[i];
        runtime->limits[i] = config->limits[i];
    }
    runtime->ready = true;
    return true;
}

bool ewok_runtime_set_targets(ewok_runtime_t *runtime,
                              const double targets[EWOK_RUNTIME_JOINTS]) {
    size_t i;
    ewok_quintic_trajectory_t next[EWOK_RUNTIME_JOINTS];
    /* No partial trajectory updates if any target is invalid. */
    if (runtime == NULL || !runtime->ready || targets == NULL) return false;
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i) {
        if (targets[i] < runtime->limits[i].min_position ||
            targets[i] > runtime->limits[i].max_position) return false;
        if (!ewok_quintic_start(&next[i], runtime->position[i], targets[i],
                                &runtime->limits[i])) return false;
    }
    memcpy(runtime->trajectory, next, sizeof(next));
    runtime->moving = true;
    return true;
}

bool ewok_runtime_tick(ewok_runtime_t *runtime, double dt_seconds,
                       double position[EWOK_RUNTIME_JOINTS]) {
    size_t i;
    if (runtime == NULL || !runtime->ready || position == NULL) return false;
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i) {
        ewok_motion_sample_t sample;
        if (runtime->moving &&
            !ewok_quintic_advance(&runtime->trajectory[i], dt_seconds, &sample))
            return false;
        if (runtime->moving) runtime->position[i] = sample.position;
        position[i] = runtime->position[i];
    }
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i)
        if (runtime->trajectory[i].active) return true;
    runtime->moving = false;
    return true;
}

void ewok_runtime_stop(ewok_runtime_t *runtime) {
    if (runtime == NULL) return;
    runtime->moving = false;
    /* With position-command SG90s there is no feedback to prove the shaft
     * stayed at its last reference after PWM is disabled. A new movement must
     * supply a newly validated initial pose and reopen the gate explicitly. */
    runtime->ready = false;
    memset(runtime->trajectory, 0, sizeof(runtime->trajectory));
}
