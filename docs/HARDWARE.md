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
