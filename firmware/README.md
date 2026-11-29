# Firmware foundation

This tree contains a portable C99 UART protocol and KL25-side command safety gate. It is intentionally hardware-agnostic: board pin assignments, PWM timers, oscillator setup, OLED wiring, servo endpoints, and calibration values remain unassigned pending board-level verification.

## Ownership and data flow

- **KL25 (authoritative controller):** owns arming, command acceptance, sequence checking, joint limits, the communication watchdog, motion generation, PWM, and OLED rendering. The pure-C safety gate here is a boundary module; the eventual periodic control task must call it and give its STOP/DISARM actions priority over trajectory updates.
- **ESP32 (transport bridge):** owns Wi-Fi association, client authentication, bounded message parsing, UART transport, and reporting transport/link state. It must not generate locomotion, servo PWM, calibration, or motion safety decisions. UART frames should be validated before forwarding; KL25 remains authoritative and independently validates them.
- **Web app:** sends explicit commands and renders reported state. A simulation state must never be presented as a connected controller state.

## Current implementation

`protocol/ewok_protocol.[ch]` implements a streaming frame parser, encoder, CRC-16/CCITT-FALSE, and ACK/NACK constructors. `protocol/ewok_safety.[ch]` implements power-up disarmed state, explicit ARM, individual configurable joint bounds, STOP/DISARM priority, strict modulo-16-bit sequence freshness, command validation, heartbeat refresh, and timeout disarm. The complete status payload schema still needs agreement with the app.

The timeout fallback is 500 ms only when no timeout is configured; it is a software default for development and **is not a hardware-validated safety limit**. Select the production timeout from measured UART/Wi-Fi behavior and physical risk analysis.

## UART frame v1

All multibyte integers are little-endian. Bytes are `A5 5A | version:u8 | type:u8 | sequence:u16 | payload_length:u16 | payload | crc:u16`. CRC covers `version` through the final payload byte, excluding sync and CRC. Payload maximum is 64 bytes. Message types: command `0x10`, status `0x20`, ACK `0x80`, NACK `0x81`. The frame is binary and has no escaping; the parser uses length, CRC, and sync resynchronization.

Commands have the operation byte first:

| Operation | Code | Payload after operation |
|---|---:|---|
| STOP | `0x01` | none |
| DISARM | `0x02` | none |
| ARM | `0x03` | none |
| HEARTBEAT | `0x04` | none; accepted only while armed and with fresh sequence |
| Set five joint references | `0x10` | five signed int16 centidegree references |
| Set OLED expression | `0x11` | expression id 0–8 |
| Move | `0x12` | motion id 0–5 |

STOP and DISARM are accepted regardless of sequence age, so a delayed emergency frame remains actionable. Other commands require a strictly newer sequence under the 16-bit half-range rule. Fresh sequences on structurally valid commands are consumed even when later policy/value checks NACK them; this prevents a rejected ARM or out-of-range command from becoming valid later by replaying its old sequence. ARM is rejected until an external calibration procedure has marked calibration valid. HEARTBEAT is accepted only while armed and refreshes the KL25's communication watchdog without changing motion references; the host must send it periodically while armed. Joint values must be checked against per-joint configured limits; unset/invalid bounds must prevent arming or motion in the integrating firmware. Do not use guessed limits as calibration.

ACK echoes the request sequence and has an empty payload. NACK echoes the sequence and has one reason byte (`1` bad frame, `2` version, `3` command, `4` stale sequence, `5` not armed, `6` not calibrated, `7` invalid value). CRC is error detection, **not authentication**. ESP32 Wi-Fi access control and an authenticated application session are needed before forwarding remote commands; UART physical access and Wi-Fi key management remain integration requirements. STOP through this path is a logical trajectory stop. DISARM is a firmware action. Neither guarantees PWM output is disabled nor removes electrical power; those semantics require board-level design decisions.

The current sequence gate prevents duplicate/old frames during one KL25 uptime. It does not provide persistent replay protection across KL25 reset because its accepted-sequence state is volatile. Before enabling physical remote ARM, add a fresh authenticated session binding or a safely persisted boot/session counter shared by the ESP32 and KL25; do not claim cross-reset anti-replay yet. The web/backend must also ensure reconnection never causes an automatic ARM.

## Build

From this directory, configure with CMake and run CTest (`cmake -S . -B build`, `cmake --build build`, `ctest --test-dir build --output-on-failure`). `test_protocol.c` covers the CRC check vector, encode/parse, corrupt-frame rejection, calibration interlock, stale command rejection, STOP precedence, armed-only heartbeat refresh, and timeout disarm. No target hardware or physical motion is verified here.
