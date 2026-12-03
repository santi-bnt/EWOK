#ifndef EWOK_RUNTIME_H
#define EWOK_RUNTIME_H

#include "ewok_control.h"

#define EWOK_RUNTIME_JOINTS 5u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool persistent_state_valid;
    bool calibration_valid;
    double initial_position[EWOK_RUNTIME_JOINTS];
    ewok_motion_limits_t limits[EWOK_RUNTIME_JOINTS];
} ewok_runtime_config_t;

typedef struct {
    bool ready;
    bool moving;
    double position[EWOK_RUNTIME_JOINTS];
    ewok_motion_limits_t limits[EWOK_RUNTIME_JOINTS];
    ewok_quintic_trajectory_t trajectory[EWOK_RUNTIME_JOINTS];
} ewok_runtime_t;

/* Fail-closed: requires durable, externally validated initial references,
 * calibration and motion limits. It does not supply defaults. */
bool ewok_runtime_init(ewok_runtime_t *runtime,
                       const ewok_runtime_config_t *config);
bool ewok_runtime_set_targets(ewok_runtime_t *runtime,
                              const double targets[EWOK_RUNTIME_JOINTS]);
bool ewok_runtime_tick(ewok_runtime_t *runtime, double dt_seconds,
                       double position[EWOK_RUNTIME_JOINTS]);
void ewok_runtime_stop(ewok_runtime_t *runtime);

#ifdef __cplusplus
}
#endif

#endif
