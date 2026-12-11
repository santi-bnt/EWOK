# Plan de desarrollo EWOK

## Estado al 2026-12-04

| Fase | Estado | Evidencia y pendiente |
|---|---|---|
| 0. Fundamentos | Completa | Contratos, documentación, sistema Sand & Copper y CI local/remoto definidos. `AGENTS.md` y configuración privada permanecen ignorados. |
| 1. Núcleo de control | Implementada en TS y C; runtime KL25 enlazado | Núcleo C99 y runtime de cinco articulaciones compartidos con vectores TS. La KL25 avanza el runtime solo con estado persistido; falta el adaptador y el mapeo PWM, así que el gate sigue cerrado. |
| 2. Cinemática y locomoción | Simulación matemática | Marchas diagonal/secuencial, asimetría, transiciones, cinemática de dos segmentos y rodilla pasiva estimada. No demuestra locomoción física. |
| 3. Protocolo y ESP32 | Compila; movimiento bloqueado | CI PlatformIO ESP32 PASS. La ruta solo retransmite STOP/DISARM; journal y HMAC portables aún no están conectados al comando activo. |
| 4. Firmware NXP | Producción fail-closed; banco endurecido | Los límites del banco requieren valores/documentación del SG90 local; ARM repetido, referencias antiguas y tareas seriales ilimitadas se bloquearon. `pytest` 7/7 PASS. El build de banco local no llega a compilar por Mbed `imp` ausente en Python 3.12. No hay FlashIAP KL25 habilitado ni reserva de sectores demostrada; movimiento de producción continúa bloqueado. |
| 5. Aplicación web | Implementada y publicada | React Three Fiber carga el GLB V2.2 en Home, Play y Studio; modo simulado separado. CI y Playwright 14/14 PASS; deployment de producción del commit `0103b1c`: `https://ewok-sooty.vercel.app`.
| 6. Gemelo digital y Studio | Contrato V2.2 integrado en simulación | Manifiesto original importado desde raíz; ejes, nueve pivotes, límites visuales, rodilla neutral 35°, dimensiones y OLED se derivan de sus datos. GLB sin escala/cambios; no habilita hardware. |
| 7. Personalidad y voz | UI simulada implementada | Expresiones OLED y comandos manuales/de voz en navegador. Driver OLED del firmware pendiente de placa/controlador comprobado. |
| 8. Integración y auditoría | CI y deployment PASS | Actions run `47465655128` para `0103b1c`: `software`, `portable-c` y `board-firmware` PASS. Web build/lint/format y Playwright 14/14 PASS; Vercel producción READY.
| 9. Preparación física | Procedimiento actualizado; hardware pendiente | `firmware/kl25-bench/README.md` documenta token de límites, orden aislado UART/I²C/OLED/PWM y STOP. No hay placa, servo ni OpenSDA probados; no existe validación física. |

## Criterios globales

- Ningún movimiento físico remoto hasta tener calibración validada, sesión persistente y autenticación apropiada.
- Arranque desarmado; STOP prioritario; reconexión nunca rearma.
- La web etiqueta simulación y no presenta órdenes/estimaciones como mediciones.
- Pines y presupuesto eléctrico documentados; cinco servos requieren fuente dedicada y tierra común.
- No reutilizar TUKI ni publicar secretos/configuración interna.
- Registrar solo pruebas realmente ejecutadas en `docs/TEST_RESULTS.md`.

## Próximos pasos

1. Mantener límites V2.2 como contrato exclusivamente visual hasta validación mecánica; no usarlos para PWM/calibración.
2. Seleccionar una HAL FTFA compatible con KL25, reservar sectores de flash en linker y probar journal ante cortes; definir provisión de claves/MAC compatible con el modelo de amenaza.
3. Ejecutar el build de banco con toolchain soportado (Mbed heredado requiere Python anterior a 3.12) y completar CI de placa.
4. Revisar artefactos/secretos, commit y push normal; comprobar Actions y Vercel después de las pruebas.
5. Mantener el gate remoto cerrado hasta completar calibración supervisada y validación eléctrica/mecánica con hardware real.

## Cierre técnico de esta continuación

- OLED del firmware de banco: transacciones acotadas a ocho bytes con procesamiento prioritario de STOP/DISARM entre bloques; regresión host incorporada.
- ESP32 compila localmente para `esp32dev`. Esto no es prueba de conectividad ni autenticación en placa.
- GLB V2.2 y manifiesto original integrados sin reescalar ni editar la geometría fuente; cotas y límites son solo visuales, no mecánicos.
- Los resultados finales, publicación y limitaciones están registrados en `docs/TEST_RESULTS.md`.

## Continuation - Original V2.2 and Mini V3 profiles (2026-12-10)

| Area | Status | Result / pending |
|---|---|---|
| Variant selector | Implemented | Mini V3 is the default; Original V2.2 remains selectable. Switching clears simulated arming and references; the choice persists locally. |
| Mini model | In development | Mini GLB/manifest has not been provided. The view reports CAD pending and creates no substitute geometry or dimensions. Original continues using its original GLB and V2.2 manifest. |
| Mini core | Compilation verified | `firmware/esp32-mini` compiles shared C control, runtime, expression, and authentication modules. Authenticated motion protocol is not integrated. |
| Mini physical outputs | Locked | Build requires `EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED=0`; no GPIO, PWM, or I2C is configured. Exact board, pinout, power budget, calibration, and bench validation are pending. |
| Shared OLED | Rasterizer implemented | The monochrome 128x64 renderer is shared C and used by the KL25 renderer. Mini currently generates only a RAM framebuffer; it does not drive a physical display. |
| Web/CI | Verified | Local checks and GitHub Actions run 48688112152 pass: software, portable-c/CTest, and all board firmware jobs; Vercel production is READY. |

Acceptance: preserve Original architecture; make Mini primary and clearly in development; invent no model or pins; keep physical outputs and remote movement disabled until power, PWM, and calibration are validated on real hardware.
