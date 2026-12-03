# Resultados verificables

## 2026-12-02 — Continuación desde `c749388`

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

## 2026-12-02 - Embedded control and bench integration

### Host verification

- `packages/control`: `npm.cmd test` PASS, 3 files and 16 tests, including shared C/TypeScript conformance vectors. `npm.cmd run typecheck` PASS.
- C control/runtime initially passed Zig cc execution. After the final STOP pose-invalidation regression was added, the updated source compiled, but Windows Application Control blocked running the regenerated host binary; that last assertion is pending CI.
- Journal compiled with the same warnings-as-errors flags; `build/journal-tests.exe` PASS, including interrupted writes/erases and replica recovery.
- HMAC/session module compiled with warnings as errors; `build/auth-tests.exe` PASS, RFC 4231 vector, epoch proof, tamper and replay checks.
- Bench regression: `python -m pytest firmware/kl25-bench/tests -q`: PASS, 3/3.
- CMake/CTest not run locally because `cmake` is unavailable on PATH. CI was expanded; this revision's GitHub Actions has not yet run.

### Firmware status and limits

- Isolated one-servo FRDM-KL25Z bench firmware: PlatformIO SUCCESS; RAM 9,521/16,384 B (58.1%), Flash 43,092/131,072 B (32.9%). ELF/BIN generated. No board, servo, or OpenSDA tests performed.
- Production KL25 PlatformIO build: SUCCESS; RAM 9,993/16,384 B (61.0%), Flash 48,504/131,072 B (37.0%). ELF/BIN linked. This is a compile/link check only; no hardware timing or PWM validation. PWM remains disabled without FlashIAP, initial pose, calibration, and pulse mapper.
- ESP32: platform, framework, and toolchain downloaded. PlatformIO compile failed at `xtensa-esp32-elf-g++: error: CreateProcess: No such file or directory`; direct compiler version and minimal compile probes work. Firmware build remains unverified; CI Linux is pending.
- Journal/HMAC are portable modules, not integrated into production UART. Remote movement stays blocked. Key provisioning, persistent epoch adapter, and end-to-end MAC verification remain open.
- No physical PWM, UART, I2C/OLED, watchdog, power-loss, or locomotion validation occurred.

### Publication

CI now covers control C, journal, HMAC, isolated bench firmware, and existing software/board checks. KL25 production and bench builds passed locally. ESP32 local compile and this revision of Actions remain pending.