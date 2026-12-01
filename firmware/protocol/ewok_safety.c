#include "ewok_safety.h"

#include <string.h>

static ewok_safety_result_t result_for(const ewok_frame_t *frame, ewok_action_t action,
                                       uint64_t active_session_id) {
    ewok_safety_result_t result;
    memset(&result, 0, sizeof(result));
    result.action = action;
    result.active_session_id = active_session_id;
    result.ack_sequence = frame != NULL ? frame->sequence : 0u;
    return result;
}

static ewok_safety_result_t reject(const ewok_frame_t *frame, ewok_nack_reason_t reason,
                                    uint64_t active_session_id) {
    ewok_safety_result_t result = result_for(frame, EWOK_ACTION_NONE, active_session_id);
    result.nack = reason;
    return result;
}

static bool sequence_is_newer(uint16_t candidate, uint16_t previous) {
    /* RFC-1982-style half-range comparison allows uint16 wrap and rejects repeats. */
    uint16_t delta = (uint16_t)(candidate - previous);
    return delta != 0u && delta < 0x8000u;
}

static bool configured_bounds_valid(const ewok_safety_config_t *config) {
    size_t i;
    for (i = 0; i < EWOK_JOINT_COUNT; ++i) {
        if (config->min_cdeg[i] >= config->max_cdeg[i]) return false;
    }
    return true;
}

static bool command_structure_valid(uint8_t op, uint16_t length) {
    switch (op) {
    case EWOK_OP_ARM:
    case EWOK_OP_HEARTBEAT:
    case EWOK_OP_STOP:
    case EWOK_OP_DISARM:
        return length == 1u;
    case EWOK_OP_SET_JOINTS:
        return length == 1u + EWOK_JOINT_COUNT * 2u;
    case EWOK_OP_SET_EXPRESSION:
    case EWOK_OP_MOVE:
        return length == 2u;
    default:
        return false;
    }
}

bool ewok_safety_init(ewok_safety_state_t *state, uint64_t boot_epoch) {
    if (state == NULL) return false;
    memset(state, 0, sizeof(*state));
    state->stopped = true; /* Power-up is disarmed and stopped. */
    state->session_id = boot_epoch;
    state->session_valid = boot_epoch != 0u;
    return state->session_valid;
}

ewok_safety_result_t ewok_safety_handle(ewok_safety_state_t *state,
                                       const ewok_safety_config_t *config,
                                       const ewok_frame_t *frame,
                                       uint32_t now_ms) {
    uint8_t op;
    ewok_safety_result_t result;
    size_t i;
    if (state == NULL || config == NULL || frame == NULL || frame->length < 1u)
        return reject(frame, EWOK_NACK_BAD_FRAME, 0u);
    if (frame->version != EWOK_PROTOCOL_VERSION) return reject(frame, EWOK_NACK_BAD_VERSION, state->session_id);
    if (frame->type != EWOK_MSG_COMMAND) return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);
    op = frame->payload[0];

    /* STOP/DISARM are idempotent safe actions. Honor them even with an old or
     * unavailable session so a stale bridge epoch cannot mask an emergency. */
    if (op == EWOK_OP_STOP && frame->length == 1u) {
        state->armed = false;
        state->stopped = true;
        state->last_valid_command_ms = now_ms;
        return result_for(frame, EWOK_ACTION_STOP_TRAJECTORY, state->session_id);
    }
    if (op == EWOK_OP_DISARM && frame->length == 1u) {
        state->armed = false;
        state->stopped = true;
        state->last_valid_command_ms = now_ms;
        return result_for(frame, EWOK_ACTION_DISARM, state->session_id);
    }
    if (!state->session_valid) return reject(frame, EWOK_NACK_SESSION_UNAVAILABLE, 0u);
    if (frame->session_id != state->session_id)
        return reject(frame, EWOK_NACK_STALE_SESSION, state->session_id);
    if (state->sequence_seen && !sequence_is_newer(frame->sequence, state->last_sequence))
        return reject(frame, EWOK_NACK_STALE_SEQUENCE, state->session_id);
    if (!command_structure_valid(op, frame->length)) return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);

    /* Consume a fresh, structurally valid sequence even when policy/value checks NACK it. */
    state->sequence_seen = true;
    state->last_sequence = frame->sequence;

    switch (op) {
    case EWOK_OP_ARM:
        if (frame->length != 1u) return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);
        if (!config->calibration_valid || !configured_bounds_valid(config))
            return reject(frame, EWOK_NACK_NOT_CALIBRATED, state->session_id);
        state->armed = true;
        state->stopped = false;
        result = result_for(frame, EWOK_ACTION_ARM, state->session_id);
        break;
    case EWOK_OP_HEARTBEAT:
        if (frame->length != 1u) return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);
        if (!state->armed || state->stopped) return reject(frame, EWOK_NACK_NOT_ARMED, state->session_id);
        result = result_for(frame, EWOK_ACTION_NONE, state->session_id);
        break;
    case EWOK_OP_SET_JOINTS:
        if (frame->length != 1u + EWOK_JOINT_COUNT * 2u) return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);
        if (!state->armed || state->stopped) return reject(frame, EWOK_NACK_NOT_ARMED, state->session_id);
        result = result_for(frame, EWOK_ACTION_SET_JOINTS, state->session_id);
        for (i = 0; i < EWOK_JOINT_COUNT; ++i) {
            uint16_t raw = (uint16_t)(frame->payload[1u + i * 2u] |
                                      ((uint16_t)frame->payload[2u + i * 2u] << 8));
            int16_t value = (int16_t)raw;
            if (config->min_cdeg[i] > config->max_cdeg[i] ||
                value < config->min_cdeg[i] || value > config->max_cdeg[i])
                return reject(frame, EWOK_NACK_INVALID_VALUE, state->session_id);
            result.joint_cdeg[i] = value;
        }
        break;
    case EWOK_OP_SET_EXPRESSION:
        if (frame->length != 2u || frame->payload[1] > 8u) return reject(frame, EWOK_NACK_INVALID_VALUE, state->session_id);
        result = result_for(frame, EWOK_ACTION_SET_EXPRESSION, state->session_id);
        result.expression = frame->payload[1];
        break;
    case EWOK_OP_MOVE:
        if (frame->length != 2u || frame->payload[1] > 5u) return reject(frame, EWOK_NACK_INVALID_VALUE, state->session_id);
        if (!state->armed || state->stopped) return reject(frame, EWOK_NACK_NOT_ARMED, state->session_id);
        result = result_for(frame, EWOK_ACTION_MOVE, state->session_id);
        result.move = frame->payload[1];
        break;
    default:
        return reject(frame, EWOK_NACK_BAD_COMMAND, state->session_id);
    }
    state->last_valid_command_ms = now_ms;
    return result;
}

bool ewok_safety_tick(ewok_safety_state_t *state, const ewok_safety_config_t *config,
                      uint32_t now_ms) {
    uint32_t timeout;
    if (state == NULL || config == NULL || !state->session_valid || !state->armed) return false;
    timeout = config->link_timeout_ms ? config->link_timeout_ms : EWOK_DEFAULT_LINK_TIMEOUT_MS;
    if ((uint32_t)(now_ms - state->last_valid_command_ms) <= timeout) return false;
    state->armed = false;
    state->stopped = true;
    ++state->timeout_count;
    return true;
}
