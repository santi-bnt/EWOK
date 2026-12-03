#include "ewok_journal.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define BANK_SIZE 1024u
#define FLASH_SIZE (BANK_SIZE * 2u)

typedef struct {
    uint8_t bytes[FLASH_SIZE];
    int fail_program_call;
    size_t program_prefix;
    bool fail_erase;
    size_t erase_prefix;
    int program_calls;
} fake_flash_t;

static bool fake_read(void *context, uint32_t address, void *destination, size_t size) {
    fake_flash_t *flash = (fake_flash_t *)context;
    if ((uint64_t)address + size > FLASH_SIZE) return false;
    memcpy(destination, flash->bytes + address, size);
    return true;
}

static bool fake_program(void *context, uint32_t address, const void *source, size_t size) {
    fake_flash_t *flash = (fake_flash_t *)context;
    const uint8_t *src = (const uint8_t *)source;
    size_t i, count = size;
    int call = flash->program_calls++;
    bool fail = call == flash->fail_program_call;
    if ((uint64_t)address + size > FLASH_SIZE || address % 4u != 0u || size % 4u != 0u)
        return false;
    if (fail && flash->program_prefix < count) count = flash->program_prefix;
    for (i = 0; i < count; ++i) {
        if ((flash->bytes[address + i] & src[i]) != src[i]) return false;
        flash->bytes[address + i] &= src[i];
    }
    return !fail;
}

static bool fake_erase(void *context, uint32_t address, size_t size) {
    fake_flash_t *flash = (fake_flash_t *)context;
    size_t count = size;
    if ((uint64_t)address + size > FLASH_SIZE) return false;
    if (flash->fail_erase && flash->erase_prefix < count) count = flash->erase_prefix;
    memset(flash->bytes + address, 0xFF, count);
    if (flash->fail_erase) {
        flash->fail_erase = false;
        return false;
    }
    return true;
}

static void fake_init(fake_flash_t *raw) {
    memset(raw, 0, sizeof(*raw));
    memset(raw->bytes, 0xFF, sizeof(raw->bytes));
    raw->fail_program_call = -1;
}

static ewok_flash_ops_t ops_for(fake_flash_t *raw) {
    ewok_flash_ops_t ops;
    ops.read = fake_read;
    ops.program = fake_program;
    ops.erase = fake_erase;
    ops.context = raw;
    ops.bank_address[0] = 0u;
    ops.bank_address[1] = BANK_SIZE;
    ops.bank_size = BANK_SIZE;
    ops.program_unit = 4u;
    return ops;
}

static ewok_persistent_state_t format(fake_flash_t *raw, uint64_t epoch) {
    ewok_flash_ops_t ops = ops_for(raw);
    ewok_persistent_state_t state;
    assert(ewok_journal_format_blank(&ops, epoch) == EWOK_JOURNAL_OK);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == epoch);
    assert(!state.calibration_valid);
    return state;
}

static void test_blank_and_format(void) {
    fake_flash_t flash;
    ewok_flash_ops_t ops;
    ewok_persistent_state_t state;
    fake_init(&flash);
    ops = ops_for(&flash);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_NOT_INITIALIZED);
    assert(ewok_journal_format_blank(&ops, 0u) == EWOK_JOURNAL_INVALID_ARGUMENT);
    (void)format(&flash, 12u);
    assert(ewok_journal_format_blank(&ops, 13u) == EWOK_JOURNAL_CORRUPT);
}

