#include "ewok_journal.h"

#include <string.h>

#define MAGIC 0x4A574B45u /* "EWKJ" in little endian */
#define FORMAT 2u
#define COMMIT 0xC04D17EDu
#define DATA_SIZE 76u
#define CRC_OFFSET 72u
#define COMMIT_OFFSET 76u

typedef struct {
    bool has_state;
    bool has_data;
    bool degraded;
    bool unknown_suspect;
    uint32_t max_suspect_revision;
    uint32_t generation;
    uint32_t max_generation;
    uint32_t revision;
    uint32_t next_slot;
    ewok_persistent_state_t latest;
} bank_info_t;

static uint32_t get_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint16_t get_u16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint64_t get_u64(const uint8_t *p) {
    return (uint64_t)get_u32(p) | ((uint64_t)get_u32(p + 4) << 32);
}

static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void put_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put_u64(uint8_t *p, uint64_t v) {
    put_u32(p, (uint32_t)v);
    put_u32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t crc32_ieee(const uint8_t *bytes, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    for (i = 0; i < length; ++i) {
        uint8_t bit;
        crc ^= bytes[i];
        for (bit = 0; bit < 8u; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return crc ^ 0xFFFFFFFFu;
}

static bool is_erased(const uint8_t *bytes, size_t size) {
    size_t i;
    for (i = 0; i < size; ++i)
        if (bytes[i] != 0xFFu) return false;
    return true;
}

static bool config_valid(const ewok_flash_ops_t *flash) {
    uint64_t end0, end1;
    if (flash == NULL || flash->read == NULL || flash->program == NULL ||
        flash->erase == NULL || flash->program_unit == 0u ||
        DATA_SIZE % flash->program_unit != 0u ||
        4u % flash->program_unit != 0u ||
        flash->bank_size < EWOK_JOURNAL_RECORD_SIZE)
        return false;
    end0 = (uint64_t)flash->bank_address[0] + flash->bank_size;
    end1 = (uint64_t)flash->bank_address[1] + flash->bank_size;
    if (end0 > 0x100000000ULL || end1 > 0x100000000ULL) return false;
    if ((uint64_t)flash->bank_address[0] < end1 &&
        (uint64_t)flash->bank_address[1] < end0)
        return false;
    return true;
}

static bool decode_payload(const uint8_t record[EWOK_JOURNAL_RECORD_SIZE],
                          uint32_t *generation, uint32_t *revision,
                          ewok_persistent_state_t *state) {
    size_t i;
    uint32_t flags;
    if (get_u32(record) != MAGIC || record[4] != FORMAT || record[5] != 0u ||
        record[6] != 0u || record[7] != 0u ||
        get_u32(record + CRC_OFFSET) != crc32_ieee(record, CRC_OFFSET))
        return false;
    *generation = get_u32(record + 8);
    *revision = get_u32(record + 12);
    state->revision = *revision;
    state->boot_epoch = get_u64(record + 16);
    flags = get_u32(record + 24);
    if (*generation == 0u || *revision == 0u || state->boot_epoch == 0u || flags > 1u)
        return false;
    state->calibration_valid = flags == 1u;
    state->servo_period_us = get_u32(record + 68u);
    for (i = 0; i < EWOK_JOURNAL_JOINTS; ++i) {
        state->min_cdeg[i] = (int16_t)((uint16_t)record[28u + i * 2u] |
                                      ((uint16_t)record[29u + i * 2u] << 8));
        state->max_cdeg[i] = (int16_t)((uint16_t)record[38u + i * 2u] |
                                      ((uint16_t)record[39u + i * 2u] << 8));
        state->pulse_min_us[i] = get_u16(record + 48u + i * 2u);
        state->pulse_max_us[i] = get_u16(record + 58u + i * 2u);
        if (state->calibration_valid &&
            (state->min_cdeg[i] >= state->max_cdeg[i] ||
             state->pulse_min_us[i] == 0u ||
             state->pulse_min_us[i] >= state->pulse_max_us[i] ||
             state->pulse_max_us[i] >= state->servo_period_us))
            return false;
    }
    if (state->calibration_valid && state->servo_period_us == 0u) return false;
    return true;
}

static bool same_state(const ewok_persistent_state_t *a,
                       const ewok_persistent_state_t *b) {
    size_t i;
    if (a->boot_epoch != b->boot_epoch ||
        a->calibration_valid != b->calibration_valid)
        return false;
    if (!a->calibration_valid) return true;
    for (i = 0; i < EWOK_JOURNAL_JOINTS; ++i)
        if (a->min_cdeg[i] != b->min_cdeg[i] ||
            a->max_cdeg[i] != b->max_cdeg[i] ||
            a->pulse_min_us[i] != b->pulse_min_us[i] ||
            a->pulse_max_us[i] != b->pulse_max_us[i])
            return false;
    return a->servo_period_us == b->servo_period_us;
}

static ewok_journal_status_t scan_bank(const ewok_flash_ops_t *flash, unsigned bank,
                                       bank_info_t *info) {
    uint8_t record[EWOK_JOURNAL_RECORD_SIZE];
    uint32_t slots = flash->bank_size / EWOK_JOURNAL_RECORD_SIZE;
    uint32_t slot;
    memset(info, 0, sizeof(*info));
    info->next_slot = 0u;
    for (slot = 0; slot < slots; ++slot) {
        uint32_t address = flash->bank_address[bank] +
                           slot * EWOK_JOURNAL_RECORD_SIZE;
        uint32_t generation, revision, marker;
        ewok_persistent_state_t state;
        if (!flash->read(flash->context, address, record, sizeof(record)))
            return EWOK_JOURNAL_IO_ERROR;
        if (is_erased(record, sizeof(record))) {
            if (!info->has_data) info->next_slot = slot;
            continue;
        }
        info->has_data = true;
        info->next_slot = slot + 1u;
        marker = get_u32(record + COMMIT_OFFSET);
        if (marker == 0xFFFFFFFFu) {
            /* A torn data write is uncommitted: its epoch/calibration was never
             * returned to the caller. Keep the slot abandoned, then continue. */
            continue;
        }
        generation = get_u32(record + 8);
        revision = get_u32(record + 12);
        if (marker != COMMIT &&
            decode_payload(record, &generation, &revision, &state)) {
            /* A valid payload with an incomplete marker is not committed. A
             * transaction only becomes visible after both replicas validate;
             * if power failed here, no epoch/calibration was returned. */
            continue;
        }
        if (marker != COMMIT ||
            !decode_payload(record, &generation, &revision, &state)) {
            info->degraded = true;
            if (revision == 0xFFFFFFFFu) info->unknown_suspect = true;
            else if (revision > info->max_suspect_revision)
                info->max_suspect_revision = revision;
            continue;
        }
        if (!info->has_state) {
            info->has_state = true;
            info->generation = generation;
            info->revision = revision;
            info->latest = state;
        } else {
            if (generation != info->generation || revision <= info->revision)
                info->degraded = true;
            else {
                info->revision = revision;
                info->latest = state;
            }
        }
        if (generation > info->max_generation) info->max_generation = generation;
    }
    return EWOK_JOURNAL_OK;
}

static ewok_journal_status_t scan(const ewok_flash_ops_t *flash,
                                  bank_info_t banks[2],
                                  ewok_persistent_state_t *latest,
                                  unsigned *latest_bank,
                                  uint32_t *max_generation) {
    ewok_journal_status_t status;
    bool found = false;
    unsigned i;
    *max_generation = 0u;
    for (i = 0; i < 2u; ++i) {
        status = scan_bank(flash, i, &banks[i]);
        if (status != EWOK_JOURNAL_OK) return status;
        if (banks[i].max_generation > *max_generation)
            *max_generation = banks[i].max_generation;
        if (!banks[i].has_state) continue;
        if (!found || banks[i].revision > latest->revision) {
            *latest = banks[i].latest;
            *latest_bank = i;
            found = true;
        } else if (banks[i].revision == latest->revision &&
                   !same_state(&banks[i].latest, latest)) {
            return EWOK_JOURNAL_CONFLICT;
        }
    }
    if (!found) {
        if (banks[0].has_data || banks[1].has_data)
            return EWOK_JOURNAL_CORRUPT;
        return EWOK_JOURNAL_NOT_INITIALIZED;
    }
    /* A complete replica is sufficient to recover an interrupted write or a
     * torn erase of the other bank. Mutating calls repair both copies before
     * returning success; load() reports DEGRADED while copies disagree. */
    return EWOK_JOURNAL_OK;
}

static void encode_record(uint8_t record[EWOK_JOURNAL_RECORD_SIZE],
                          uint32_t generation,
                          const ewok_persistent_state_t *state) {
    size_t i;
    memset(record, 0xFF, EWOK_JOURNAL_RECORD_SIZE);
    put_u32(record, MAGIC);
    record[4] = FORMAT;
    record[5] = 0u;
    record[6] = 0u;
    record[7] = 0u;
    put_u32(record + 8, generation);
    put_u32(record + 12, state->revision);
    put_u64(record + 16, state->boot_epoch);
    put_u32(record + 24, state->calibration_valid ? 1u : 0u);
    for (i = 0; i < EWOK_JOURNAL_JOINTS; ++i) {
        uint16_t min_v = (uint16_t)state->min_cdeg[i];
        uint16_t max_v = (uint16_t)state->max_cdeg[i];
        record[28u + i * 2u] = (uint8_t)min_v;
        record[29u + i * 2u] = (uint8_t)(min_v >> 8);
        record[38u + i * 2u] = (uint8_t)max_v;
        record[39u + i * 2u] = (uint8_t)(max_v >> 8);
        put_u16(record + 48u + i * 2u, state->pulse_min_us[i]);
        put_u16(record + 58u + i * 2u, state->pulse_max_us[i]);
    }
    put_u32(record + 68u, state->servo_period_us);
    put_u32(record + CRC_OFFSET, crc32_ieee(record, CRC_OFFSET));
    put_u32(record + COMMIT_OFFSET, COMMIT);
}

static ewok_journal_status_t write_bank(const ewok_flash_ops_t *flash, unsigned bank,
                                       const bank_info_t *info,
                                       uint32_t next_generation,
                                       const ewok_persistent_state_t *state) {
    uint32_t slots = flash->bank_size / EWOK_JOURNAL_RECORD_SIZE;
    uint32_t slot = info->next_slot;
    uint32_t generation = info->generation;
    uint8_t record[EWOK_JOURNAL_RECORD_SIZE];
    uint8_t verify[EWOK_JOURNAL_RECORD_SIZE];
    uint32_t address;
    if (slot >= slots || info->degraded ||
        (!info->has_state && info->has_data)) {
        if (!flash->erase(flash->context, flash->bank_address[bank], flash->bank_size))
            return EWOK_JOURNAL_IO_ERROR;
        slot = 0u;
        generation = next_generation;
    }
    if (generation == 0u) generation = next_generation;
    encode_record(record, generation, state);
    address = flash->bank_address[bank] + slot * EWOK_JOURNAL_RECORD_SIZE;
    if (!flash->program(flash->context, address, record, DATA_SIZE))
        return EWOK_JOURNAL_IO_ERROR;
    if (!flash->program(flash->context, address + COMMIT_OFFSET,
                        record + COMMIT_OFFSET, 4u))
        return EWOK_JOURNAL_IO_ERROR;
    if (!flash->read(flash->context, address, verify, sizeof(verify)))
        return EWOK_JOURNAL_IO_ERROR;
    {
        uint32_t g, r;
        ewok_persistent_state_t readback;
        if (get_u32(verify + COMMIT_OFFSET) != COMMIT ||
            !decode_payload(verify, &g, &r, &readback) ||
            g != generation || r != state->revision ||
            !same_state(&readback, state))
            return EWOK_JOURNAL_CORRUPT;
    }
    return EWOK_JOURNAL_OK;
}

static ewok_journal_status_t write_replicated(
    const ewok_flash_ops_t *flash, const ewok_persistent_state_t *next) {
    bank_info_t banks[2];
    ewok_persistent_state_t current;
    uint32_t max_generation;
    unsigned latest_bank = 0u;
    unsigned first, second;
    ewok_journal_status_t status = scan(flash, banks, &current, &latest_bank,
                                        &max_generation);
    if (status != EWOK_JOURNAL_OK && status != EWOK_JOURNAL_NOT_INITIALIZED)
        return status;
    if (status == EWOK_JOURNAL_NOT_INITIALIZED) {
        memset(banks, 0, sizeof(banks));
        max_generation = 0u;
    }
    if (max_generation == UINT32_MAX) return EWOK_JOURNAL_EXHAUSTED;
    if (banks[0].revision < banks[1].revision) first = 0u;
    else if (banks[1].revision < banks[0].revision) first = 1u;
    else first = next->revision & 1u;
    second = first ^ 1u;
    status = write_bank(flash, first, &banks[first], max_generation + 1u, next);
    if (status != EWOK_JOURNAL_OK) return status;
    status = write_bank(flash, second, &banks[second], max_generation + 1u, next);
    if (status != EWOK_JOURNAL_OK) return status;
    return EWOK_JOURNAL_OK;
}

ewok_journal_status_t ewok_journal_load(const ewok_flash_ops_t *flash,
                                        ewok_persistent_state_t *state) {
    bank_info_t banks[2];
    uint32_t max_generation;
    unsigned latest_bank = 0u;
    ewok_journal_status_t status;
    if (!config_valid(flash) || state == NULL) return EWOK_JOURNAL_INVALID_ARGUMENT;
    memset(state, 0, sizeof(*state));
    status = scan(flash, banks, state, &latest_bank, &max_generation);
    if (status != EWOK_JOURNAL_OK) return status;
    if (!banks[0].has_state || !banks[1].has_state ||
        banks[0].revision != state->revision ||
        banks[1].revision != state->revision ||
        !same_state(&banks[0].latest, state) ||
        !same_state(&banks[1].latest, state))
        return EWOK_JOURNAL_DEGRADED;
    return EWOK_JOURNAL_OK;
}

ewok_journal_status_t ewok_journal_format_blank(const ewok_flash_ops_t *flash,
                                                uint64_t initial_epoch) {
    uint8_t buffer[64];
    ewok_persistent_state_t initial;
    unsigned bank;
    uint32_t offset;
    if (!config_valid(flash) || initial_epoch == 0u)
        return EWOK_JOURNAL_INVALID_ARGUMENT;
    for (bank = 0; bank < 2u; ++bank) {
        for (offset = 0; offset < flash->bank_size; offset += sizeof(buffer)) {
            size_t chunk = flash->bank_size - offset;
            if (chunk > sizeof(buffer)) chunk = sizeof(buffer);
            if (!flash->read(flash->context, flash->bank_address[bank] + offset,
                             buffer, chunk))
                return EWOK_JOURNAL_IO_ERROR;
            if (!is_erased(buffer, chunk)) return EWOK_JOURNAL_CORRUPT;
        }
    }
    memset(&initial, 0, sizeof(initial));
    initial.boot_epoch = initial_epoch;
    initial.revision = 1u;
    return write_replicated(flash, &initial);
}

ewok_journal_status_t ewok_journal_advance_epoch(const ewok_flash_ops_t *flash,
                                                 ewok_persistent_state_t *state) {
    ewok_persistent_state_t current;
    bank_info_t banks[2];
    uint32_t max_generation;
    unsigned latest_bank = 0u;
    ewok_journal_status_t status;
    if (!config_valid(flash) || state == NULL) return EWOK_JOURNAL_INVALID_ARGUMENT;
    status = scan(flash, banks, &current, &latest_bank, &max_generation);
    if (status != EWOK_JOURNAL_OK) return status;
    if (current.boot_epoch == UINT64_MAX || current.revision == UINT32_MAX)
        return EWOK_JOURNAL_EXHAUSTED;
    ++current.boot_epoch;
    ++current.revision;
    status = write_replicated(flash, &current);
    if (status == EWOK_JOURNAL_OK) *state = current;
    return status;
}

ewok_journal_status_t ewok_journal_store_calibration(
    const ewok_flash_ops_t *flash,
    const int16_t min_cdeg[EWOK_JOURNAL_JOINTS],
    const int16_t max_cdeg[EWOK_JOURNAL_JOINTS],
    const uint16_t pulse_min_us[EWOK_JOURNAL_JOINTS],
    const uint16_t pulse_max_us[EWOK_JOURNAL_JOINTS],
    uint32_t servo_period_us,
    ewok_persistent_state_t *state) {
    ewok_persistent_state_t current;
    bank_info_t banks[2];
    uint32_t max_generation;
    unsigned latest_bank = 0u;
    ewok_journal_status_t status;
    size_t i;
    if (!config_valid(flash) || state == NULL || min_cdeg == NULL || max_cdeg == NULL ||
        pulse_min_us == NULL || pulse_max_us == NULL || servo_period_us == 0u)
        return EWOK_JOURNAL_INVALID_ARGUMENT;
    for (i = 0; i < EWOK_JOURNAL_JOINTS; ++i)
        if (min_cdeg[i] >= max_cdeg[i] || pulse_min_us[i] == 0u ||
            pulse_min_us[i] >= pulse_max_us[i] || pulse_max_us[i] >= servo_period_us)
            return EWOK_JOURNAL_INVALID_ARGUMENT;
    status = scan(flash, banks, &current, &latest_bank, &max_generation);
    if (status != EWOK_JOURNAL_OK) return status;
    if (current.revision == UINT32_MAX) return EWOK_JOURNAL_EXHAUSTED;
    current.calibration_valid = true;
    memcpy(current.min_cdeg, min_cdeg, sizeof(current.min_cdeg));
    memcpy(current.max_cdeg, max_cdeg, sizeof(current.max_cdeg));
    memcpy(current.pulse_min_us, pulse_min_us, sizeof(current.pulse_min_us));
    memcpy(current.pulse_max_us, pulse_max_us, sizeof(current.pulse_max_us));
    current.servo_period_us = servo_period_us;
    ++current.revision;
    status = write_replicated(flash, &current);
    if (status == EWOK_JOURNAL_OK) *state = current;
    return status;
}

ewok_journal_status_t ewok_journal_clear_calibration(
    const ewok_flash_ops_t *flash, ewok_persistent_state_t *state) {
    ewok_persistent_state_t current;
    bank_info_t banks[2];
    uint32_t max_generation;
    unsigned latest_bank = 0u;
    ewok_journal_status_t status;
    if (!config_valid(flash) || state == NULL) return EWOK_JOURNAL_INVALID_ARGUMENT;
    status = scan(flash, banks, &current, &latest_bank, &max_generation);
    if (status != EWOK_JOURNAL_OK) return status;
    if (current.revision == UINT32_MAX) return EWOK_JOURNAL_EXHAUSTED;
    current.calibration_valid = false;
    memset(current.min_cdeg, 0, sizeof(current.min_cdeg));
    memset(current.max_cdeg, 0, sizeof(current.max_cdeg));
    memset(current.pulse_min_us, 0, sizeof(current.pulse_min_us));
    memset(current.pulse_max_us, 0, sizeof(current.pulse_max_us));
    current.servo_period_us = 0u;
    ++current.revision;
    status = write_replicated(flash, &current);
    if (status == EWOK_JOURNAL_OK) *state = current;
    return status;
}
