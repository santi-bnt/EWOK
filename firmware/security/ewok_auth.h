#ifndef EWOK_AUTH_H
#define EWOK_AUTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_AUTH_KEY_SIZE 32u
#define EWOK_AUTH_TAG_SIZE 32u
#define EWOK_AUTH_CHALLENGE_SIZE 16u
#define EWOK_AUTH_MAX_PAYLOAD 64u
#define EWOK_AUTH_PROTOCOL_VERSION 2u

typedef enum {
    EWOK_AUTH_OK = 0,
    EWOK_AUTH_INVALID_ARGUMENT,
    EWOK_AUTH_BAD_MAC,
    EWOK_AUTH_REPLAY,
    EWOK_AUTH_NO_SESSION,
    EWOK_AUTH_EXHAUSTED
} ewok_auth_status_t;

typedef struct {
    uint8_t type;
    uint32_t device_id;
    uint64_t epoch;
    uint8_t challenge[EWOK_AUTH_CHALLENGE_SIZE];
    uint32_t sequence;
    uint16_t payload_length;
    uint8_t payload[EWOK_AUTH_MAX_PAYLOAD];
} ewok_authenticated_command_t;

typedef struct {
    bool established;
    uint32_t device_id;
    uint64_t epoch;
    uint8_t challenge[EWOK_AUTH_CHALLENGE_SIZE];
    uint32_t last_sequence;
} ewok_auth_session_t;

/* SHA-256 HMAC primitives. Keys are provisioned inputs; there is no default key. */
void ewok_hmac_sha256(const uint8_t *key, size_t key_length,
                      const uint8_t *message, size_t message_length,
                      uint8_t tag[EWOK_AUTH_TAG_SIZE]);
bool ewok_auth_constant_time_equal(const uint8_t *a, const uint8_t *b, size_t size);

/* KL25 creates a fresh unpredictable challenge after each boot and sends it with
 * device_id+epoch. Proof authenticates that challenge; ESP32 relays it unchanged. */
void ewok_auth_make_session_proof(const uint8_t key[EWOK_AUTH_KEY_SIZE],
                                  uint32_t device_id, uint64_t epoch,
                                  const uint8_t challenge[EWOK_AUTH_CHALLENGE_SIZE],
                                  uint8_t tag[EWOK_AUTH_TAG_SIZE]);
/* Deterministic unique challenge derived from the provisioned key and the
 * already-committed persistent epoch. This avoids pretending KL25 has a TRNG. */
void ewok_auth_derive_challenge(const uint8_t key[EWOK_AUTH_KEY_SIZE],
                                uint32_t device_id, uint64_t epoch,
                                uint8_t challenge[EWOK_AUTH_CHALLENGE_SIZE]);
ewok_auth_status_t ewok_auth_accept_session(
    const uint8_t key[EWOK_AUTH_KEY_SIZE], uint32_t device_id, uint64_t epoch,
    const uint8_t challenge[EWOK_AUTH_CHALLENGE_SIZE],
    const uint8_t proof[EWOK_AUTH_TAG_SIZE], ewok_auth_session_t *session);

/* Canonical little-endian message is version,type,device_id,epoch,challenge,
 * sequence,length,payload. MAC covers every byte and is checked before replay
 * state changes. Call only after a fresh authenticated session. */
void ewok_auth_sign_command(const uint8_t key[EWOK_AUTH_KEY_SIZE],
                            const ewok_authenticated_command_t *command,
                            uint8_t tag[EWOK_AUTH_TAG_SIZE]);
ewok_auth_status_t ewok_auth_verify_command(
    const uint8_t key[EWOK_AUTH_KEY_SIZE], ewok_auth_session_t *session,
    const ewok_authenticated_command_t *command,
    const uint8_t tag[EWOK_AUTH_TAG_SIZE]);

#ifdef __cplusplus
}
#endif
#endif
