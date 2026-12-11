# Firmware

## Responsabilidades

- **KL25:** autoridad local de seguridad, algoritmos de control, PWM, OLED y temporización. Vuelve a validar cada frame y no delega control de movimiento a la ESP32.
- **ESP32:** Wi-Fi/AP, validación de acceso/formato, transporte UART y diagnósticos. No controla servos ni OLED.
- **Web:** distingue de forma explícita la simulación del hardware.

## Estado actual de los targets

- `protocol/`: C99 portable; frame v2 con `session_id:u64` little-endian, secuencia, payload acotado, CRC-16/CCITT-FALSE, ACK/NACK y gate fail-closed.
- `kl25/`: target PlatformIO para FRDM-KL25Z. Compila y enlaza. Configura cinco PWM con duty cero, procesa UART y el gate de seguridad, y emplea el COP del SIM como watchdog del loop. El movimiento permanece bloqueado porque faltan epoch persistente y calibración individual validada. El renderer SSD1306 aún no está integrado ni probado con la pantalla física.
- `esp32/`: target PlatformIO ESP32 con AP/página local, UART y diagnósticos. Solo permite STOP/DISARM; el movimiento remoto permanece deshabilitado.

## Límites de seguridad y validación

STOP/DISARM, cancelar la trayectoria, deshabilitar PWM y cortar alimentación física son acciones diferentes. Duty PWM cero no corta la alimentación del actuador. Ninguna placa fue flasheada ni probada físicamente. No se afirman como validados el presupuesto de corriente, OLED/controlador/dirección, extremos de calibración, topes mecánicos o locomoción. La UI HTTP local no cifra el tráfico y CRC/epoch no sustituyen un MAC criptográfico.

Procedimientos: [`kl25/README.md`](kl25/README.md), [`esp32/README.md`](esp32/README.md), [`../docs/PROTOCOL.md`](../docs/PROTOCOL.md), [`../docs/HARDWARE.md`](../docs/HARDWARE.md).

## Firmware profiles

- **Original V2.2:** `kl25/` owns movement and `esp32/` is the Wi-Fi/UART bridge. Existing limits and fail-closed state remain documented in their READMEs.
- **Mini V3 (main, in development):** `esp32-mini/` is an independent single-ESP32 target. It directly includes the shared C modules for control, runtime, authentication, and OLED rasterization. The profile compiles, but `EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED=0` is mandatory: it generates no PWM, does not initialize I2C, offers no movement, and blocks its motion endpoint.

Mini uses `esp32dev` only as a generic compile target. This does not select a specific board or assign GPIO. Key provisioning, authenticated command transport, calibrated configuration, physical OLED driver, PWM mapping, and power validation are pending. Do not use this build to energize actuators.
