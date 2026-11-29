#ifndef EWOK_PROTOCOL_H
#define EWOK_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_PROTOCOL_VERSION 1u
#define EWOK_FRAME_SYNC_0 0xA5u
#define EWOK_FRAME_SYNC_1 0x5Au
#define EWOK_MAX_PAYLOAD 64u
#define EWOK_FRAME_OVERHEAD 10u
#define EWOK_MAX_FRAME_SIZE (EWOK_MAX_PAYLOAD + EWOK_FRAME_OVERHEAD)

typedef enum {
    EWOK_MSG_COMMAND = 0x10,
    EWOK_MSG_STATUS = 0x20,
    EWOK_MSG_ACK = 0x80,
    EWOK_MSG_NACK = 0x81
} ewok_message_type_t;

typedef enum {
    EWOK_OP_STOP = 0x01,
    EWOK_OP_DISARM = 0x02,
    EWOK_OP_ARM = 0x03,
    EWOK_OP_HEARTBEAT = 0x04,
    EWOK_OP_SET_JOINTS = 0x10,
    EWOK_OP_SET_EXPRESSION = 0x11,
    EWOK_OP_MOVE = 0x12
} ewok_operation_t;

typedef enum {
    EWOK_NACK_BAD_FRAME = 1,
    EWOK_NACK_BAD_VERSION = 2,
    EWOK_NACK_BAD_COMMAND = 3,
    EWOK_NACK_STALE_SEQUENCE = 4,
    EWOK_NACK_NOT_ARMED = 5,
    EWOK_NACK_NOT_CALIBRATED = 6,
    EWOK_NACK_INVALID_VALUE = 7
} ewok_nack_reason_t;

typedef struct {
    uint8_t version;
    uint8_t type;
    uint16_t sequence;
    uint16_t length;
    uint8_t payload[EWOK_MAX_PAYLOAD];
} ewok_frame_t;

typedef struct {
    uint8_t bytes[EWOK_MAX_FRAME_SIZE];
    size_t used;
    size_t expected;
    uint32_t crc_errors;
    uint32_t framing_errors;
} ewok_parser_t;

/* CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, refin/refout false, xorout 0. */
uint16_t ewok_crc16(const uint8_t *data, size_t length);
bool ewok_encode(const ewok_frame_t *frame, uint8_t *out, size_t capacity, size_t *written);
/* ACK echoes the request sequence with empty payload; NACK adds a one-byte reason. */
bool ewok_make_ack(const ewok_frame_t *request, ewok_frame_t *reply);
bool ewok_make_nack(const ewok_frame_t *request, uint8_t reason, ewok_frame_t *reply);
void ewok_parser_init(ewok_parser_t *parser);
/* Feed one byte; returns true exactly when a valid frame is produced. */
bool ewok_parser_feed(ewok_parser_t *parser, uint8_t byte, ewok_frame_t *out);

#ifdef __cplusplus
}
#endif
#endif
