# Plan de desarrollo EWOK

## Estado al 2026-12-04

| Fase | Estado | Evidencia y pendiente |
|---|---|---|
| 0. Fundamentos | Completa | Contratos, documentación, sistema Sand & Copper y CI local/remoto definidos. `AGENTS.md` y configuración privada permanecen ignorados. |
| 1. Núcleo de control | Implementada en TS y C; runtime KL25 enlazado | Núcleo C99 y runtime de cinco articulaciones compartidos con vectores TS. La KL25 avanza el runtime solo con estado persistido; falta el adaptador y el mapeo PWM, así que el gate sigue cerrado. |
| 2. Cinemática y locomoción | Simulación matemática | Marchas diagonal/secuencial, asimetría, transiciones, cinemática de dos segmentos y rodilla pasiva estimada. No demuestra locomoción física. |
| 3. Protocolo y ESP32 | Compila; movimiento bloqueado | CI PlatformIO ESP32 PASS. La ruta solo retransmite STOP/DISARM; journal y HMAC portables aún no están conectados al comando activo. |
| 4. Firmware NXP | Producción fail-closed; banco endurecido | Los límites del banco requieren valores/documentación del SG90 local; ARM repetido, referencias antiguas y tareas seriales ilimitadas se bloquearon. `pytest` 7/7 PASS. El build de banco local no llega a compilar por Mbed `imp` ausente en Python 3.12. No hay FlashIAP KL25 habilitado ni reserva de sectores demostrada; movimiento de producción continúa bloqueado. |
| 5. Aplicación web | Implementada y publicada | React Three Fiber carga el GLB candidato con transformaciones originales en Home, Play y Studio; tema y simulación siguen separados. Playwright Chromium 14/14 PASS; build Vite en Vercel en `https://ewok-sooty.vercel.app`. |
| 6. Gemelo digital y Studio | Integración visual V2 en simulación | Copia web byte a byte del candidato más reciente con orejas y nueve nodos (`b951db5a…8043fb`); sin escala añadida, nueve pivotes animables, OLED y controles de órbita. Falta `ewok-v2.manifest.json`; por tanto ejes y versión V2.2 no se dan por aprobados y el gemelo no habilita hardware. No se genera ni edita CAD/STL/GLB de origen. |
| 7. Personalidad y voz | UI simulada implementada | Expresiones OLED y comandos manuales/de voz en navegador. Driver OLED del firmware pendiente de placa/controlador comprobado. |
| 8. Integración y auditoría | Validación local parcial; deployment READY | Web lint/build y Playwright 14/14 PASS; núcleo TypeScript 16/16; ESP32 PlatformIO PASS; banco host 8/8 PASS. CMake/CTest no están instalados/en PATH; PlatformIO KL25 falla antes del código por incompatibilidad Mbed/Python 3.12. No se observó un run de Actions para los commits publicados. |
| 9. Preparación física | Procedimiento actualizado; hardware pendiente | `firmware/kl25-bench/README.md` documenta token de límites, orden aislado UART/I²C/OLED/PWM y STOP. No hay placa, servo ni OpenSDA probados; no existe validación física. |

## Criterios globales

- Ningún movimiento físico remoto hasta tener calibración validada, sesión persistente y autenticación apropiada.
- Arranque desarmado; STOP prioritario; reconexión nunca rearma.
- La web etiqueta simulación y no presenta órdenes/estimaciones como mediciones.
- Pines y presupuesto eléctrico documentados; cinco servos requieren fuente dedicada y tierra común.
- No reutilizar TUKI ni publicar secretos/configuración interna.
- Registrar solo pruebas realmente ejecutadas en `docs/TEST_RESULTS.md`.

## Próximos pasos

1. Recuperar el manifiesto V2.2 firmado/aprobado y confirmar ejes/límites visuales antes de cerrar el contrato del twin.
2. Seleccionar una HAL FTFA compatible con KL25, reservar sectores de flash en linker y probar journal ante cortes; definir provisión de claves/MAC compatible con el modelo de amenaza.
3. Ejecutar el build de banco con toolchain soportado (Mbed heredado requiere Python anterior a 3.12) y completar CI de placa.
4. Revisar artefactos/secretos, commit y push normal; comprobar Actions y Vercel después de las pruebas.
5. Mantener el gate remoto cerrado hasta completar calibración supervisada y validación eléctrica/mecánica con hardware real.

## Cierre técnico de esta continuación

- OLED del firmware de banco: transacciones acotadas a ocho bytes con procesamiento prioritario de STOP/DISARM entre bloques; regresión host incorporada.
- ESP32 compila localmente para `esp32dev`. Esto no es prueba de conectividad ni autenticación en placa.
- GLB V2 candidato queda integrado sin reescalar ni editar el archivo fuente; el manifiesto oficial continúa pendiente y no se afirman unidades/ejes definitivos.
- Los resultados finales, publicación y limitaciones están registrados en `docs/TEST_RESULTS.md`.
