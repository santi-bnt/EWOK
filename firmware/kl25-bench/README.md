# FRDM-KL25Z — firmware de banco aislado

Este target es independiente de `firmware/kl25`: no tiene Wi-Fi, protocolo remoto ni control de locomoción. Solo expone un SG90 en PTE29 / TPM0_CH2 / J10-9. Arranca desarmado, con PWM a cero, sin límites ni pulsos de calibración por defecto. El rango se introduce manualmente en microsegundos y solo permanece en RAM; no representa ángulos ni se guarda como calibración permanente.

## Compilar

Desde la raíz del repositorio, con PlatformIO Core y toolchain Mbed 6.17 instalados:

```powershell
python -m platformio run -d firmware/kl25-bench
```

Las regresiones de seguridad de arranque pueden ejecutarse en el host:

```powershell
python -m pytest firmware/kl25-bench/tests -q
```

Para usar el monitor serial:

```powershell
python -m platformio device monitor -d firmware/kl25-bench -b 115200
```

El código usa la consola Mbed asignada por el target a PTA2 TX / PTA1 RX (UART0, OpenSDA VCOM), no comparte los pines UART1 de producción. Confirmar el puerto COM que enumera la placa.

## Interfaz OpenSDA y flasheo

La interfaz OpenSDA vive en otro MCU y se actualiza por separado de la aplicación KL25. No se verificó qué versión está instalada en una placa física.

1. Conecta solo la FRDM-KL25Z al puerto SDA/OpenSDA, sin servo ni fuente externa.
2. En arranque normal, verifica si aparece el disco Mbed (a veces etiquetado con el nombre de la placa) y abre el archivo `MBED.HTM` si existe para identificar la interfaz.
3. Para inspeccionar OpenSDA, desconecta, mantén SW1/RESET, conecta de nuevo al puerto SDA y suelta RESET. El disco `BOOTLOADER` es el bootloader de OpenSDA. Abre `SDA_INFO.HTML` para leer el nombre/versión de la aplicación OpenSDA instalada.
4. **No copies `firmware.bin` al disco `BOOTLOADER`.** Ese disco solo recibe la imagen `.SDA` compatible cuando se actualiza la interfaz OpenSDA. Para flashear el MCU KL25, vuelve al modo normal; copia `firmware/kl25-bench/.pio/build/frdm_kl25z_bench/firmware.bin` al disco de programación Mbed que aparezca (normalmente `MBED`) y pulsa RESET para cargarlo. Si el disco Mbed no aparece, detente: la interfaz instalada no confirma programación drag-and-drop; usa una herramienta CMSIS-DAP compatible solo después de identificar la aplicación OpenSDA.
5. Comprueba el puerto VCOM después de reiniciar. La versión real instalada y el flasheo solo quedan verificados al hacer estos pasos en la placa concreta.

