# Resultados verificables

## Evidencia GitHub Actions del commit `92cb06a`

- Run [47434251833](https://github.com/santi-bnt/EWOK/actions/runs/47434251833): **PASS**, jobs `software`, `portable-c` y `board-firmware` completados con `success`.
- Incluyó build FRDM-KL25Z, firmware de banco, ESP32, guards del banco, núcleo TypeScript, lint/build web, Playwright y suites CMake/CTest.
- Esta evidencia corresponde al commit `92cb06a`; no sustituye las pruebas de los cambios nuevos de integración del manifiesto.

- Deployment Vercel de producción `READY`: `https://ewok-sooty.vercel.app` (deployment `6CLov34U3idLt3xekaoKfYZdQoFt`, commit `dc8ec06`). El primer deployment falló porque el root `web/` excluía `packages/control/src`; se trasladó la configuración al root. El siguiente envío encontró `.pytest_cache` inaccesible; cachés y archivos internos ahora están excluidos.
- Verificación del GLB en producción: HTTP **200**, `model/gltf-binary`, 3,045,416 bytes y SHA-256 `b951db5a2377fc13ead34a93225d5eee03fdcd4fd944ee539979a6f16b8043fb`.
- El CLI local de Vercel no pudo construir el artefacto en Windows por permisos de symlink; el builder remoto sí produjo deployment READY. El build web equivalente pasa localmente.
- No se encontraron ejecuciones ni status checks de GitHub Actions para `dc8ec06` mediante el conector; no se declara CI remota aprobada para esta revisión.

## 2026-12-04 — Revisión final antes de publicación

- `firmware/esp32`: `pio run -d firmware/esp32`: **PASS**, PlatformIO `esp32dev`; RAM 45,896/327,680 B (14.0%), flash 792,937/1,310,720 B (60.5%). Build solamente; no flasheado ni probado en placa.
- Web tras fijar Three.js 0.182.0 y sombras VSM: `npm.cmd run lint` y `npm.cmd run build`: **PASS**. El chunk Three del twin es 930.70 kB sin comprimir / 254.38 kB gzip; Vite conserva el aviso >500 kB.
- Playwright Chromium tras el ajuste móvil y la actualización Three.js: `npm.cmd run test:e2e -- --workers=1`: **PASS 14/14**. Las seis capturas fueron inspeccionadas en escritorio/móvil; consola limpia en una sesión nueva sobre producción (0 errores, 0 warnings).
- Firmware de banco host: `python -m pytest firmware/kl25-bench/tests -q`: **PASS 8/8**, incluida la regresión de transferencias I²C limitadas y lectura prioritaria de STOP entre bloques.
- `git diff --check`: **PASS**.
- Web en esta revisión: `lint` y `build` **PASS**; Playwright Chromium **14/14 PASS**, incluidas vistas escritorio/móvil de Home, Play y Studio. Vite avisa que el chunk del twin supera 500 kB.
- La compilación KL25 sigue sin evidencia local válida: Mbed heredado falla antes del código EWOK con Python 3.12 (`imp` eliminado). No se registra como compilación aprobada.
- No hubo pruebas físicas. El gate de movimiento remoto permanece cerrado; no hay validación de servo, OLED, latencia STOP en placa o locomoción.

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
- C control/runtime: updated host binary could not run locally because Windows Application Control blocked it. GitHub CMake/CTest subsequently ran the full control suite successfully, including STOP pose invalidation.
- Journal compiled with the same warnings-as-errors flags; `build/journal-tests.exe` PASS, including interrupted writes/erases and replica recovery.
- HMAC/session module compiled with warnings as errors; `build/auth-tests.exe` PASS, RFC 4231 vector, epoch proof, tamper and replay checks.
- Bench regression: `python -m pytest firmware/kl25-bench/tests -q`: PASS, 3/3.
- CMake/CTest not available locally. GitHub Actions portable-c passed control, protocol, ESP32 bridge, journal, and HMAC suites.

### Firmware status and limits

- Isolated one-servo FRDM-KL25Z bench firmware: PlatformIO SUCCESS; RAM 9,521/16,384 B (58.1%), Flash 43,092/131,072 B (32.9%). ELF/BIN generated. No board, servo, or OpenSDA tests performed.
- Production KL25 PlatformIO build: SUCCESS; RAM 9,993/16,384 B (61.0%), Flash 48,504/131,072 B (37.0%). ELF/BIN linked. This is a compile/link check only; no hardware timing or PWM validation. PWM remains disabled without FlashIAP, initial pose, calibration, and pulse mapper.
- ESP32: Windows PlatformIO compile failed to launch cc1plus; GitHub Actions Linux `Build ESP32` passed.
- Journal/HMAC are portable modules, not integrated into production UART. Remote movement stays blocked. Key provisioning, persistent epoch adapter, and end-to-end MAC verification remain open.
- No physical PWM, UART, I2C/OLED, watchdog, power-loss, or locomotion validation occurred.

### Publication

GitHub Actions run [47036417221](https://github.com/santi-bnt/EWOK/actions/runs/47036417221) passed all three jobs: software (including Playwright), portable-c (all CMake/CTest suites), and board-firmware (KL25 production, isolated bench, ESP32, and bench guards).

## 2026-12-04 — Integración del gemelo V2 y endurecimiento del banco

### Web y gemelo digital

- `web`: `npm.cmd run format:check`, `npm.cmd run lint`, `npm.cmd run build`: **PASS**. Build genera el chunk del twin de 966.48 kB sin comprimir / 261.19 kB gzip; Vite conserva su aviso de chunk >500 kB.
- Playwright Chromium: `npm.cmd run test:e2e -- --workers=1`: **PASS 14/14**, incluye GET del GLB, presencia de nueve pivotes nombrados, OLED, controles Studio, siete secciones, simulación/STOP y responsive.
- Capturas inspeccionadas en escritorio y móvil: `artifacts/ewok-v2-{home,play,studio}-{desktop,mobile}.png`.
- En la revisión previa (2026-12-04), el manifiesto no estaba todavía en el workspace; esa limitación histórica quedó resuelta con la integración V2.2 documentada abajo.

### Control, protocolo y firmware

- `packages/control`: `npm.cmd test`: **PASS**, 3 archivos / 16 pruebas; `npm.cmd run typecheck`: **PASS**.
- Firmware de banco host: `python -m pytest firmware/kl25-bench/tests -q`: **PASS 7/7**.
- Binarios portables disponibles: `build/protocol-final/test_protocol.exe` y `build/bridge-v2/test_bridge.exe`: **PASS**. Los ejecutables nativos de control, auth y journal fueron bloqueados por Application Control y no se contabilizan como ejecutados.
- CMake/CTest no están instalados ni en `PATH`; no se ejecutó CTest en esta revisión.
- PlatformIO KL25 producción y banco: ambos fallan antes de compilar código EWOK con `ModuleNotFoundError: No module named 'imp'` en el paquete heredado Mbed al usar Python 3.12. Los builds anteriores no sustituyen este resultado de esta revisión.
- Auditoría FlashIAP: el target KL25 no habilita `DEVICE_FLASH` ni incluye el HAL FTFA `flash_api`; el linker no reserva bancos del journal. No se añadió adapter directo sin reserva ni pruebas de corte. HMAC, provisión de clave y epoch persistente siguen fuera del camino UART activo; el gate remoto sigue cerrado.
- No se conectó FRDM-KL25Z, SG90, OLED ni ESP32; no hay validación física, calibración confirmada ni prueba de locomoción.

## Manifiesto original EWOK V2.2

- `web`: `npm run build` PASS; `npm run lint` PASS; Playwright Chromium 14/14 PASS tras una regresión que comprueba contrato 2.2, rodilla neutral 35°, límites hip/knee, carga de 9 nodos y vistas responsive.
- El build conserva el aviso existente de bundle Three.js >500 kB; no impide compilar.
- La prueba de carga valida jerarquía/pivotes y que aplicar pivotes no cambie la caja neutral del GLB (>1e−6 m produce fallback). La regresión prueba los rangos de UI; no constituye validación mecánica.
- SHA-256 publicado del GLB: `b951db5a2377fc13ead34a93225d5eee03fdcd4fd944ee539979a6f16b8043fb`. El manifiesto es importado desde raíz.
- Sin pruebas nuevas de firmware ni de hardware físico. El Actions run indicado arriba solo valida `92cb06a`.
## Publicación del manifiesto V2.2 — commit `0103b1c`

- [GitHub Actions run 47465655128](https://github.com/santi-bnt/EWOK/actions/runs/47465655128): tres jobs PASS (`software`, `portable-c`, `board-firmware`). Comprende la verificación web, C portable, build KL25/bench/ESP32 y guards del firmware de banco.
- Build web local: `npm run build`, `npm run lint`, `npm run format:check`: PASS. Playwright Chromium: 14/14 PASS.
- Deployment Vercel [producción](https://ewok-sooty.vercel.app): READY, deployment `CdTvuwExN3bfUCkWpKxY5w2kzkL3`, asociado al commit publicado `0103b1c`.
- Verificación HTTP en producción: página 200 con bundle actualizado; GLB 200 `model/gltf-binary`, 3,045,416 bytes, SHA-256 `b951db5a2377fc13ead34a93225d5eee03fdcd4fd944ee539979a6f16b8043fb`.
- La verificación solo acredita software, CI y publicación. No hubo pruebas físicas ni validación de locomoción.

## EWOK Mini V3 and variant selector - 2026-12-10

- `python -m unittest discover -s firmware/esp32-mini/tests -p "test_*.py"`: **PASS 4/4**; guards cover disabled outputs, no PWM/I2C/runtime-tick calls, shared modules included, and no default credentials.
- `pio run -d firmware/esp32-mini`: **PASS**, generic PlatformIO `esp32dev`; RAM 47,080/327,680 B (14.4%), flash 787,493/1,310,720 B (60.1%). Compile only; target assigns no GPIO, initializes no output peripherals, and keeps movement locked.
- Web Prettier, ESLint, and `tsc -b && vite build`: **PASS**. Vite reports the existing Three.js chunk at 933.07 kB uncompressed (255.29 kB gzip).
- Playwright Chromium: **PASS 16/16**; Mini default without V2.2 GLB, variant change that clears simulated ARM and persists, navigation, simulation, and Original desktop/mobile flows. Existing screenshots show Original only; they are not presented as Mini.
- GitHub Actions run [48688112152](https://github.com/santi-bnt/EWOK/actions/runs/48688112152) for commit `fb66bc7`: **PASS**, all three jobs (`software`, `portable-c`, `board-firmware`). This includes CMake/CTest, all 16 Playwright tests (including Mini mobile overlap bounds), KL25/bench/Original ESP32/Mini ESP32 builds, and Mini fail-closed guards.
- Production Vercel deployment `dpl_G917nhUuX5TwewkEWVa4P1PkKKBK`: **READY** at [ewok-sooty.vercel.app](https://ewok-sooty.vercel.app). The production browser verified Mini is the default/development state, captures desktop/mobile at 1440x1000 and 390x844 are saved under `artifacts/ewok-mini-home-*-production.png`, and switching to Original loads its V2.2 twin. Browser console had no errors or warnings.
- These are software/CI/deployment checks only. No physical test, PWM, OLED, power, calibration, or Mini locomotion is claimed.
