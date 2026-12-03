#include "ewok_auth.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : c - 'a' + 10; }
static void test_rfc4231_case1(void) {
    uint8_t key[20], tag[32], expected[32];
    const char *hex = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7";
    size_t i;
    memset(key, 0x0b, sizeof(key));
    for (i = 0; i < sizeof(expected); ++i)
        expected[i] = (uint8_t)((hexval(hex[i * 2]) << 4) | hexval(hex[i * 2 + 1]));
    ewok_hmac_sha256(key, sizeof(key), (const uint8_t *)"Hi There", 8u, tag);
    assert(ewok_auth_constant_time_equal(tag, expected, sizeof(tag)));
}
static void test_authenticated_session_replay(void) {
    uint8_t key[EWOK_AUTH_KEY_SIZE], challenge[EWOK_AUTH_CHALLENGE_SIZE];
    uint8_t next_challenge[EWOK_AUTH_CHALLENGE_SIZE];
    uint8_t proof[EWOK_AUTH_TAG_SIZE], tag[EWOK_AUTH_TAG_SIZE];
    ewok_auth_session_t session;
    ewok_authenticated_command_t command;
    memset(key, 0x3c, sizeof(key)); /* deterministic test fixture, not a product key */
    ewok_auth_derive_challenge(key, 0x12345678u, 42u, challenge);
    ewok_auth_derive_challenge(key, 0x12345678u, 43u, next_challenge);
    assert(!ewok_auth_constant_time_equal(challenge, next_challenge, sizeof(challenge)));
    ewok_auth_make_session_proof(key, 0x12345678u, 42u, challenge, proof);
    assert(ewok_auth_accept_session(key, 0x12345678u, 42u, challenge, proof, &session) == EWOK_AUTH_OK);
    memset(&command, 0, sizeof(command));
    command.type = 3u; command.device_id = 0x12345678u; command.epoch = 42u;
    memcpy(command.challenge, challenge, sizeof(challenge));
    command.sequence = 1u; command.payload_length = 2u; command.payload[0] = 0x11u; command.payload[1] = 0x22u;
    ewok_auth_sign_command(key, &command, tag);
    assert(ewok_auth_verify_command(key, &session, &command, tag) == EWOK_AUTH_OK);
    assert(ewok_auth_verify_command(key, &session, &command, tag) == EWOK_AUTH_REPLAY);
    command.sequence = 2u; ewok_auth_sign_command(key, &command, tag); tag[0] ^= 1u;
    assert(ewok_auth_verify_command(key, &session, &command, tag) == EWOK_AUTH_BAD_MAC);
    tag[0] ^= 1u;
    assert(ewok_auth_verify_command(key, &session, &command, tag) == EWOK_AUTH_OK);
    command.sequence = 3u; command.epoch++;
    ewok_auth_sign_command(key, &command, tag);
    assert(ewok_auth_verify_command(key, &session, &command, tag) == EWOK_AUTH_NO_SESSION);
    assert(ewok_auth_accept_session(key, 0x12345678u, 43u, challenge, proof, &session) == EWOK_AUTH_BAD_MAC);
    assert(!session.established);
}
int main(void) {
    test_rfc4231_case1();
    test_authenticated_session_replay();
    puts("EWOK command authentication tests passed");
    return 0;
}