static void test_calibration_roundtrip(void) {
    fake_flash_t flash;
    ewok_flash_ops_t ops;
    ewok_persistent_state_t state;
    /* Synthetic storage fixture values only; not EWOK calibration values. */
    const int16_t min_fixture[EWOK_JOURNAL_JOINTS] = {-5, -4, -3, -2, -1};
    const int16_t max_fixture[EWOK_JOURNAL_JOINTS] = {5, 6, 7, 8, 9};
    const uint16_t pulse_min_fixture[EWOK_JOURNAL_JOINTS] = {700u, 710u, 720u, 730u, 740u};
    const uint16_t pulse_max_fixture[EWOK_JOURNAL_JOINTS] = {2300u, 2310u, 2320u, 2330u, 2340u};
    const uint32_t period_fixture = 20000u;
    uint16_t invalid_min[EWOK_JOURNAL_JOINTS];
    uint16_t invalid_max[EWOK_JOURNAL_JOINTS];
    fake_init(&flash);
    (void)format(&flash, 1u);
    ops = ops_for(&flash);
    memcpy(invalid_min, pulse_min_fixture, sizeof(invalid_min));
    memcpy(invalid_max, pulse_max_fixture, sizeof(invalid_max));
    invalid_min[2] = 0u;
    assert(ewok_journal_store_calibration(&ops, min_fixture, max_fixture,
                                          invalid_min, pulse_max_fixture,
                                          period_fixture, &state) == EWOK_JOURNAL_INVALID_ARGUMENT);
    memcpy(invalid_min, pulse_min_fixture, sizeof(invalid_min));
    invalid_max[4] = invalid_min[4];
    assert(ewok_journal_store_calibration(&ops, min_fixture, max_fixture,
                                          invalid_min, invalid_max,
                                          period_fixture, &state) == EWOK_JOURNAL_INVALID_ARGUMENT);
    memcpy(invalid_max, pulse_max_fixture, sizeof(invalid_max));
    invalid_max[0] = (uint16_t)period_fixture;
    assert(ewok_journal_store_calibration(&ops, min_fixture, max_fixture,
                                          pulse_min_fixture, invalid_max,
                                          period_fixture, &state) == EWOK_JOURNAL_INVALID_ARGUMENT);
    assert(ewok_journal_store_calibration(&ops, min_fixture, max_fixture,
                                          pulse_min_fixture, pulse_max_fixture,
                                          0u, &state) == EWOK_JOURNAL_INVALID_ARGUMENT);
    assert(ewok_journal_store_calibration(&ops, min_fixture, max_fixture,
                                          pulse_min_fixture, pulse_max_fixture,
                                          period_fixture, &state) ==
           EWOK_JOURNAL_OK);
    assert(state.calibration_valid && state.boot_epoch == 1u);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.calibration_valid);
    assert(memcmp(state.min_cdeg, min_fixture, sizeof(min_fixture)) == 0);
    assert(memcmp(state.max_cdeg, max_fixture, sizeof(max_fixture)) == 0);
    assert(memcmp(state.pulse_min_us, pulse_min_fixture, sizeof(pulse_min_fixture)) == 0);
    assert(memcmp(state.pulse_max_us, pulse_max_fixture, sizeof(pulse_max_fixture)) == 0);
    assert(state.servo_period_us == period_fixture);
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 2u && state.calibration_valid);
    assert(ewok_journal_clear_calibration(&ops, &state) == EWOK_JOURNAL_OK);
    assert(!state.calibration_valid && state.boot_epoch == 2u);
    assert(state.servo_period_us == 0u);
}

static void test_replicated_epoch_and_one_bank_rollback(void) {
    fake_flash_t flash, older;
    ewok_flash_ops_t ops;
    ewok_persistent_state_t state;
    fake_init(&flash);
    (void)format(&flash, 100u);
    older = flash;
    ops = ops_for(&flash);
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 101u);
    /* Restore only one bank to an older snapshot. The other copy must keep the
     * latest epoch, and next boot must repair before exposing a new one. */
    memcpy(flash.bytes, older.bytes, BANK_SIZE);
    {
        ewok_journal_status_t load = ewok_journal_load(&ops, &state);
        assert(load == EWOK_JOURNAL_OK || load == EWOK_JOURNAL_DEGRADED);
    }
    assert(state.boot_epoch == 101u);
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 102u);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 102u);
}

static void test_torn_program_recovery(void) {
    size_t cut;
    int phase;
    for (phase = 0; phase < 2; ++phase) {
        size_t limit = phase == 0 ? 76u : 4u;
        for (cut = 0; cut <= limit; ++cut) {
            fake_flash_t flash;
            ewok_flash_ops_t ops;
            ewok_persistent_state_t state;
            fake_init(&flash);
            (void)format(&flash, 20u);
            ops = ops_for(&flash);
            flash.program_calls = 0;
            flash.fail_program_call = phase; /* first record body or commit */
            flash.program_prefix = cut;
            assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_IO_ERROR);
            /* A fully written commit may survive even though the simulated CPU
             * lost power before receiving success; both outcomes are safe. */
            {
                ewok_journal_status_t load = ewok_journal_load(&ops, &state);
                assert(load == EWOK_JOURNAL_OK || load == EWOK_JOURNAL_DEGRADED);
                assert(state.boot_epoch == 20u || state.boot_epoch == 21u);
            }
            flash.fail_program_call = -1;
            assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
            assert(state.boot_epoch == 21u || state.boot_epoch == 22u);
            assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
        }
    }
}

