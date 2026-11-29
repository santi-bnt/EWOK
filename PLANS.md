# Plan de desarrollo EWOK

## Estado

| Fase                       | Estado                                                        | Criterio de aceptación                                                                                                                               |
| -------------------------- | ------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------- |
| 0. Fundamentos             | Completa                                                      | Estructura, contratos, documentos, identidad y alcance claros.                                                                                       |
| 1. Núcleo de control       | Implementada; integración/auditoría pendiente                 | Núcleo puro y testeable, límites, STOP/estados y análisis matemático documentados.                                                                   |
| 2. Cinemática y locomoción | Pendiente                                                     | Referencias parametrizadas por pata y fases; sin prometer desplazamiento físico.                                                                     |
| 3. Protocolo y ESP32       | Núcleo portable implementado; integración física pendiente    | Tramas versionadas, CRC-16, ACK/NACK, validación, auth y seguridad de reconexión.                                                                    |
| 4. Firmware NXP            | Pendiente                                                     | HAL desacoplada, PWM/UART/I²C/OLED/timer, toolchain y pines verificados.                                                                             |
| 5. Aplicación web          | Implementada; integración hardware pendiente                  | Vistas previstas, Sand & Copper, tema, navegación accesible y controles útiles.                                                                      |
| 6. Gemelo digital y Studio | Herramientas simuladas iniciales; gemelo cinemático pendiente | Cinco referencias controlables, señal EMA, fallos y STOP en simulación; vincular articulaciones a la representación y motor de marcha aún pendiente. |
| 7. Personalidad y voz      | Experiencia web inicial implementada; OLED firmware pendiente | Expresiones mono 128×64 y comandos de voz deterministas con alternativa manual.                                                                      |
| 8. Integración y auditoría | Pendiente                                                     | Pruebas disponibles, auditoría visual/seguridad y limitaciones documentadas.                                                                         |
| 9. Preparación física      | Bloqueada por hardware                                        | Procedimientos reproducibles; solo validación cuando mecanismo/componentes estén montados.                                                           |

## Orden de integración

1. Cerrar fundamentos y contratos del workspace.
2. Integrar en paralelo control, aplicación y protocolo/firmware en directorios separados.
3. Revisar interfaces, ejecutar pruebas y corregir incompatibilidades.
4. Continuar fases técnicamente posibles sin hardware; registrar bloqueos físicos sin simular su resolución.

## Criterios globales

- Ningún comando web acciona hardware salvo que exista enlace real autenticado y armado explícito.
- Simulación marcada en toda vista que la use.
- STOP cancela referencias antes de cualquier suavizado; parada de trayectoria, PWM y energía se describen como acciones distintas.
- Reproducibilidad: comandos ejecutados y resultados concretos anotados en `docs/TEST_RESULTS.md`.
- Sin secretos, sin reutilizar TUKI y sin valores mecánicos supuestos como calibración válida.
