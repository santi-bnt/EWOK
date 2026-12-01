#include "ewok_bridge.h"

#include <string.h>

static ewok_bridge_state_t current_state(const ewok_bridge_t *bridge) {
    if (!bridge->wifi_up) return EWOK_BRIDGE_WIFI_DOWN;
    return bridge->uart_up ? EWOK_BRIDGE_READY : EWOK_BRIDGE_WIFI_UP_UART_DOWN;
}

static bool peer_id_valid(const char *peer_id);
static bool same_owner(const ewok_bridge_t *bridge, const char *peer_id);

static void notify_state(ewok_bridge_t *bridge, ewok_bridge_state_t before) {
    ewok_bridge_state_t after = current_state(bridge);
    if (after != before && bridge->callbacks.state_changed != NULL)
        bridge->callbacks.state_changed(bridge->context, after);
}

void ewok_bridge_init(ewok_bridge_t *bridge, const ewok_bridge_callbacks_t *callbacks,
                      void *context) {
    if (bridge == NULL) return;
    memset(bridge, 0, sizeof(*bridge));
    if (callbacks != NULL) bridge->callbacks = *callbacks;
    bridge->context = context;
    ewok_parser_init(&bridge->web_parser);
    ewok_parser_init(&bridge->uart_parser);
}

void ewok_bridge_set_wifi(ewok_bridge_t *bridge, bool connected) {
    ewok_bridge_state_t before;
    if (bridge == NULL) return;
    before = current_state(bridge);
    if (!connected && bridge->wifi_up && bridge->uart_up && bridge->session_known &&
        bridge->callbacks.uart_write != NULL) {
        ewok_frame_t frame;
        uint8_t wire[EWOK_MAX_FRAME_SIZE];
        size_t written = 0u;
        memset(&frame, 0, sizeof(frame));
        frame.version = EWOK_PROTOCOL_VERSION;
        frame.type = EWOK_MSG_COMMAND;
        frame.session_id = bridge->current_session_id;
        frame.length = 1u;
        frame.payload[0] = EWOK_OP_DISARM;
        if (ewok_encode(&frame, wire, sizeof(wire), &written) &&
            !bridge->callbacks.uart_write(bridge->context, wire, written))
            ++bridge->uart_failures;
    }
    bridge->wifi_up = connected;
    if (!connected) {
        bridge->parser_owner[0] = '\0';
        ewok_parser_init(&bridge->web_parser);
        ewok_parser_init(&bridge->uart_parser);
    }
    notify_state(bridge, before);
}

void ewok_bridge_peer_disconnected(ewok_bridge_t *bridge, const char *peer_id) {
    if (bridge == NULL || !peer_id_valid(peer_id)) return;
    if (same_owner(bridge, peer_id)) {
        ewok_parser_init(&bridge->web_parser);
        bridge->parser_owner[0] = '\0';
    }
}

void ewok_bridge_set_uart(ewok_bridge_t *bridge, bool connected) {
    ewok_bridge_state_t before;
    if (bridge == NULL) return;
    before = current_state(bridge);
    bridge->uart_up = connected;
    if (!connected) {
        ewok_parser_init(&bridge->uart_parser);
        ewok_parser_init(&bridge->web_parser);
        bridge->parser_owner[0] = '\0';
        bridge->session_known = false;
        bridge->current_session_id = 0u;
    }
    notify_state(bridge, before);
}

ewok_bridge_state_t ewok_bridge_get_state(const ewok_bridge_t *bridge) {
    return bridge == NULL ? EWOK_BRIDGE_WIFI_DOWN : current_state(bridge);
}

static bool allowed_command(const ewok_frame_t *frame) {
    uint8_t op;
    if (frame->version != EWOK_PROTOCOL_VERSION || frame->type != EWOK_MSG_COMMAND ||
        frame->length < 1u) return false;
    op = frame->payload[0];
    switch (op) {
    case EWOK_OP_STOP:
    case EWOK_OP_DISARM:
    case EWOK_OP_ARM:
    case EWOK_OP_HEARTBEAT:
        return frame->length == 1u;
    case EWOK_OP_SET_JOINTS:
        return frame->length == 1u + 5u * 2u;
    case EWOK_OP_SET_EXPRESSION:
        return frame->length == 2u && frame->payload[1] <= 8u;
    case EWOK_OP_MOVE:
        return frame->length == 2u && frame->payload[1] <= 5u;
    default:
        return false;
    }
}

