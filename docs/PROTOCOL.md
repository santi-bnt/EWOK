# Protocolo Web–ESP32–KL25

## Capas

La aplicación envía órdenes autenticadas a la ESP32; esta valida acceso/formato y retransmite por UART. La KL25 valida nuevamente y es autoridad de seguridad/control. No aceptar comando de movimiento en la KL25 sin armado vigente.

## Requisitos de wire protocol

- Versión explícita, longitud acotada, tipo, contador/nonce, payload y CRC-16 para UART.
- ACK/NACK asociado a secuencia; mensajes malformados, repetidos/antiguos y fuera de límites se rechazan.
- STOP tiene camino prioritario independiente de cola de trayectorias.
- Watchdog/timeout cancela movimiento; reconectar nunca rearma por sí mismo.
- Autenticación/autorización para canal Wi-Fi; checksum CRC no es autenticación criptográfica.
- Documentar framing, byte order, polinomio/init/xor/reflection de CRC, límites y errores antes de afirmar interoperabilidad.
- El firmware inicial usa secuencias u16 con comparación de media ventana dentro de un arranque. Tras reset se limpia el historial; el enlace aún necesita una época/sesión fresca o handshake autenticado para descartar mensajes capturados antes de reiniciar.
- La KL25 consume secuencias frescas de comandos estructuralmente válidos aunque responda NACK por armado, calibración o valor; así el mismo número no se vuelve ejecutable después de un cambio de estado. STOP/DISARM se procesan antes de la ventana para conservar prioridad.
- HEARTBEAT usa operación `0x04`, payload vacío, secuencia fresca y se acepta únicamente armado. Renueva el watchdog sin modificar movimiento; el host debe emitirlo periódicamente mientras permanezca armado. Timeout de desarrollo no es garantía de seguridad validada.
- El puente envía DISARM de mejor esfuerzo al caer Wi-Fi si UART sigue disponible; en el cierre de sesión por cliente el adaptador debe llamar `ewok_bridge_peer_disconnected` para descartar bytes parciales. Tras reconectar no hay reenvío ni rearme automático.

## Restricción de navegador

Una página HTTPS pública no puede asumir acceso directo a dispositivos HTTP locales: mixed content, CORS y permisos de red local varían. Mantener simulación local y diseñar conexión mediante origen seguro/configuración explícita, sin atajos que desactiven seguridad del navegador.

## Protocolo UART v2 y anti-replay tras reset

La trama v2 es binaria, enteros little-endian: `A5 5A | version:u8=2 | type:u8 | session_id:u64 | sequence:u16 | payload_length:u16 | payload | crc16:u16`. El CRC-16/CCITT-FALSE cubre desde version hasta el último byte de payload; sync y CRC quedan fuera. Payload máximo: 64 bytes. La cabecera mide 14 bytes y el overhead completo 18. El v1 se rechaza.

`session_id` es el epoch monotónico de arranque asignado por la KL25. Antes de iniciar el gate, la integración de placa debe incrementar y confirmar de forma atómica un contador persistente y pasar el valor no cero a `ewok_safety_init`. Valor cero, lectura/corrupción o fallo de escritura deben dejar el gate sin sesión y rechazar todos los comandos remotos. The portable journal v2 exists, but a KL25 FlashIAP adapter and physical validation remain pending. Si el contador llega a su máximo, la placa debe fallar cerrado, no reutilizar epochs.

Los comandos de movimiento/control requieren el `session_id` actual y secuencia nueva. STOP/DISARM son excepciones idempotentes que la KL25 prioriza incluso con epoch antiguo/no disponible para que una sesión desactualizada no bloquee la parada; por ello solo deben considerarse acciones seguras y nunca habilitan el armado. Un NACK `STALE_SESSION` responde con el epoch KL25 activo en su cabecera para que el host pueda sincronizarse; ACK/NACK/STATUS son la fuente de sesión para el bridge. El bridge conserva el mayor epoch observado, evita volver a un ACK retrasado y solo manda DISARM al caer Wi-Fi si ya conoce un epoch actual; si aún no lo conoce, el watchdog local es el respaldo.

Esto evita aceptar tramas capturadas en un arranque anterior siempre que el contador persistente no retroceda ni se restaure. **No proporciona autenticación criptográfica**: el epoch es público y CRC solo detecta corrupción. Sin un secreto persistente o un canal autenticado con MAC, un emisor que vea el epoch actual puede fabricar una orden dentro de la sesión. La implementación actual no incluye TLS, MAC de UART ni el driver persistente de la KL25; no declarar autenticación segura ni anti-replay físico completo hasta integrar y auditar esos elementos.


## HMAC contract under evaluation (not integrated into active UART)

`firmware/security/ewok_auth.c` verifies HMAC-SHA256 over canonical versioned fields: type, device ID, persistent epoch, challenge, strict sequence, length, and payload. It complements rather than replaces frame CRC. The challenge is derived from the per-device key and newly committed epoch, avoiding a fabricated KL25 TRNG. Sequence state advances only after a valid MAC. Host tests cover RFC 4231, tampering, replay, and epoch changes.

The active `firmware/protocol` frame still has no MAC and neither ESP32 nor KL25 uses this contract. Do not send remote motion until end-to-end authentication, FlashIAP epoch persistence, secret provisioning, and fail-closed reset/timeout handling are integrated. Keys stored in flash/NVS can be extracted physically without a secure element; restoring both old journal banks also lacks a protected anti-rollback anchor.

## Mini V3 connectivity status

`firmware/esp32-mini` is a separate single-ESP32 target, but it currently exposes no motion command interface. Status and expression endpoints do not transport joint commands; `/api/motion` remains blocked. The portable HMAC module is compiled, but no authenticated Mini motion session is integrated because that path must remain unavailable. Do not interpret local UI authentication as cryptographic command authorization. Original retains its UART protocol and documented limitations. Any future Mini API must be versioned and authenticated with anti-replay before remote movement is considered.
