#ifndef EWOK_SAFETY_H
#define EWOK_SAFETY_H

#include "ewok_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_JOINT_COUNT 5u
#define EWOK_DEFAULT_LINK_TIMEOUT_MS 500u

typedef struct {
    int16_t min_cdeg[EWOK_JOINT_COUNT];
    int16_t max_cdeg[EWOK_JOINT_COUNT];
    uint32_t link_timeout_ms;
    bool calibration_valid;
} ewok_safety_config_t;

typedef struct {
    bool armed;
    bool stopped;
    bool session_valid;
    uint64_t session_id;
    bool sequence_seen;
    uint16_t last_sequence;
    uint32_t last_valid_command_ms;
    uint32_t timeout_count;
} ewok_safety_state_t;

typedef enum {
    EWOK_ACTION_NONE,
    EWOK_ACTION_STOP_TRAJECTORY,
    EWOK_ACTION_DISARM,
    EWOK_ACTION_ARM,
    EWOK_ACTION_SET_JOINTS,
    EWOK_ACTION_SET_EXPRESSION,
    EWOK_ACTION_MOVE
} ewok_action_t;

typedef struct {
    ewok_action_t action;
    ewok_nack_reason_t nack;
    uint64_t active_session_id;
    uint16_t ack_sequence;
    int16_t joint_cdeg[EWOK_JOINT_COUNT];
    uint8_t expression;
    uint8_t move;
} ewok_safety_result_t;

/* Pass a durably incremented, nonzero KL25 boot epoch. Zero fails closed. */
bool ewok_safety_init(ewok_safety_state_t *state, uint64_t boot_epoch);
/* Validates one CRC-checked frame. STOP and DISARM bypass sequence freshness by design. */
ewok_safety_result_t ewok_safety_handle(ewok_safety_state_t *state,
                                       const ewok_safety_config_t *config,
                                       const ewok_frame_t *frame,
                                       uint32_t now_ms);
/* Call from the KL25's periodic safety tick; timeout disarms and latches STOP. */
bool ewok_safety_tick(ewok_safety_state_t *state, const ewok_safety_config_t *config,
                      uint32_t now_ms);

#ifdef __cplusplus
}
#endif
#endif
