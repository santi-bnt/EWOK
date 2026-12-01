# EWOK ESP32 firmware

This is a PlatformIO Arduino target for a generic ESP32 Dev Module (esp32dev) using Espressif32 6.10.0. It integrates the portable EWOK protocol-v2 bridge and exposes a small same-origin diagnostics page on a provisioned WPA2 SoftAP.

## Build and flash

From the repository root:

    $env:PLATFORMIO_CORE_DIR = "$PWD\firmware\esp32\.pio-core"
    pio run -d firmware/esp32
    pio run -d firmware/esp32 -t upload --upload-port COMx

The build target was tested with PlatformIO 6.2.0 and the Espressif32 6.10.0 toolchain. Flashing requires an attached, correctly identified ESP32 board and was not tested here. Do not assume esp32dev pin mappings match an unselected ESP32 module or WROVER board.

UART2 defaults in this target to GPIO16 RX and GPIO17 TX at 115200 baud, 8N1. These defaults are for a generic ESP32 DevKit only. Confirm the exact module pinout, board conflicts, KL25 UART pin map, voltage levels, and ground before wiring.

## Local network and provisioning

No SSID, Wi-Fi password, or API token is compiled into the source. On first boot the firmware waits up to 30 seconds for a USB-serial provisioning command:

\`\`\`text
SETAP <ssid> <wpa2-password-12..63> <token-32..63>
\`\`\`

Credentials are stored in ESP32 NVS. Input is not echoed. The AP starts only when all credentials pass the length checks. If setup times out, the bridge remains offline and remote motion remains disabled. Send ERASEAP over USB serial to erase NVS provisioning and reboot. Use unique credentials. NVS encryption, secure boot, flash encryption, and key rotation have not been configured; possession of the flash can expose provisioned credentials.

The HTTP page and API are served from the AP itself, so local requests are same-origin and do not depend on browser access from Vercel HTTPS to a private HTTP device. HTTP Basic authentication uses the provisioned token. The AP is WPA2 protected, but HTTP is not TLS: Basic authentication is not end-to-end cryptographic authentication, the UART frame has CRC only, and secrets or commands are not MAC-protected between ESP32 and KL25. This is a local prototype transport, not a security-reviewed deployment. Voice APIs may be unavailable because a LAN HTTP origin is not always treated as a secure context.

Endpoints:

- GET /: local status page with STOP and DISARM requests.
- GET /api/status: local link and counters, including the current KL25 session ID as a decimal string.
- GET /api/events: bounded ACK/NACK/STATUS event queue.
- POST /api/frame: one binary version-2 UART command frame, authenticated and CRC checked.

The public Vercel app is not connected to this AP. Keep its simulation-only mode as the default. Do not weaken browser mixed-content, CORS, or private-network security to bridge the two origins.

## Safety boundary

EWOK_REMOTE_MOTION_ENABLED=0 is the PlatformIO default. The server adapter accepts only correctly framed STOP and DISARM requests. ARM, gait, expressions, and joint targets receive HTTP 423. STOP and DISARM remain available with epoch zero or a stale epoch so a lost session cache cannot mask an emergency request; the KL25 safety gate decides how to handle it. The status page always reports remote motion disabled and calibration invalid. These are deliberate fail-closed defaults, not missing calibration values.

The KL25 remains the authority for persistent boot epoch, ARM, calibration, sequence freshness, joint bounds, trajectory control, watchdog, PWM and OLED. The ESP32 only transports commands and relays ACK/NACK/STATUS. It never writes PWM or OLED data.

The AP allows one station. When its last connected station leaves, the bridge resets transport parsers and sends best-effort DISARM if UART is configured. Reconnection does not replay or re-arm. UART electrical loss is not directly observable from a transmit-only UART; the KL25 epoch is unknown until a valid ACK/NACK/STATUS arrives, and its watchdog remains the fallback if replies stop. The production timeout remains unvalidated.

STOP is a logical request and does not guarantee immediate PWM disable or electrical power removal. Never use this prototype to actuate unvalidated hardware.

## Host tests and target limits

cmake -S firmware/esp32 -B build/bridge, build and CTest exercise the portable bridge. PlatformIO compiles the Arduino adapter for ESP32. Neither substitutes for testing WPA2 provisioning, authentication behavior, UART electrical compatibility, browser behavior, reboot/replay cases, current draw, latency, nor physical robot motion. No ESP32 board was attached during this build.
