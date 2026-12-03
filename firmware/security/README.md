# Host-testable persistence and command authentication

This directory contains two hardware-independent C modules. Neither module is
integrated into the production KL25/ESP32 command path yet, so it does not arm
motion or claim that remote physical movement is enabled.

## Persistent journal v2

`ewok_journal` uses two independently erasable banks through `ewok_flash_ops_t`.
Its fixed 80-byte little-endian record is:

| Offset | Size | Field |
| ---: | ---: | --- |
| 0 | 8 | magic, format v2, reserved |
| 8 | 4 | bank generation |
| 12 | 4 | state revision |
| 16 | 8 | boot epoch |
| 24 | 4 | calibration-valid flag |
| 28 | 10 | five minimum angles, signed centidegrees |
| 38 | 10 | five maximum angles, signed centidegrees |
| 48 | 10 | five minimum pulse widths, microseconds |
| 58 | 10 | five maximum pulse widths, microseconds |
| 68 | 4 | servo period, microseconds |
| 72 | 4 | CRC-32/IEEE over bytes 0–71 |
| 76 | 4 | commit marker, programmed last |

For a 1 KiB erase sector, 12 records fit (960 bytes); the remaining 64 bytes
are unused. The adapter must expose two distinct, sector-aligned 1 KiB banks
and ensure a program unit dividing both the 76-byte body and 4-byte marker
(the KL25 FlashIAP adapter is expected to use 4-byte words). It must enforce
the flash device's one-to-zero programming rule and report uncertain/short
operations as failures.

Calibration writes reject missing/zero period, `min_cdeg >= max_cdeg`, and any
channel not satisfying `0 < pulse_min_us < pulse_max_us < servo_period_us`.
The module intentionally has no calibration defaults. Calibration is complete
only when the caller supplies supervised and independently accepted values.
Use `format_blank` only in an explicit factory workflow; never automatically
format blank/corrupt flash at boot. On each boot, load, increment/replicate the
epoch, verify success, and only then consider opening any command gate.

The journal tolerates a torn slot write, torn sector erase, or rollback/corrupt
copy in one bank when the other bank retains the newest committed revision.
CRC protects against accidental corruption only. Restoring both banks from an
older snapshot cannot be detected on the KL25 without a protected monotonic
anchor (secure element/OTP-backed mechanism); do not describe this as
cryptographic anti-rollback.

## Authenticated UART contract

`ewok_auth` implements HMAC-SHA256 and a canonical command MAC. The KL25 must
be the authority that advances persistent epoch and establishes the session;
ESP32 forwards authenticated challenge/proof and command bytes unchanged.
Commands bind protocol version, type, device ID, epoch, a 16-byte challenge,
strictly increasing nonzero sequence, payload length, and payload. Comparison
is constant-time; sequence advances only after a valid MAC. STOP/DISARM policy
must remain fail-safe and be enforced independently by the KL25 safety gate.

The challenge can be derived from the per-device provisioned key, device ID,
and newly committed epoch, avoiding a fabricated KL25 TRNG. It is only fresh
if the persistent epoch advances before every boot's interfaces are enabled.
If both journal sectors can be restored to an old image, an old transcript can
be replayed; the design then needs a protected monotonic anchor or physical
recommissioning. Sequence reset is permitted only after the new epoch session.
Any reset, UART loss, timeout, invalid MAC, or authentication state loss must
close the command gate and require a new authenticated session plus explicit
ARM; reconnection never rearms.

Provision one random 256-bit key per robot through a local service procedure
while outputs are disabled. Do not commit, compile in, log, or ship a shared
demo/default key. Provision separately into protected KL25 flash and ESP32
NVS, with explicit key versioning and a service-only rekey procedure. These
MCUs do not provide a secure element in the stated architecture: firmware or
physical flash extraction can recover a stored key. HMAC protects the UART
path against forgery/replay only while the endpoint key remains secret; it does
not protect a physically compromised board or malicious firmware. A secure
element and authenticated provisioning station are needed for stronger
physical assurance.

## Host verification

`test_journal` injects cuts at every byte of record body and commit writes,
partial erase, calibration corruption and one-bank rollback. `test_auth`
checks RFC 4231 HMAC-SHA256 case 1, authenticated epoch/challenge binding,
tamper rejection, and duplicate-sequence rejection. Run through CMake/CTest or
compile these C99 targets with warnings as errors on the host. These tests do
not validate KL25 flash timing, flash layout, key provisioning, or physical
hardware behavior.
