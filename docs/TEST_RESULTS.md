# Resultados verificables

## 2026-11-29 — Inicio

- Inspección de workspace: repositorio en `main`, solo `LICENSE` en el árbol de trabajo.
- No hay firmware, navegador, toolchain ni hardware configurados todavía.
- Ninguna prueba ejecutada en esta fecha; se registrarán resultados al integrar módulos.

## 2026-11-29 — Núcleo de control

- `npm.cmd test --prefix packages/control`: PASS, 1 archivo / 8 pruebas.
- `npm.cmd run typecheck --prefix packages/control`: PASS.
- Cobertura ejercita filtros, limitador, quintic blend, referencias de patas, límites y estado de seguridad, incluido latch de fallas; no mide tiempos en KL25.
- Compilación de firmware C no ejecutable: `cmake` y `gcc` no están instalados/disponibles en este entorno.
- Sin pruebas físicas; calibración, PWM y locomoción siguen sin validar.

## 2026-11-29 — Aplicación web y recorrido Playwright

- `npm.cmd run build --prefix web`: PASS; TypeScript y Vite, sin warnings.
- `npm.cmd run test:e2e` en `web/`: PASS, 7 pruebas Chromium (navegación de 7 secciones, STOP/desarmado, 10 expresiones OLED, controles Studio/EMA, tema automático, simulación de pérdida/CRC/reconexión y overflow móvil).
- Última ejecución luego de auditoría: `npm.cmd run test:e2e`: PASS, 9 pruebas Chromium; añadió bloqueo de movimiento hasta ARM y comando de mirada que ajusta cabeza, más navegación y diagnóstico simulados.
- `npm.cmd run lint` en `web/`: PASS sin errores ni warnings.
- `npm.cmd run format:check` en `web/`: PASS luego del formateo con Prettier.
- `npm.cmd run build` en `web/`: PASS; TypeScript y Vite, sin warnings.
- Última suite del núcleo: `npm.cmd test --prefix packages/control`: PASS, 8 pruebas; verifica −3 dB digital, estabilidad, desfases en oposición, overflow, interlock/FAULT enclavada y despacho atómico de secuencias.
- Playwright revisó Home escritorio (1440 px), Home celular (390 px) y Studio escritorio; las capturas están en `artifacts/`.
- Interacción probada en Studio: consigna de pata cambió a 12° y cutoff EMA a 6.0 Hz; ambos valores se reflejaron en pantalla.
- Tema automático: con esquema oscuro emulado, el tema pasó a `dark` y guardó `auto` en localStorage.
- Diagnóstico simulado: la pérdida de enlace, error CRC y reconexión modificaron los contadores y el registro local; siguen marcados como simulados.
- STOP manual en Voice produjo estado “Parada simulada · desarmado”.
- Sin errores de consola tras corregir favicon faltante. La API de voz física no se probó con micrófono; las frases manuales sí están disponibles.
- Playwright requería descargar Chromium una vez; quedó instalado en el entorno local y no se almacena en el repositorio.
- La primera ejecución con 9 workers expiró esperando `page.goto`; se quitó la dependencia de fuentes externas en el evento `load` y se limitó el paralelismo a 4 workers. La ejecución posterior pasó en 2.5 s.
- Las pruebas Playwright ejercitan simulación local. No hay conexión web→ESP32→KL25 implementada ni hardware físico validado.
- Los C tests del protocolo, gate KL25 y puente ESP32 están escritos pero no ejecutados: siguen faltando `cmake` y compilador C en el entorno.
