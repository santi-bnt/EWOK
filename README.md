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
- Firmware portable C: `cmake -S firmware/protocol -B build/protocol`, compilar y ejecutar CTest; el scaffold ESP32 se configura con `cmake -S firmware/esp32 -B build/esp32` y comparte el módulo de protocolo.

Consulta [PLANS.md](PLANS.md) para el avance y [docs/HARDWARE.md](docs/HARDWARE.md) para límites y asuntos pendientes.

## Seguridad y alcance

Arranque desarmado, armado explícito, límites configurables por mecanismo, STOP prioritario, DISARM, watchdog y timeout. La reconexión no rearma. Los SG90 no proporcionan lectura angular externa. No se han validado pines, calibración, alimentación, movimiento ni mecánica física.

No publiques secretos. El archivo local `AGENTS.md` contiene instrucciones internas y está excluido del repositorio.
