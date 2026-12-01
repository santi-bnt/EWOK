#include "ewok_bridge.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SESSION_A UINT64_C(0x0102030405060708)
#define SESSION_B UINT64_C(0x0102030405060709)

typedef struct {
    uint8_t uart[EWOK_MAX_FRAME_SIZE];
    size_t uart_length;
    unsigned published;
    unsigned state_changes;
} fixture_t;

static bool authorize(void *context, const char *peer_id) {
    (void)context;
    return strcmp(peer_id, "authorized-test-peer") == 0;
}

static bool uart_write(void *context, const uint8_t *bytes, size_t length) {
    fixture_t *f = (fixture_t *)context;
    assert(length <= sizeof(f->uart));
    memcpy(f->uart, bytes, length);
    f->uart_length = length;
    return true;
}

static void publish(void *context, const char *peer_id, const ewok_frame_t *frame) {
    fixture_t *f = (fixture_t *)context;
    assert(strcmp(peer_id, "authorized-test-peer") == 0);
    assert(frame->type == EWOK_MSG_ACK || frame->type == EWOK_MSG_NACK);
    ++f->published;
}

static void state_changed(void *context, ewok_bridge_state_t state) {
    fixture_t *f = (fixture_t *)context;
    (void)state;
    ++f->state_changes;
}

int main(void) {
    fixture_t fixture;
    ewok_bridge_t bridge;
    ewok_bridge_callbacks_t callbacks;
    ewok_frame_t cmd, reply, parsed;
    ewok_parser_t parser;
    uint8_t wire[EWOK_MAX_FRAME_SIZE];
    size_t length;
    bool parsed_frame = false;

    memset(&fixture, 0, sizeof(fixture));
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.authorize_peer = authorize;
    callbacks.uart_write = uart_write;
    callbacks.publish_frame = publish;
    callbacks.state_changed = state_changed;
    ewok_bridge_init(&bridge, &callbacks, &fixture);
    assert(ewok_bridge_get_state(&bridge) == EWOK_BRIDGE_WIFI_DOWN);
    ewok_bridge_set_wifi(&bridge, true);
    assert(ewok_bridge_get_state(&bridge) == EWOK_BRIDGE_WIFI_UP_UART_DOWN);
    ewok_bridge_set_uart(&bridge, true);
    assert(ewok_bridge_get_state(&bridge) == EWOK_BRIDGE_READY);
    assert(fixture.state_changes == 2u);

    memset(&cmd, 0, sizeof(cmd));
    cmd.version = EWOK_PROTOCOL_VERSION;
    cmd.type = EWOK_MSG_COMMAND;
    cmd.session_id = SESSION_A;
    cmd.sequence = 7u;
    cmd.length = 1u;
    cmd.payload[0] = EWOK_OP_STOP;
    assert(ewok_encode(&cmd, wire, sizeof(wire), &length));
    assert(ewok_bridge_web_bytes(&bridge, "unauthorized", wire, length) == EWOK_BRIDGE_REJECTED_AUTH);
    assert(fixture.uart_length == 0u);
    assert(ewok_bridge_web_bytes(&bridge, "authorized-test-peer", wire, 3u) == EWOK_BRIDGE_OK);
    assert(fixture.uart_length == 0u); /* partial frame is buffered */
    assert(ewok_bridge_web_bytes(&bridge, "authorized-test-peer", wire + 3u, length - 3u) == EWOK_BRIDGE_OK);
    assert(fixture.uart_length == length && bridge.forwarded_commands == 1u);
    ewok_parser_init(&parser);
    for (length = 0; length < fixture.uart_length; ++length) {
        if (ewok_parser_feed(&parser, fixture.uart[length], &parsed)) {
            parsed_frame = true;
            break;
        }
    }
    assert(parsed_frame);
    assert(parsed.payload[0] == EWOK_OP_STOP);

    cmd.sequence = 8u;
    cmd.payload[0] = EWOK_OP_HEARTBEAT;
    assert(ewok_encode(&cmd, wire, sizeof(wire), &length));
    assert(ewok_bridge_web_bytes(&bridge, "authorized-test-peer", wire, length) == EWOK_BRIDGE_OK);
    assert(bridge.forwarded_commands == 2u);

    assert(ewok_make_ack(&cmd, &reply));
    assert(ewok_encode(&reply, wire, sizeof(wire), &length));
    ewok_bridge_uart_bytes(&bridge, "authorized-test-peer", wire, length);
    assert(fixture.published == 1u && bridge.session_known && bridge.current_session_id == SESSION_A);

    /* Learn the KL25's newer epoch from a stale-session NACK; ignore delayed older ACKs. */
    assert(ewok_make_nack_for_session(&cmd, SESSION_B, EWOK_NACK_STALE_SESSION, &reply));
    assert(ewok_encode(&reply, wire, sizeof(wire), &length));
    ewok_bridge_uart_bytes(&bridge, "authorized-test-peer", wire, length);
    assert(bridge.current_session_id == SESSION_B);
    assert(ewok_make_ack(&cmd, &reply)); /* cmd remains tagged with SESSION_A */
    assert(ewok_encode(&reply, wire, sizeof(wire), &length));
    ewok_bridge_uart_bytes(&bridge, "authorized-test-peer", wire, length);
    assert(bridge.current_session_id == SESSION_B);

    cmd.sequence = 9u;
    cmd.payload[0] = EWOK_OP_ARM;
    assert(ewok_encode(&cmd, wire, sizeof(wire), &length));
    assert(ewok_bridge_web_bytes(&bridge, "authorized-test-peer", wire, 3u) == EWOK_BRIDGE_OK);
    assert(bridge.web_parser.used == 3u);
    ewok_bridge_peer_disconnected(&bridge, "authorized-test-peer");
    assert(bridge.web_parser.used == 0u && bridge.parser_owner[0] == '\0');
    assert(bridge.session_known && bridge.current_session_id == SESSION_B);
    assert(bridge.forwarded_commands == 2u);

    ewok_bridge_set_wifi(&bridge, false);
    assert(ewok_bridge_get_state(&bridge) == EWOK_BRIDGE_WIFI_DOWN);
    ewok_parser_init(&parser);
    parsed_frame = false;
    for (length = 0; length < fixture.uart_length; ++length) {
        if (ewok_parser_feed(&parser, fixture.uart[length], &parsed)) {
            parsed_frame = true;
            break;
        }
    }
    assert(parsed_frame && parsed.payload[0] == EWOK_OP_DISARM && parsed.session_id == SESSION_B);
    length = fixture.uart_length;
    ewok_bridge_set_wifi(&bridge, true);
    assert(fixture.uart_length == length); /* reconnect does not replay or ARM */
    puts("EWOK ESP32 bridge tests passed");
    return 0;
}
