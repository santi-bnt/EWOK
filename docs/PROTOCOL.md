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
