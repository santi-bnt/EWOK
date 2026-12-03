#ifndef EWOK_JOURNAL_H
#define EWOK_JOURNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_JOURNAL_JOINTS 5u
#define EWOK_JOURNAL_RECORD_SIZE 80u

typedef enum {
    EWOK_JOURNAL_OK = 0,
    EWOK_JOURNAL_NOT_INITIALIZED,
    EWOK_JOURNAL_INVALID_ARGUMENT,
    EWOK_JOURNAL_IO_ERROR,
    EWOK_JOURNAL_CORRUPT,
    EWOK_JOURNAL_CONFLICT,
    EWOK_JOURNAL_DEGRADED,
    EWOK_JOURNAL_EXHAUSTED
} ewok_journal_status_t;

/* Platform adapter must enforce flash alignment/one-to-zero semantics and
 * return false on any short, failed, or uncertain operation. Addresses are
 * byte addresses in the target's internal flash map. */
typedef struct {
    bool (*read)(void *context, uint32_t address, void *destination, size_t size);
    bool (*program)(void *context, uint32_t address, const void *source, size_t size);
    bool (*erase)(void *context, uint32_t address, size_t size);
    void *context;
    uint32_t bank_address[2];
    uint32_t bank_size;
    uint32_t program_unit;
} ewok_flash_ops_t;

typedef struct {
    uint64_t boot_epoch;
    uint32_t revision;
    bool calibration_valid;
    int16_t min_cdeg[EWOK_JOURNAL_JOINTS];
    int16_t max_cdeg[EWOK_JOURNAL_JOINTS];
    uint16_t pulse_min_us[EWOK_JOURNAL_JOINTS];
    uint16_t pulse_max_us[EWOK_JOURNAL_JOINTS];
    uint32_t servo_period_us;
} ewok_persistent_state_t;

/* Read and reconcile redundant bank copies. Does not initialize blank flash. */
ewok_journal_status_t ewok_journal_load(const ewok_flash_ops_t *flash,
                                        ewok_persistent_state_t *state);

/* Explicit factory operation only. Requires both banks to be completely blank.
 * Never call automatically on boot or after a read/write error. */
ewok_journal_status_t ewok_journal_format_blank(const ewok_flash_ops_t *flash,
                                                uint64_t initial_epoch);

/* Persist and replicate a strictly newer boot epoch. Caller must not open the
 * safety gate or enable PWM unless this returns OK. A failed call can have
 * committed on one bank; reopen before retrying or deciding state. */
ewok_journal_status_t ewok_journal_advance_epoch(const ewok_flash_ops_t *flash,
                                                 ewok_persistent_state_t *state);

/* Persist calibrated values only after an external, supervised calibration
 * process has accepted them. This module does not choose or invent endpoints. */
ewok_journal_status_t ewok_journal_store_calibration(
    const ewok_flash_ops_t *flash,
    const int16_t min_cdeg[EWOK_JOURNAL_JOINTS],
    const int16_t max_cdeg[EWOK_JOURNAL_JOINTS],
    const uint16_t pulse_min_us[EWOK_JOURNAL_JOINTS],
    const uint16_t pulse_max_us[EWOK_JOURNAL_JOINTS],
    uint32_t servo_period_us,
    ewok_persistent_state_t *state);

ewok_journal_status_t ewok_journal_clear_calibration(
    const ewok_flash_ops_t *flash, ewok_persistent_state_t *state);

#ifdef __cplusplus
}
#endif

#endif
