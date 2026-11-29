#include "ewok_protocol.h"

#include <string.h>

uint16_t ewok_crc16(const uint8_t *data, size_t length) {
    uint16_t crc = 0xFFFFu;
    size_t i;
    for (i = 0; i < length; ++i) {
        uint8_t bit;
        crc ^= (uint16_t)data[i] << 8;
        for (bit = 0; bit < 8u; ++bit) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

bool ewok_encode(const ewok_frame_t *frame, uint8_t *out, size_t capacity, size_t *written) {
    size_t i;
    size_t total;
    uint16_t crc;
    if (frame == NULL || out == NULL || written == NULL || frame->length > EWOK_MAX_PAYLOAD) return false;
    total = EWOK_FRAME_OVERHEAD + frame->length;
    if (capacity < total) return false;
    out[0] = EWOK_FRAME_SYNC_0;
    out[1] = EWOK_FRAME_SYNC_1;
    out[2] = frame->version;
    out[3] = frame->type;
    out[4] = (uint8_t)(frame->sequence & 0xFFu);
    out[5] = (uint8_t)(frame->sequence >> 8);
    out[6] = (uint8_t)(frame->length & 0xFFu);
    out[7] = (uint8_t)(frame->length >> 8);
    for (i = 0; i < frame->length; ++i) out[8u + i] = frame->payload[i];
    crc = ewok_crc16(&out[2], 6u + frame->length);
    out[8u + frame->length] = (uint8_t)(crc & 0xFFu);
    out[9u + frame->length] = (uint8_t)(crc >> 8);
    *written = total;
    return true;
}

bool ewok_make_ack(const ewok_frame_t *request, ewok_frame_t *reply) {
    if (request == NULL || reply == NULL) return false;
    memset(reply, 0, sizeof(*reply));
    reply->version = EWOK_PROTOCOL_VERSION;
    reply->type = EWOK_MSG_ACK;
    reply->sequence = request->sequence;
    return true;
}

bool ewok_make_nack(const ewok_frame_t *request, uint8_t reason, ewok_frame_t *reply) {
    if (request == NULL || reply == NULL) return false;
    memset(reply, 0, sizeof(*reply));
    reply->version = EWOK_PROTOCOL_VERSION;
    reply->type = EWOK_MSG_NACK;
    reply->sequence = request->sequence;
    reply->length = 1u;
    reply->payload[0] = reason;
    return true;
}

void ewok_parser_init(ewok_parser_t *parser) {
    if (parser != NULL) memset(parser, 0, sizeof(*parser));
}

static void parser_resync(ewok_parser_t *parser) {
    size_t i;
    for (i = 1u; i + 1u < parser->used; ++i) {
        if (parser->bytes[i] == EWOK_FRAME_SYNC_0 && parser->bytes[i + 1u] == EWOK_FRAME_SYNC_1) break;
    }
    if (i + 1u < parser->used) {
        memmove(parser->bytes, &parser->bytes[i], parser->used - i);
        parser->used -= i;
    } else if (parser->used > 0u && parser->bytes[parser->used - 1u] == EWOK_FRAME_SYNC_0) {
        parser->bytes[0] = EWOK_FRAME_SYNC_0;
        parser->used = 1u;
    } else {
        parser->used = 0u;
    }
    parser->expected = 0u;
}

bool ewok_parser_feed(ewok_parser_t *parser, uint8_t byte, ewok_frame_t *out) {
    uint16_t payload_length;
    uint16_t expected_crc;
    uint16_t actual_crc;
    size_t i;
    if (parser == NULL || out == NULL) return false;
    if (parser->used >= sizeof(parser->bytes)) {
        ++parser->framing_errors;
        parser->used = 0u;
        parser->expected = 0u;
    }
    parser->bytes[parser->used++] = byte;

    /* Find the two-byte sync prefix without losing a possible overlapping A5. */
    while (parser->used >= 2u &&
           !(parser->bytes[0] == EWOK_FRAME_SYNC_0 && parser->bytes[1] == EWOK_FRAME_SYNC_1)) {
        memmove(parser->bytes, &parser->bytes[1], --parser->used);
        ++parser->framing_errors;
    }
    if (parser->used < 8u) return false;
    payload_length = (uint16_t)(parser->bytes[6] | ((uint16_t)parser->bytes[7] << 8));
    if (payload_length > EWOK_MAX_PAYLOAD) {
        ++parser->framing_errors;
        parser_resync(parser);
        return false;
    }
    parser->expected = EWOK_FRAME_OVERHEAD + payload_length;
    if (parser->used < parser->expected) return false;

    expected_crc = (uint16_t)(parser->bytes[8u + payload_length] |
                              ((uint16_t)parser->bytes[9u + payload_length] << 8));
    actual_crc = ewok_crc16(&parser->bytes[2], 6u + payload_length);
    if (actual_crc != expected_crc) {
        ++parser->crc_errors;
        parser_resync(parser);
        return false;
    }

    out->version = parser->bytes[2];
    out->type = parser->bytes[3];
    out->sequence = (uint16_t)(parser->bytes[4] | ((uint16_t)parser->bytes[5] << 8));
    out->length = payload_length;
    for (i = 0; i < payload_length; ++i) out->payload[i] = parser->bytes[8u + i];
    parser->used = 0u;
    parser->expected = 0u;
    return true;
}
