# Decisiones de arquitectura

## D-001 — Control local en KL25

La KL25 es la autoridad para movimiento, PWM, OLED, temporización y seguridad. Un enlace inalámbrico o interfaz web no debe cerrar el lazo de movimiento.

## D-002 — ESP32 como puente de transporte

La ESP32 gestiona conectividad, autenticación/acceso, validación sintáctica y retransmisión de estados; no planifica ni genera movimiento.

## D-003 — Control desacoplado de hardware

El núcleo de control se valida en computadora sin SDK del fabricante. La capa de hardware implementará HALs para temporizadores/PWM/UART/I²C.

## D-004 — Simulación identificada

El gemelo inicial será geométrico y provisional. No constituye evidencia de locomoción física ni medición angular.

## D-005 — Sin realimentación ficticia

Los SG90 aportan control interno de posición, no lectura externa de ángulo. La interfaz diferenciará ordenada, estimada y medida; solo la primera existe en la configuración base.

## D-006 — Presupuesto de filtros conservador

Aplicar únicamente filtrado necesario en consignas ruidosas. El pasa bajas implementado usa cutoff digital exacto a −3 dB; EMA y IIR son alternativas, no cascada. STOP y límites duros preceden cualquier interpolación o filtro. Cuantificar retardo antes de activar filtros en un flujo de seguridad.

## D-007 — Seguridad al reconectar

Inicio desarmado. Desconexión/timeout cancela movimiento y exige rearme explícito después de reconectar.

## D-008 — Geometría y calibración no asumidas

Los límites mecánicos y offsets quedan configurables, pero sin valores de operación validados hasta medir el mecanismo ensamblado.
