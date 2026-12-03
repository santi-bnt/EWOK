# Plan de desarrollo EWOK

## Estado al 2026-12-02

| Fase | Estado | Evidencia y pendiente |
|---|---|---|
| 0. Fundamentos | Completa | Contratos, documentación, sistema Sand & Copper y CI local/remoto definidos. `AGENTS.md` y configuración privada permanecen ignorados. |
| 1. Núcleo de control | Implementada en TS y C; runtime KL25 enlazado | Núcleo C99 y runtime de cinco articulaciones compartidos con vectores TS. La KL25 avanza el runtime solo con estado persistido; falta el adaptador y el mapeo PWM, así que el gate sigue cerrado. |
| 2. Cinemática y locomoción | Simulación matemática | Marchas diagonal/secuencial, asimetría, transiciones, cinemática de dos segmentos y rodilla pasiva estimada. No demuestra locomoción física. |
| 3. Protocolo y ESP32 | Puente existente; movimiento bloqueado | Solo STOP/DISARM se reenvían. Contrato HMAC y journal host-testables están implementados, pero todavía no se integran al transporte de placas. Build ESP32 pendiente de verificación en esta continuación. |
| 4. Firmware NXP | Firmware de banco compilado; producción en integración | Target de banco independiente para un SG90: PlatformIO PASS. Producción enlaza control C, mantiene PWM apagado y corrige timeout; journal FlashIAP, autenticación, OLED y validación física pendientes. |
| 5. Aplicación web | Publicada y verificada | Siete secciones, diseño responsive, simulación separada, diagrama eléctrico y Studio con cinco gráficas; Vercel público en `ewok-sooty.vercel.app`. `ewok.vercel.app` ya está ocupado. |
| 6. Gemelo digital y Studio | Preparado para V2 | Manifiesto de nueve articulaciones (cinco activas/cuatro pasivas), modelo visual provisional reemplazable; CAD aún no disponible. EWOK_V1.glb solo histórico y excluido. |
| 7. Personalidad y voz | UI simulada implementada | Expresiones OLED y comandos manuales/de voz en navegador. Driver OLED del firmware pendiente de placa/controlador comprobado. |
| 8. Integración y auditoría | En progreso | Tests C/TS y regresiones host ejecutados; CI ampliada para control, journal, HMAC y firmware de banco. KL25 production build passed locally; ESP32 build is pending because the Windows toolchain could not launch cc1plus. Actions has not run for this revision. |
| 9. Preparación física | Procedimiento de banco preparado; pruebas pendientes | Instrucciones de conexión y secuencia en `firmware/kl25-bench/README.md`. No se ha conectado placa/servo y no hay validación física. |

## Criterios globales

- Ningún movimiento físico remoto hasta tener calibración validada, sesión persistente y autenticación apropiada.
- Arranque desarmado; STOP prioritario; reconexión nunca rearma.
- La web etiqueta simulación y no presenta órdenes/estimaciones como mediciones.
- Pines y presupuesto eléctrico documentados; cinco servos requieren fuente dedicada y tierra común.
- No reutilizar TUKI ni publicar secretos/configuración interna.
- Registrar solo pruebas realmente ejecutadas en `docs/TEST_RESULTS.md`.

## Próximos pasos

1. Completar builds de firmware KL25 de producción y ESP32 con el toolchain fijado.
2. Implementar FlashIAP sobre sectores verificados, provisionamiento de clave y adaptación HMAC en ambos extremos; probar cortes y reinicios en hardware.
3. Completar pruebas aisladas de PWM, UART, I²C/OLED y revisar OpenSDA de la placa concreta.
4. Revisar archivos publicados y secretos; commit organizado, push normal y comprobar Actions.
5. Mantener el gate de movimiento físico cerrado hasta terminar seguridad, calibración supervisada y validación del robot.
