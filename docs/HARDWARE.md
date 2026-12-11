# Hardware y restricciones

## Componentes previstos

- Controlador: NXP FRDM-KL25Z.
- Puente inalámbrico: ESP32 clásico.
- Actuadores: 4 × SG90 patas y 1 × SG90 cabeza.
- Pantalla OLED I²C monocromática 128×64.
- USB-C por cola para alimentación.
- Sin Raspberry Pi ni sensores adicionales; sin micrófono físico.

## Arquitectura y responsabilidades

Web → Wi-Fi → ESP32 → UART → KL25 → PWM/servos y OLED. KL25 ejecuta control, límites, seguridad, PWM, temporización, expresiones y UART/I²C. ESP32 se limita a red, acceso, validación y retransmisión.

## Pendiente de confirmar físicamente

Pinout exacto y conflictos de multiplexación, frecuencia/resolución PWM, niveles UART/I²C, tierra común, consumo/picos y reguladores, alimentación de servos, distribución y desacoplo, corriente USB-C disponible, protección y comportamiento de brownout, montaje y recorrido mecánico. No alimentar los servos desde un pin de E/S. No asignar límites/offsets antes de calibración mecánica individual.

## Seguridad eléctrica

Determinar fuente de servos y dimensionarla con margen a corriente de bloqueo; establecer tierra común con lógica sin exceder límites de la placa; verificar niveles lógicos del ESP32 y KL25. STOP software no sustituye desconexión física de energía. Validación eléctrica requiere montaje real.

## Asignación preliminar de señales FRDM-KL25Z

La siguiente selección evita PTA0 (SWD clock) y PTA3 (SWD data). Se verificó contra el pinout oficial FRDM-KL25Z Rev. 2, el esquema Rev. E y el `PeripheralPins.c` del target Mbed. Es asignación de firmware/headers, no una instrucción para energizar servos: [NXP FRDM-KL25Z Rev. E schematic](https://www.nxp.com/downloads/en/schematics/FRDM-KL25Z_SCH_REV_E.pdf), [NXP quick reference card](https://www.nxp.com/docs/en/supporting-information/FRDM-KL25Z-Quick-Reference-Card.pdf), [PlatformIO board definition](https://docs.platformio.org/en/stable/boards/freescalekinetis/frdm_kl25z.html).

| Uso | Señal MCU / periférico | Header FRDM |
|---|---|---|
| SG90 pata 1 | PTE29 / TPM0_CH2 | J10-9 |
| SG90 pata 2 | PTE30 / TPM0_CH3 | J10-11 |
| SG90 pata 3 | PTE31 / TPM0_CH4 | J2-13 |
| SG90 pata 4 | PTD5 / TPM0_CH5 | J2-4 |
| SG90 cabeza | PTE21 / TPM1_CH1 | J10-3 |
| KL25 TX → ESP32 RX | PTE0 / UART1_TX | J2-18 |
| KL25 RX ← ESP32 TX | PTE1 / UART1_RX | J2-20 |
| OLED SCL | PTC10 / I2C1_SCL | J1-13 |
| OLED SDA | PTC11 / I2C1_SDA | J1-15 |

Los GPIO UART del ESP32 siguen pendientes: “ESP32 clásico” no identifica una placa/variante con el mismo mapeo y el firmware debe documentar el módulo seleccionado antes de fabricar el cable. PWM se inicia en duty 0. El controlador no tiene calibración individual verificada ni habilita movimiento.

## Presupuesto de corriente

La UI calcula `I_estimado = (5 × I_pico_SG90 + I_pico_lógica) × (1 + margen/100)` usando únicamente datos que introduce la persona usuaria. No se asignan valores predeterminados como especificación. Un cargador rotulado 5 V / 3 A no se da por válido frente a picos simultáneos: hay que revisar ficha del lote, caída de tensión, cable/conector, reguladores, protecciones y medir corriente con carga real. Servos se alimentan desde una rama externa dimensionada; GND de servo y lógica debe compartir referencia. No conectar las cinco líneas V+ de servo a la FRDM-KL25Z.


## Bench verification sequence

The independent one-servo target and exact wiring instructions are in `firmware/kl25-bench/README.md`. Order: flash the board without a servo; verify VCOM/STOP; UART1 loopback; I2C1 scan; OLED only after identifying module/controller/address; then one unloaded SG90 with horn removed, current-limited external supply, and pulse limits derived from the actual datasheet and supervised observation. Limits exist only in RAM and are not EWOK calibration. STOP disables PWM; also cut external servo power before handling. Do not connect five servos or test locomotion with this bench target.

The local bench firmware accepts `LIMITS <min_us> <max_us> <model>@<datasheet_ref> CONFIRMED`; this syntax does not validate the referenced document or prove calibration. The operator must use the exact SG90 variant's documented pulse range and establish a narrower unloaded travel locally. No default angles or pulse endpoints are supplied. Repeated ARM is rejected and all UART/I²C/OLED tests require the servo output off.

## EWOK Mini V3 (main profile in development)

Product requirements: one ESP32, four leg SG90s and one head SG90, four passive knees, white monochrome 0.96 inch 128x64 OLED, and USB-C power. Mini CAD has not been received. No manifest, dimensions, pivots, exact ESP32 board, GPIO, I2C/UART pins, OLED controller/address, or PWM/calibration endpoints have been assigned.

The five servos must not be powered from GPIO or the board regulator. USB-C, cable, connector, protections, regulators, logic current, and SG90 startup/stall current must be sized from exact component datasheets and measured on the assembly. Do not assume a supply labeled 5 V / 3 A supports simultaneous peaks. Power and common-ground topology need review before connection. Current Mini firmware compiles for generic `esp32dev` with outputs locked; that is not a pinout or electrical approval.
