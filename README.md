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