static void test_calibration_power_cuts(void) {
    const int16_t amin[EWOK_JOURNAL_JOINTS] = {-10, -9, -8, -7, -6};
    const int16_t amax[EWOK_JOURNAL_JOINTS] = {10, 11, 12, 13, 14};
    const uint16_t pmin[EWOK_JOURNAL_JOINTS] = {650u, 660u, 670u, 680u, 690u};
    const uint16_t pmax[EWOK_JOURNAL_JOINTS] = {2200u, 2210u, 2220u, 2230u, 2240u};
    int phase;
    size_t cut;
    for (phase = 0; phase < 2; ++phase) {
        size_t limit = phase == 0 ? 76u : 4u;
        for (cut = 0; cut <= limit; ++cut) {
            fake_flash_t flash;
            ewok_flash_ops_t ops;
            ewok_persistent_state_t state;
            ewok_journal_status_t load;
            fake_init(&flash);
            (void)format(&flash, 7u);
            ops = ops_for(&flash);
            flash.program_calls = 0;
            flash.fail_program_call = phase;
            flash.program_prefix = cut;
            assert(ewok_journal_store_calibration(&ops, amin, amax, pmin, pmax,
                                                  20000u, &state) == EWOK_JOURNAL_IO_ERROR);
            load = ewok_journal_load(&ops, &state);
            assert(load == EWOK_JOURNAL_OK || load == EWOK_JOURNAL_DEGRADED);
            assert(state.boot_epoch == 7u);
            flash.fail_program_call = -1;
            assert(ewok_journal_store_calibration(&ops, amin, amax, pmin, pmax,
                                                  20000u, &state) == EWOK_JOURNAL_OK);
            assert(state.calibration_valid);
            assert(memcmp(state.pulse_min_us, pmin, sizeof(pmin)) == 0);
            assert(memcmp(state.pulse_max_us, pmax, sizeof(pmax)) == 0);
            assert(state.servo_period_us == 20000u);
            assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
        }
    }
}

static void test_torn_erase_recovery(void) {
    fake_flash_t flash;
    ewok_flash_ops_t ops;
    ewok_persistent_state_t state;
    unsigned i;
    fake_init(&flash);
    (void)format(&flash, 1u);
    ops = ops_for(&flash);
    /* One kilobyte holds 12 version-2 records. Fill both journals, then roll. */
    for (i = 0; i < 11u; ++i)
        assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 12u);
    flash.fail_erase = true;
    flash.erase_prefix = 91u;
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_IO_ERROR);
    {
        ewok_journal_status_t load = ewok_journal_load(&ops, &state);
        assert(load == EWOK_JOURNAL_OK || load == EWOK_JOURNAL_DEGRADED);
    }
    assert(state.boot_epoch == 12u);
    flash.fail_erase = false;
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 13u);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 13u);
}

static void test_crc_corruption_repaired_from_replica(void) {
    fake_flash_t flash;
    ewok_flash_ops_t ops;
    ewok_persistent_state_t state;
    const int16_t amin[EWOK_JOURNAL_JOINTS] = {-2, -2, -2, -2, -2};
    const int16_t amax[EWOK_JOURNAL_JOINTS] = {2, 2, 2, 2, 2};
    const uint16_t pmin[EWOK_JOURNAL_JOINTS] = {700u, 700u, 700u, 700u, 700u};
    const uint16_t pmax[EWOK_JOURNAL_JOINTS] = {2300u, 2300u, 2300u, 2300u, 2300u};
    fake_init(&flash);
    (void)format(&flash, 8u);
    ops = ops_for(&flash);
    assert(ewok_journal_store_calibration(&ops, amin, amax, pmin, pmax,
                                          20000u, &state) == EWOK_JOURNAL_OK);
    /* Corrupt record body in bank 0 while bank 1 remains a committed replica. */
    flash.bytes[EWOK_JOURNAL_RECORD_SIZE + 48u] ^= 0x01u;
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_DEGRADED);
    assert(state.boot_epoch == 8u && state.calibration_valid);
    assert(ewok_journal_advance_epoch(&ops, &state) == EWOK_JOURNAL_OK);
    assert(state.boot_epoch == 9u && state.calibration_valid);
    assert(ewok_journal_load(&ops, &state) == EWOK_JOURNAL_OK);
}

int main(void) {
    test_blank_and_format();
    test_calibration_roundtrip();
    test_replicated_epoch_and_one_bank_rollback();
    test_torn_program_recovery();
    test_calibration_power_cuts();
    test_torn_erase_recovery();
    test_crc_corruption_repaired_from_replica();
    puts("EWOK persistent journal tests passed");
    return 0;
}
