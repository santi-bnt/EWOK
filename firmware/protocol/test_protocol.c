#include "ewok_protocol.h"
#include "ewok_safety.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SESSION_A UINT64_C(0x0102030405060708)
#define SESSION_B UINT64_C(0x0102030405060709)

static ewok_frame_t command(uint16_t seq, uint8_t op, uint16_t len) {
    ewok_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.version = EWOK_PROTOCOL_VERSION;
    frame.type = EWOK_MSG_COMMAND;
    frame.session_id = SESSION_A;
    frame.sequence = seq;
    frame.length = len;
    frame.payload[0] = op;
    return frame;
}

int main(void) {
    uint8_t wire[EWOK_MAX_FRAME_SIZE];
    size_t n = 0;
    ewok_frame_t input = command(42u, EWOK_OP_ARM, 1u), decoded;
    ewok_parser_t parser;
    ewok_safety_state_t state;
    ewok_safety_config_t config;
    ewok_safety_result_t result;
    ewok_frame_t reply;
    size_t i;

    assert(ewok_crc16((const uint8_t *)"123456789", 9u) == 0x29B1u);
    assert(ewok_encode(&input, wire, sizeof(wire), &n));
    ewok_parser_init(&parser);
    for (i = 0; i < n; ++i) assert(ewok_parser_feed(&parser, wire[i], &decoded) == (i == n - 1u));
    assert(decoded.session_id == SESSION_A && decoded.sequence == 42u && decoded.payload[0] == EWOK_OP_ARM);
    assert(wire[4] == 0x08u && wire[5] == 0x07u && wire[11] == 0x01u);
    assert(ewok_make_ack(&decoded, &reply) && reply.session_id == SESSION_A && reply.sequence == 42u && reply.length == 0u);
    assert(ewok_make_nack(&decoded, EWOK_NACK_NOT_ARMED, &reply) && reply.length == 1u &&
           reply.payload[0] == EWOK_NACK_NOT_ARMED);
    assert(ewok_make_nack_for_session(&decoded, SESSION_B, EWOK_NACK_STALE_SESSION, &reply) &&
           reply.session_id == SESSION_B && reply.sequence == decoded.sequence &&
           reply.payload[0] == EWOK_NACK_STALE_SESSION);
    wire[n - 1u] ^= 0x80u;
    ewok_parser_init(&parser);
    for (i = 0; i < n; ++i) assert(!ewok_parser_feed(&parser, wire[i], &decoded));
    assert(parser.crc_errors == 1u);

    memset(&config, 0, sizeof(config));
    for (i = 0; i < EWOK_JOINT_COUNT; ++i) {
        config.min_cdeg[i] = -1; /* synthetic unit-test fixture only */
        config.max_cdeg[i] = 1;
    }
    config.calibration_valid = false;
    assert(ewok_safety_init(&state, SESSION_A));
    input = command(41u, EWOK_OP_HEARTBEAT, 1u);
    result = ewok_safety_handle(&state, &config, &input, 90u);
    assert(result.nack == EWOK_NACK_NOT_ARMED && !state.armed);
    input = command(42u, EWOK_OP_ARM, 1u);
    result = ewok_safety_handle(&state, &config, &input, 100u);
    assert(result.nack == EWOK_NACK_NOT_CALIBRATED && !state.armed);
    config.calibration_valid = true;
    result = ewok_safety_handle(&state, &config, &input, 110u);
    assert(result.nack == EWOK_NACK_STALE_SEQUENCE && !state.armed);
    input = command(43u, EWOK_OP_ARM, 1u);
    result = ewok_safety_handle(&state, &config, &input, 115u);
    assert(result.action == EWOK_ACTION_ARM && state.armed);
    result = ewok_safety_handle(&state, &config, &input, 120u);
    assert(result.nack == EWOK_NACK_STALE_SEQUENCE);
    input = command(1u, EWOK_OP_STOP, 1u); /* emergency STOP overrides stale sequence */
    result = ewok_safety_handle(&state, &config, &input, 130u);
    assert(result.action == EWOK_ACTION_STOP_TRAJECTORY && !state.armed && state.stopped);
    config.link_timeout_ms = 50u;
    input = command(44u, EWOK_OP_ARM, 1u);
    result = ewok_safety_handle(&state, &config, &input, 200u);
    assert(result.action == EWOK_ACTION_ARM && state.armed);
    input = command(45u, EWOK_OP_HEARTBEAT, 1u);
    result = ewok_safety_handle(&state, &config, &input, 225u);
    assert(result.action == EWOK_ACTION_NONE && result.nack == 0 && state.armed);
    assert(!ewok_safety_tick(&state, &config, 275u));
    assert(ewok_safety_tick(&state, &config, 276u));
    assert(!state.armed && state.stopped && state.timeout_count == 1u);

    /* A captured ARM from the prior boot epoch cannot arm after KL25 restart. */
    assert(ewok_safety_init(&state, SESSION_B));
    input = command(43u, EWOK_OP_ARM, 1u); /* helper retains old SESSION_A */
    result = ewok_safety_handle(&state, &config, &input, 300u);
    assert(result.nack == EWOK_NACK_STALE_SESSION && result.active_session_id == SESSION_B);
    assert(!state.armed && !state.sequence_seen);
    input.session_id = SESSION_B;
    input.sequence = 1u;
    result = ewok_safety_handle(&state, &config, &input, 301u);
    assert(result.action == EWOK_ACTION_ARM && state.armed);
    input = command(0u, EWOK_OP_STOP, 1u); /* a stale session cannot mask safe STOP */
    result = ewok_safety_handle(&state, &config, &input, 302u);
    assert(result.action == EWOK_ACTION_STOP_TRAJECTORY && !state.armed && state.stopped);

    /* Missing/failed durable epoch allocation disables remote control fail-closed. */
    assert(!ewok_safety_init(&state, 0u));
    input = command(2u, EWOK_OP_ARM, 1u);
    input.session_id = SESSION_B;
    result = ewok_safety_handle(&state, &config, &input, 400u);
    assert(result.nack == EWOK_NACK_SESSION_UNAVAILABLE && !state.armed);
    input = command(0u, EWOK_OP_DISARM, 1u);
    result = ewok_safety_handle(&state, &config, &input, 401u);
    assert(result.action == EWOK_ACTION_DISARM && state.stopped && !state.armed);
    puts("EWOK protocol and safety tests passed");
    return 0;
}
