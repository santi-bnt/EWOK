# EWOK Mini V3 — firmware profile en desarrollo

Este perfil es independiente de `firmware/kl25` y del puente `firmware/esp32`. El target compila para PlatformIO `esp32dev`, incluye directamente el mismo núcleo C99 de control/runtime, el verificador HMAC portable y el generador compartido de expresiones OLED. No sustituye ni modifica el firmware del EWOK Original V2.2.

## Estado del perfil

- Controlador previsto: ESP32 único.
- Articulaciones de referencia: cinco SG90 activos (cuatro patas y cabeza); cuatro rodillas pasivas estimadas.
- Hardware futuro declarado: OLED blanca 0.96 in 128×64 y alimentación USB-C.
- Integración CAD: pendiente. Este target no declara dimensiones, articulaciones CAD, ejes ni límites visuales de EWOK Mini.
- GPIO PWM, GPIO I²C, controlador/dirección OLED, variante de placa, alimentación y calibración: sin asignar y sin validar.
- `EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED=0` es obligatorio. No se inicializan LEDC, PWM ni I²C. El endpoint de movimiento responde HTTP 423.
- `ewok_runtime_init` recibe configuración vacía y debe fallar cerrado. No se avanza una trayectoria ni se escribe a una salida física.
- La expresión OLED se genera como buffer monocromático en RAM. El firmware informa `oled_bus_written=false`; no afirma que exista pantalla conectada.

## Compilación

Desde la raíz del repositorio:

```powershell
pio run -d firmware/esp32-mini
```

El primer arranque requiere provisión por USB serial, sin valores compilados en el binario:

```text
SETAP <ssid> <wpa2-password-12..63> <token-32..63>
```

La página local usa HTTP Basic sobre el AP WPA2; no es una implementación TLS ni autoriza movimiento. No conectar servos, OLED ni alimentación externa basándose en este perfil. El uso físico requiere escoger placa y módulos, revisar sus hojas de datos, asignar pines sin conflictos, verificar alimentación/PWM/I²C y completar calibración supervisada.

## Núcleo compartido

`shared_core.cpp` compila `ewok_control.c`, `ewok_runtime.c`, `ewok_expression.c` y `ewok_auth.c` desde sus rutas fuente originales. Así el Mini no mantiene copias divergentes de interpolación quintica, filtros, límites, runtime de cinco articulaciones, HMAC ni rasterizado de expresiones. El journal y autenticación de comandos aún no se integran a la interfaz de movimiento; dicho movimiento permanece bloqueado.
