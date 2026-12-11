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

## D-009 — EWOK V2 y articulaciones pasivas

El gemelo distingue cinco consignas activas (cuatro caderas y giro de cabeza) de cuatro rodillas pasivas estimadas. El futuro modelo CAD V2 aportará nombres de nodo estables; EWOK_V1.glb no se usa como modelo de producción. Ninguna estimación de rodilla se presenta como medida.

## D-010 — Interfaz local del ESP32

El ESP32 sirve una interfaz local en su AP WPA2. El navegador carga esa interfaz desde el mismo origen para evitar depender de que una página HTTPS pública acceda por HTTP a una IP privada. La web pública de Vercel permanece en simulación; autenticación Basic por HTTP no equivale a TLS/MAC y el movimiento remoto sigue deshabilitado.

## D-011 — Fallo cerrado de KL25 hasta aprovisionamiento

El firmware de placa inicia con epoch cero y calibración inválida, por lo que ARM/SET_JOINTS/MOVE no puede habilitar actuadores. El núcleo de protocolo soporta binding a epoch persistente, pero aún falta integrar y probar un journal de flash con wear-leveling, recuperación de corte de energía y protección contra rollback, además del MAC de sesión. No habilitar operación física antes de esa integración.

## D-012 — Manifiesto V2.2 como contrato visual

El frontend importa el manifiesto original `ewok-v2.manifest.json`; dimensiones, jerarquía, pivotes, ejes y límites visuales provienen de ese archivo. Three.js crea pivotes wrapper en memoria y comprueba que la pose y caja neutrales coincidan con el GLB. Las rodillas se expresan como delta desde la pose exportada de 35°. El OLED usa su normal y dimensiones activas declaradas, y las orejas permanecen solidarias con la cabeza. No se edita ni escala el GLB y el contrato solo rige simulación: no es calibración ni habilita movimiento remoto.

## D-013 - Two official profiles, Mini is primary

The app starts with EWOK Mini V3 and keeps EWOK Original V2.2 selectable. Each profile has its own firmware path and model contract. Mini does not reuse the V2.2 GLB/manifest; if its CAD is unavailable, the view says it is in development. Switching profiles clears simulated arming and references so state cannot carry across architectures.

## D-014 - Single ESP32 Mini with outputs locked

`firmware/esp32-mini` is an independent target that directly compiles the portable C control/runtime, authentication, and OLED expression modules. The generic `esp32dev` build neither selects GPIO nor verifies a board. Outputs remain disabled until a specific module, validated power design, PWM, and calibration are physically verified. Mini does not replace or modify Original KL25+ESP32.
