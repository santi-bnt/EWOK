#include "ewok_protocol.h"
#include "ewok_safety.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static ewok_frame_t command(uint16_t seq, uint8_t op, uint16_t len) {
    ewok_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.version = EWOK_PROTOCOL_VERSION;
    frame.type = EWOK_MSG_COMMAND;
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
    assert(decoded.sequence == 42u && decoded.payload[0] == EWOK_OP_ARM);
    assert(ewok_make_ack(&decoded, &reply) && reply.sequence == 42u && reply.length == 0u);
    assert(ewok_make_nack(&decoded, EWOK_NACK_NOT_ARMED, &reply) && reply.length == 1u &&
           reply.payload[0] == EWOK_NACK_NOT_ARMED);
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
    ewok_safety_init(&state);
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
    puts("EWOK protocol and safety tests passed");
    return 0;
}
