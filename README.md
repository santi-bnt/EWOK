# EWOK

**Embedded Walking & Organic Kinematics**<br>
_Small steps. Big personality._

EWOK es el software de una mascota robótica cuadrúpeda expresiva. Este repositorio es independiente de TUKI. La etapa actual cubre firmware, control, simulación y aplicación web; la geometría mecánica final se definirá después.

## Arquitectura

```text
Aplicación web ── Wi-Fi ── ESP32 ── UART ── FRDM-KL25Z ── servos + OLED
                                      control local, PWM y seguridad
```

La KL25 es responsable de todo movimiento y seguridad local. La ESP32 gestiona transporte, conectividad, acceso y retransmisión. La simulación es independiente y nunca se presenta como validación de locomoción real.

## Estructura

- `web/`: aplicación React y simulación visual.
- `packages/control/`: núcleo de control independiente del hardware.
- `firmware/`: firmware portable, protocolo y adaptadores por placa.
- `docs/`: decisiones, matemática, hardware, diseño y evidencia de pruebas.

## Desarrollo local

- Web: `cd web`, `npm install`, `npm run dev`; validaciones: `npm run lint`, `npm run build`, `npm run test:e2e`.
- Núcleo: `cd packages/control`, `npm install`, `npm test`, `npm run typecheck`.
- Protocolo y puente C: configurar/build/CTest en `firmware/protocol` y `firmware/esp32`.
- Firmware ESP32: `pio run -d firmware/esp32` (target `esp32dev`; compilación verificada, sin flasheo).
- Firmware FRDM-KL25Z: `pio run -d firmware/kl25` (target PlatformIO/Mbed; revisar el estado más reciente en `docs/TEST_RESULTS.md`).

Consulta [PLANS.md](PLANS.md) para el avance y [docs/HARDWARE.md](docs/HARDWARE.md) para límites y asuntos pendientes.

## Seguridad y alcance

Arranque desarmado, armado explícito, STOP prioritario, DISARM, watchdog y timeout. El ESP32 sirve una interfaz local WPA2; Vercel se mantiene en simulación y no se conecta al AP. El adapter no admite movimientos. KL25 inicia sin epoch persistente ni calibración y bloquea ARM. Los SG90 no proporcionan lectura angular externa. El pinout lógico está contrastado con NXP, pero conexiones, niveles, corriente, calibración, movimiento y mecánica no se han probado físicamente.

No publiques secretos. El archivo local `AGENTS.md` contiene instrucciones internas y está excluido del repositorio.

## Official variants

The app offers two selectable profiles and defaults to **EWOK Mini V3**, the main variant in development. Mini CAD has not been delivered. The app shows a development state without invented geometry, dimensions, joint pivots, or manifest.

- **EWOK Mini V3** (`firmware/esp32-mini/`): one ESP32, five active SG90 servos, four passive knees, monochrome 128x64 OLED, and USB-C, as specified. The generic `esp32dev` target compiles shared C modules and keeps physical outputs disabled. It assigns no GPIO and configures no PWM/I2C pending validated board and wiring.
- **EWOK Original V2.2** (`firmware/kl25/`, `firmware/esp32/`): FRDM-KL25Z plus ESP32 and the original GLB/manifest. It remains selectable with its architecture and documentation intact.

The selected profile is remembered locally. Switching profiles clears simulated arming and references. Both profiles are explicitly marked simulation in the web app; Mini is marked in development.

Build Mini with `pio run -d firmware/esp32-mini`. This checks compilation for a generic ESP32 target only; it does not validate pinout, power, OLED, PWM, or physical motion.
