# Plan de desarrollo EWOK

## Estado al 2026-12-01

| Fase | Estado | Evidencia y pendiente |
|---|---|---|
| 0. Fundamentos | Completa | Contratos, documentación, sistema Sand & Copper y CI local/remoto definidos. `AGENTS.md` y configuración privada permanecen ignorados. |
| 1. Núcleo de control | Implementada y verificada | Filtros justificados, histéresis, aceleración/jerk, perfiles trapezoidal/S, límites y pruebas TypeScript. |
| 2. Cinemática y locomoción | Simulación matemática | Marchas diagonal/secuencial, asimetría, transiciones, cinemática de dos segmentos y rodilla pasiva estimada. No demuestra locomoción física. |
| 3. Protocolo y ESP32 | Implementado; acceso a movimiento bloqueado | ESP32 PlatformIO, AP local autenticado, validación, UART y diagnósticos. Solo STOP/DISARM permitidos. Persistencia durable de sesión KL25 y autenticación criptográfica aún pendientes. |
| 4. Firmware NXP | Compila y enlaza; movimiento bloqueado | Target FRDM-KL25Z con PWM a cero, UART, COP watchdog y gate fail-closed. OLED y persistencia/calibración no están integradas ni verificadas. |
| 5. Aplicación web | Publicada y verificada | Siete secciones, diseño responsive, simulación separada, diagrama eléctrico y Studio con cinco gráficas; Vercel público en `ewok-sooty.vercel.app`. `ewok.vercel.app` ya está ocupado. |
| 6. Gemelo digital y Studio | Preparado para V2 | Manifiesto de nueve articulaciones (cinco activas/cuatro pasivas), modelo visual provisional reemplazable; CAD aún no disponible. EWOK_V1.glb solo histórico y excluido. |
| 7. Personalidad y voz | UI simulada implementada | Expresiones OLED y comandos manuales/de voz en navegador. Driver OLED del firmware pendiente de placa/controlador comprobado. |
| 8. Integración y auditoría | En progreso | Pruebas locales y workflow CI agregados. Push/deploy completados; GitHub Actions completo PASS (software, C portable y firmware de ambas placas). |
| 9. Preparación física | Pendiente de robot | Sin calibración, pruebas eléctricas, flasheo o validación de locomoción física. |

## Criterios globales

- Ningún movimiento físico remoto hasta tener calibración validada, sesión persistente y autenticación apropiada.
- Arranque desarmado; STOP prioritario; reconexión nunca rearma.
- La web etiqueta simulación y no presenta órdenes/estimaciones como mediciones.
- Pines y presupuesto eléctrico documentados; cinco servos requieren fuente dedicada y tierra común.
- No reutilizar TUKI ni publicar secretos/configuración interna.
- Registrar solo pruebas realmente ejecutadas en `docs/TEST_RESULTS.md`.

## Próximos pasos

1. Mantener ambos targets compilables; implementar y auditar journal de epoch/auth antes de desbloquear movimiento.
2. Suite web completa V2 y capturas de escritorio/móvil verificadas.
3. Revisar archivos staged, ignorados y secretos; actualizar documentación.
4. Commit organizado y push normal a `main`; comprobar GitHub Actions.
5. Crear y desplegar EWOK en Vercel; validar URL y alias `ewok.vercel.app` si disponible.
6. Mantener deshabilitado el movimiento físico hasta cerrar brechas de seguridad y validación del robot.