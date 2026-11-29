# ESP32 transport bridge scaffold

This portable C99 module (`ewok_bridge.[ch]`) defines the transport boundary and is intended to be adapted to an ESP32 Wi-Fi/WebSocket and UART driver. It has no ESP-IDF/Arduino dependency yet, so the host-testable state and validation logic can be reviewed independently. It is not a flashable ESP32 firmware image.

## Responsibilities

- Track Wi-Fi and UART availability and report only the three transport states: Wi-Fi down, Wi-Fi up/UART down, ready.
- Require the platform adapter's `authorize_peer` callback before parsing/retransmitting a web client's bytes or publishing controller frames. No secret, default password, token, or Wi-Fi credential is stored in this module.
- Parse bounded protocol-v1 frames (length and CRC) and forward only recognized command types with structurally valid operation payloads. The KL25 remains the final authority for sequence freshness, calibration, arming, limits, and motion safety.
- Parse UART replies and report only protocol-v1 ACK, NACK, and STATUS frames. The bridge does not create motion, PWM, joint references, calibration, or inferred robot state.
- Write complete validated frames immediately through `uart_write`; this layer has no software command queue, so STOP does not wait behind a bridge-side animation queue. This is only transport ordering, not a guarantee of physical stop time.

The adapter must implement bounded/nonblocking UART writes, real client authentication and authorization, rate limits, connection lifecycle, and correct mapping of browser identities to authenticated peers. CRC is not authentication. Call `ewok_bridge_peer_disconnected` on every authenticated WebSocket/session close to discard partial bytes even if a peer ID is reused. A Wi-Fi-down transition sends a best-effort immediate DISARM over UART when UART is still available; the KL25 watchdog remains the fallback if it is not. Reconnect never re-arms or replays bytes. While armed, the host must transmit fresh-sequence HEARTBEAT (`0x04`) frames before the KL25-configured timeout; the bridge validates and forwards these like other explicit commands.

Parser state is bound to one peer at a time; changing peers discards any partial frame. UART or Wi-Fi loss resets partial parser state. The bridge does not queue while disconnected, and it does not replay old bytes after reconnect.

## Browser transport constraint

An HTTPS-hosted application cannot assume a browser will allow fetch/WebSocket access to an ESP32's plain-HTTP local endpoint. Mixed-content rules, CORS, private-network permissions, and device trust vary by browser. Do not disable browser security. A production deployment still needs a verified transport design, such as a trusted secure endpoint on the local network or a same-origin/local companion bridge, and must be exercised on supported mobile and desktop browsers. Web mic APIs also generally require a secure context, so hosting the control app as plain HTTP on the ESP32 may break voice features.

No Wi-Fi mode, SSID, password, TLS certificate, UART pin, UART baud rate, or GPIO assignment is selected here. Those are platform and hardware integration decisions.

## Host check

Build from this folder with CMake and CTest. `test_bridge.c` covers link-state transitions, unauthorized peer rejection, incremental frame parsing, client partial-frame cleanup, immediate STOP forwarding, best-effort DISARM on Wi-Fi loss, and authorized ACK reporting. It requires the portable protocol module in `../protocol`. Host tests do not verify ESP32 radio/TLS behavior, UART electrical compatibility, latency, or physical robot motion.