static bool peer_id_valid(const char *peer_id) {
    size_t n;
    if (peer_id == NULL || peer_id[0] == '\0') return false;
    n = strlen(peer_id);
    return n <= EWOK_BRIDGE_CLIENT_ID_MAX;
}

static bool authorize(ewok_bridge_t *bridge, const char *peer_id) {
    return peer_id_valid(peer_id) && bridge->callbacks.authorize_peer != NULL &&
           bridge->callbacks.authorize_peer(bridge->context, peer_id);
}

static bool same_owner(const ewok_bridge_t *bridge, const char *peer_id) {
    return bridge->parser_owner[0] != '\0' && strcmp(bridge->parser_owner, peer_id) == 0;
}

ewok_bridge_result_t ewok_bridge_web_bytes(ewok_bridge_t *bridge, const char *peer_id,
                                            const uint8_t *bytes, size_t length) {
    size_t i;
    ewok_frame_t frame;
    uint8_t wire[EWOK_MAX_FRAME_SIZE];
    size_t wire_length;
    uint32_t crc_before;
    uint32_t framing_before;
    if (bridge == NULL || (bytes == NULL && length != 0u)) return EWOK_BRIDGE_REJECTED_FRAME;
    if (!authorize(bridge, peer_id)) {
        ++bridge->rejected_auth;
        ewok_parser_init(&bridge->web_parser);
        bridge->parser_owner[0] = '\0';
        return EWOK_BRIDGE_REJECTED_AUTH;
    }
    if (!bridge->wifi_up || !bridge->uart_up || bridge->callbacks.uart_write == NULL)
        return EWOK_BRIDGE_NOT_CONNECTED;

    /* A partial frame is bound to one authorized peer; interleaving clients resets it. */
    if (!same_owner(bridge, peer_id)) {
        ewok_parser_init(&bridge->web_parser);
        (void)strncpy(bridge->parser_owner, peer_id, EWOK_BRIDGE_CLIENT_ID_MAX);
        bridge->parser_owner[EWOK_BRIDGE_CLIENT_ID_MAX] = '\0';
    }

    crc_before = bridge->web_parser.crc_errors;
    framing_before = bridge->web_parser.framing_errors;

    for (i = 0; i < length; ++i) {
        if (ewok_parser_feed(&bridge->web_parser, bytes[i], &frame)) {
            if (!allowed_command(&frame)) {
                ++bridge->rejected_commands;
                return EWOK_BRIDGE_REJECTED_COMMAND;
            }
            /* No software queue: a STOP frame follows this same immediate path. */
            if (!ewok_encode(&frame, wire, sizeof(wire), &wire_length) ||
                !bridge->callbacks.uart_write(bridge->context, wire, wire_length)) {
                ++bridge->uart_failures;
                return EWOK_BRIDGE_UART_WRITE_FAILED;
            }
            ++bridge->forwarded_commands;
        }
    }
    if (bridge->web_parser.crc_errors != crc_before ||
        bridge->web_parser.framing_errors != framing_before) {
        ++bridge->rejected_frames;
        return EWOK_BRIDGE_REJECTED_FRAME;
    }
    return EWOK_BRIDGE_OK;
}

void ewok_bridge_uart_bytes(ewok_bridge_t *bridge, const char *peer_id,
                            const uint8_t *bytes, size_t length) {
    size_t i;
    ewok_frame_t frame;
    if (bridge == NULL || bytes == NULL || !bridge->uart_up) return;
    for (i = 0; i < length; ++i) {
        if (ewok_parser_feed(&bridge->uart_parser, bytes[i], &frame) &&
            (frame.version == EWOK_PROTOCOL_VERSION) &&
            (frame.type == EWOK_MSG_ACK || frame.type == EWOK_MSG_NACK || frame.type == EWOK_MSG_STATUS)) {
            /* Epochs are monotonic; never roll the cache back on a delayed old ACK. */
            if (frame.type == EWOK_MSG_STATUS && frame.session_id == 0u) {
                bridge->session_known = false;
                bridge->current_session_id = 0u;
            } else if (frame.session_id != 0u &&
                       (!bridge->session_known || frame.session_id >= bridge->current_session_id)) {
                bridge->session_known = true;
                bridge->current_session_id = frame.session_id;
            }
            if (bridge->wifi_up && authorize(bridge, peer_id) &&
                bridge->callbacks.publish_frame != NULL) {
                bridge->callbacks.publish_frame(bridge->context, peer_id, &frame);
            }
        }
    }
}