NXP describe `BOOTLOADER` como el modo para cambiar la aplicación OpenSDA y Mbed describe el disco Mbed como el destino de `.bin`; los nombres pueden variar entre revisiones/aplicaciones. Referencias: [NXP FRDM-KL25Z Quick Start Guide](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/kinetis/7578/1/FRDM-KL25Z%20Quick%20Start%20Guide%20%28Rev%201.0%29.pdf), [Mbed FRDM-KL25Z downloading](https://os.mbed.com/platforms/KL25Z/).

## Conexiones exactas

La placa debe estar desenergizada al cablear.

| Prueba | Pin KL25 / header | Cableado |
|---|---|---|
| PWM de un SG90 | PTE29 / TPM0_CH2 / J10-9 | Solo señal del servo; inicia en duty cero. |
| Servo GND | GND de la placa, header identificado en la serigrafía | Tierra común con la fuente externa del servo. |
| Servo V+ | Rama de alimentación externa del servo | **Nunca** desde el pin 3V3/5V o I/O de la KL25. Verificar tensión, polaridad, limitación de corriente y corriente de bloqueo del SG90 usado. |
| Loopback UART1 TX | PTE0 / J2-18 | Jumper temporal a PTE1/J2-20, con placa apagada. |
| Loopback UART1 RX | PTE1 / J2-20 | Extremo receptor del jumper desde PTE0/J2-18. Retirar jumper al acabar. |
| I²C1 SDA | PTC11 / J1-15 | Solo después de verificar tensión y pull-ups del módulo OLED. |
| I²C1 SCL | PTC10 / J1-13 | Solo después de verificar tensión y pull-ups del módulo OLED. |

La consola local VCOM usa PTA2 TX y PTA1 RX según `PinNames.h` del target Mbed. No hay conexión ESP32 en este firmware. El orden del constructor Mbed I²C es SDA, SCL.

## Orden de pruebas de banco

1. **Sin actuador:** compila y flashea; abre VCOM a 115200; escribe `HELP`, `STATUS`, `STOP`. Debe informar `DISARMED`, PWM `off`, límites sin definir.
2. **UART1 aislado:** apaga la placa; conecta J2-18 a J2-20; enciende sin cargas y ejecuta `UART TEST`. Retira jumper apagando la placa. PASS solo significa eco local del texto de prueba.
3. **I²C:** con V+ de servo desconectada, conecta el OLED tras verificar el módulo/cableado; ejecuta `I2C SCAN`. Introduce únicamente la dirección 7-bit observada en `OLED SSD1306 <addr7>` si el controlador se identificó como SSD1306 compatible. La pantalla no se considera verificada por ACK solamente; comprobar visualmente el patrón y apagarla con `DISPLAY OFF`.
4. **PWM sin mecanismo:** desconecta alimentación, retira horn/enlace/cuerpo del servo. Conecta señal J10-9 y GND común; deja V+ del servo apagada. Revisa modelo/ficha del servo y ajusta una fuente externa con corriente limitada. Si no hay especificación identificable del servo, no continúes con energía.
5. **Calibración incremental:** alimenta solo el SG90 descargado. Consulta la ficha del modelo/lote exacto y determina el recorrido permitido con horn y enlace retirados; no se suministran ángulos ni pulsos por defecto. Introduce `LIMITS <min_us> <max_us> <modelo>@<referencia_de_ficha> CONFIRMED` con valores derivados de esa documentación y de la calibración local sin carga. `CONFIRMED` es una atestación del operador; el firmware no puede comprobar el fabricante, la ficha ni la calibración. Valores malformados borran los límites previos en RAM. Ejecuta `ARM <start_us>` con `start_us` dentro del intervalo; el primer pulso puede mover el eje inmediatamente. Después usa `RAMP <target_us>`: el firmware cambia 1 µs cada 20 ms, limita cada ARM a 30 s y apaga PWM al terminar. Una sesión ya activa no admite otro ARM. STOP/DISARM se atienden al recibir el token, sin esperar salto de línea, desactivan PWM y borran referencias/rampas. Observa ruido, atascamiento o corriente anormal; escribe `STOP` en cuanto aparezca. `STOP` solo deshabilita señal PWM: corta también la fuente externa para retirar energía.
6. **Tras desmontar la prueba:** envía `STOP`, apaga y desconecta V+ antes de manipular. La interfaz no guarda la calibración ni habilita el firmware de producción.

## Límites de la prueba

Sin horn y sin mecanismo solo se prueba la cadena eléctrica de un servo descargado. Con el horn puesto ya hay carga/riesgo mecánico y la prueba necesita topes y recorrido aprobados del CAD real. El comando local no mide posición del servo; `pulse_us` es una señal ordenada, nunca medida. No probar los cinco servos simultáneamente, marcha, estabilidad ni locomoción con este target. No hay parada física cableada en la KL25; la fuente externa debe permitir corte manual accesible.

Los módulos `UART TEST`, `I2C SCAN`, `OLED SSD1306` y PWM son pruebas separadas. Su build no afirma validación eléctrica/física ni verifica OpenSDA instalado.
