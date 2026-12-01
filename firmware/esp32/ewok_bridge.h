#ifndef EWOK_BRIDGE_H
#define EWOK_BRIDGE_H

#include "../protocol/ewok_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_BRIDGE_CLIENT_ID_MAX 31u

typedef enum {
    EWOK_BRIDGE_WIFI_DOWN,
    EWOK_BRIDGE_WIFI_UP_UART_DOWN,
    EWOK_BRIDGE_READY
} ewok_bridge_state_t;

typedef enum {
    EWOK_BRIDGE_OK,
    EWOK_BRIDGE_REJECTED_AUTH,
    EWOK_BRIDGE_REJECTED_FRAME,
    EWOK_BRIDGE_REJECTED_COMMAND,
    EWOK_BRIDGE_NOT_CONNECTED,
    EWOK_BRIDGE_UART_WRITE_FAILED
} ewok_bridge_result_t;

typedef struct {
    /* Platform adapter must authenticate/authorize the peer; no credentials live here. */
    bool (*authorize_peer)(void *context, const char *peer_id);
    /* Synchronous, bounded UART write. STOP is sent immediately and is never queued here. */
    bool (*uart_write)(void *context, const uint8_t *data, size_t length);
    /* Publish KL25 ACK/NACK/STATUS; this bridge never fabricates robot state. */
    void (*publish_frame)(void *context, const char *peer_id, const ewok_frame_t *frame);
    void (*state_changed)(void *context, ewok_bridge_state_t state);
} ewok_bridge_callbacks_t;

typedef struct {
    ewok_bridge_callbacks_t callbacks;
    void *context;
    bool wifi_up;
    bool uart_up;
    bool session_known;
    uint64_t current_session_id;
    char parser_owner[EWOK_BRIDGE_CLIENT_ID_MAX + 1u];
    ewok_parser_t web_parser;
    ewok_parser_t uart_parser;
    uint32_t forwarded_commands;
    uint32_t rejected_auth;
    uint32_t rejected_frames;
    uint32_t rejected_commands;
    uint32_t uart_failures;
} ewok_bridge_t;

void ewok_bridge_init(ewok_bridge_t *bridge, const ewok_bridge_callbacks_t *callbacks,
                      void *context);
void ewok_bridge_set_wifi(ewok_bridge_t *bridge, bool connected);
void ewok_bridge_set_uart(ewok_bridge_t *bridge, bool connected);
/* Platform adapter must call on authenticated WebSocket/session close, even if peer_id reuses. */
void ewok_bridge_peer_disconnected(ewok_bridge_t *bridge, const char *peer_id);
ewok_bridge_state_t ewok_bridge_get_state(const ewok_bridge_t *bridge);
/* Feed a WebSocket/binary transport chunk. It can contain partial or multiple UART frames. */
ewok_bridge_result_t ewok_bridge_web_bytes(ewok_bridge_t *bridge, const char *peer_id,
                                            const uint8_t *bytes, size_t length);
/* Feed UART receive bytes; only validated ACK/NACK/STATUS frames are reported to the app. */
void ewok_bridge_uart_bytes(ewok_bridge_t *bridge, const char *peer_id,
                            const uint8_t *bytes, size_t length);

#ifdef __cplusplus
}
#endif
#endif
