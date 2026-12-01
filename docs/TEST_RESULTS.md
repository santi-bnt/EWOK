# Resultados verificables

## 2026-12-01 — Continuación desde `c749388`

### Control y protocolo

- `npm.cmd run test` en `packages/control`: **PASS**, 2 archivos, 15 pruebas.
- `npm.cmd run typecheck` en `packages/control`: **PASS**.
- Binario C portable `build/protocol-final/test_protocol.exe`: **PASS**, incluye parser, CRC y gate sesión/seguridad.
- Binario C portable `build/bridge-v2/test_bridge.exe`: **PASS**.
- En esta sesión `cmake`/`ctest` no están en `PATH`; se ejecutaron los binarios generados directamente. Resultados previos de CTest 1/1 por módulo constan en el historial de ejecución local; no se afirma nueva ejecución de CTest en esta sesión.

### Aplicación web

- Web: `format:check`, `lint`, `build`: **PASS** tras las gráficas Studio.
- Playwright Chromium: **PASS 13/13** después del rediseño V2; incluye siete secciones, interlock/STOP, Studio y gráficas, diagrama eléctrico, mapeo responsive y cuerpo cuadrúpedo en escritorio/móvil.
- Capturas verificadas: `artifacts/ewok-home-v2-desktop-final.png` (1440 px), `artifacts/ewok-home-v2-mobile-final.png` (390 px), además de capturas Diagnostics.

### Firmware

- ESP32: PlatformIO `esp32dev` **PASS**, recompilado en esta revisión; 45,896 B RAM (14.0%), 792,729 B flash (60.5%). No flasheado ni probado en placa. Solo acepta STOP/DISARM. UI local HTTP Basic sobre AP WPA2; sin TLS ni MAC UART.
- KL25: PlatformIO `frdm_kl25z` **PASS**, imagen ELF/BIN enlazada; RAM 9,497/16,384 B (58.0%), flash 36,700/131,072 B (28.0%). La primera pasada reveló que Mbed no provee su wrapper Watchdog en KL25Z; se corrigió a COP/SIM y el build incremental terminó PASS. Solo verificación de compilación, no temporización/reset físico.
- Ninguno de los firmwares se probó en placa. No se probaron PWM, UART, I²C, OLED, watchdog real, consumo o movimiento.

### Seguridad y limitaciones

- La trama v2 y gate portable separan comandos por sesión/epoch y secuencia; pruebas comprueban rechazos y STOP/DISARM idempotentes.
- La KL25 todavía inicia con epoch `0`, no tiene journal persistente anti-replay, calibración válida ni MAC de extremo a extremo. El gate permanece cerrado y los comandos de movimiento no aplican referencias.
- Esto no constituye autenticación criptográfica completa ni solución final a replay después de reinicios. No se habilita movimiento físico remoto.
- No validar locomoción por simulación.

### Publicación

- Workflow `.github/workflows/ci.yml` contiene jobs de núcleo/web/Playwright, C portable y builds de placas.
- Commit `fc16ead` (y push a `main`) ejecutado; producción Vercel lista en `https://ewok-sooty.vercel.app`. `curl` devolvió HTTP 200 para `/` y `/studio`; captura de Chromium `artifacts/ewok-deployed-home.png`. `ewok.vercel.app` ya está asignado y Vercel rechazó el alias. GitHub Actions del commit `fc16ead` **PASS** en [run #1](https://github.com/santi-bnt/EWOK/actions/runs/46592151505): `software`, `portable-c` y `board-firmware` finalizaron success.