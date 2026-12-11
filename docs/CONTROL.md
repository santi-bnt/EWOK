# Núcleo de control

## Alcance y modelo

Cinco servos de posición ordenada (cuatro patas con un grado de libertad cada una y giro de cabeza). No hay medida angular externa. `q_cmd` es consigna; `q_est` solo podrá ser una predicción explícita del modelo; `q_meas` no existe con el hardware base.

## Algoritmos candidatos

Implementar solo donde resuelvan una necesidad observada: zona muerta/histéresis para entradas ruidosas; saturación y límites de velocidad/aceleración para referencias; interpolación (lineal o cúbica) para secuencias; generador periódico con desfases para gait; media exponencial/IIR solo en señales no críticas. Sin cascadas por defecto.

## Requisitos de documentación por algoritmo

Registrar ecuación, parámetros, frecuencia de muestreo, retardo, estabilidad, coste y aplicación. El IIR digital de un polo usa `y[n]=αx[n]+(1−α)y[n−1]`, `p=1−α`. Para que `f_c` sea exactamente el punto digital de −3 dB, `Ω_c=2πf_c/f_s`, `s=sin(Ω_c/2)` y `α=2s/(s+√(1+s²))`, con `0<f_c<f_s/2`. La magnitud es `|H(e^{jΩ})|=α/√(1+p²−2p cosΩ)` y alcanza `1/√2` en `Ω_c`. El polo `p` está en `(0,1)`, así que el filtro es estable. El retardo de grupo depende de frecuencia: `τ_g(Ω)=(p cosΩ−p²)/(1−2p cosΩ+p²)` muestras, o `τ_g/f_s` segundos; en DC tiende a `p/(1−p)` muestras. Coste: una multiplicación y suma por muestra. Para una media móvil de N muestras, el retardo lineal de baja frecuencia es `(N−1)/(2f_s)`.

## Prioridad

STOP cancela la trayectoria antes de filtrar/interpolar. Distinguir STOP lógico, deshabilitar PWM y desconexión física de alimentación. Watchdog y timeout detienen y dejan el sistema desarmado.

## Núcleo TypeScript implementado

`packages/control/src/index.ts` implementa zona muerta lineal reescalada, EMA, pasa bajas IIR de un polo, limitador de velocidad, blending quintico, referencias sinusoidales por pata, validación de consignas y modelo lógico de seguridad. El IIR aplica el diseño digital exacto de arriba; `H(z)=α/[1−(1−α)z⁻¹]`. Las pruebas verifican magnitud −3 dB en `f_c` y estabilidad. El retardo se calcula con la expresión dependiente de frecuencia; la latencia total del sistema también depende de muestreo, tareas y actuador y aún no se ha medido. Selección de `f_s`/`f_c` debe corresponder a medición del canal de entrada y latencia tolerable.

El limitador de velocidad impone `|Δq|≤v_maxΔt`; rechaza productos `v_maxΔt` fuera del rango numérico, y no limita aceleración/jerk ni modela el tiempo de respuesta real del SG90. El blending usa `s(u)=10u³−15u⁴+6u⁵`, `u=clamp(t/T,0,1)`, con velocidad y aceleración nulas en ambos extremos. La marcha produce referencias `q_i=c+A sin(φ+δ_i)` y solo coordina fase; no contiene contacto, balance, cinemática de pie ni modelo dinámico. Los desfases y límites siguen siendo parámetros a validar.

No se configuraron valores de tasa, cutoff, rapidez, amplitud, fase, offsets ni límites mecánicos como valores de operación del robot. La EMA y el IIR son alternativas y no se usan en cascada automáticamente. `SafetyController` es un modelo de software, no sustituye la seguridad autónoma de firmware.

## Validación

Pruebas de escalón, rampa, saturación, entradas NaN/inf, límites, discontinuidad de fase, timeout y STOP durante movimiento. No reportar locomoción física a partir de referencias calculadas.

## Gráficas del Studio

Las gráficas usan el núcleo `packages/control` y controles de simulación. No son datos medidos ni límites mecánicos. Los controles de amplitud, frecuencia y centro son consignas visuales; no calibran los SG90.

- Frecuencia de muestreo de las curvas: `f_s = 50 Hz`, el mismo valor de referencia usado en el diseño IIR anterior. Ventana: 2 s, `N = 101` muestras de `t_k = k/f_s`.
- Respuesta temporal: entrada escalón de 0° a la amplitud seleccionada en `t = 0.5 s`; se compara contra `OnePoleLowPass(f_s, f_c)` del núcleo. El filtro se reinicia a 0° y la gráfica ilustra el filtro por separado; no filtra ni retrasa las referencias de marcha.
- Respuesta frecuencial: para `p = 1 − α` y el coeficiente de diseño digital exacto `α`, se calcula `|H(e^{jΩ})| = α / sqrt(1 + p² − 2p cos Ω)` y se muestra `20 log10 |H|`. El eje de frecuencia es logarítmico entre `f_s/200` y Nyquist (`f_s/2`); el corte ajustable debe quedar bajo Nyquist.
- Referencia articular de las cuatro patas: `q_i(t) = c_i + A sin(2π f t + δ_i)`. `δ_i` procede de `gaitPhaseOffsets`: pares diagonales `[0, π, π, 0]` o patrón secuencial `[0, π/2, π, 3π/2]`. La cabeza permanece en su centro ordenado.
- Velocidad y aceleración son derivadas analíticas de esa referencia: `q̇_i = Aω cos(ωt + δ_i)` y `q̈_i = −Aω² sin(ωt + δ_i)`, con `ω = 2πf`. Unidades: grados por segundo y grados por segundo al cuadrado.

Los datos se recalculan desde los controles cada render. No se simulan dinámicas de motor, carga, contacto, tensión, error de posición ni realimentación del SG90. La respuesta idealizada no prueba estabilidad de marcha ni desplazamiento físico.

## Gemelo digital

El renderer de `web/src/twin/EwokTwin.tsx` consume los mismos `gaitPhaseOffsets`/`gaitReferences` que las curvas Studio y conserva el GLB sin escala adicional. La fase visual avanza con `φₖ₊₁ = wrap(φₖ + 2π f Δt)` usando delta de frame acotado a 50 ms. Cuatro rodillas pasivas se presentan como estimaciones según `θ̂_knee = b_knee − κ θ_hip`; `b_knee` es la consigna manual simulada y `κ` inicia en cero y se ajusta en Studio. Sin caracterización de ligas/masa/contacto esto no es un modelo físico ni una medición.

El gemelo digital aplica únicamente el contrato visual del manifiesto original EWOK V2.2: ejes, pivotes y límites definidos por ese archivo; la rodilla usa delta respecto a la pose exportada de 35°. La pantalla usa el área y normal declaradas, con UV agregadas a una copia en memoria porque el GLB no contiene UV. No se altera la fuente ni se envían estas referencias al firmware.

## Núcleo C portable y runtime KL25

`firmware/control/ewok_control.c` implementa las primitivas C99 compartidas con pruebas host; `ewok_runtime.c` mantiene cinco referencias y trayectorias quinticas. Para cada articulación usa `q(t)=q0+(q1-q0)(10u³−15u⁴+6u⁵)`, `u=t/T`, y elige `T=max(1.875·d/vmax, sqrt(5.773502691896258·d/amax), cbrt(60·d/jmax))`. Los límites V/A/J y la posición inicial son entradas obligatorias, no constantes mecánicas por defecto. La trayectoria no se filtra: evita retrasar el perfil temporal; IIR sigue disponible para señales no críticas, pero no se intercala en la consigna del servo.

`ewok_runtime_init` falla cerrado salvo que la fuente de arranque certifique estado inicial y calibración persistidos, y entregue límites válidos para las cinco articulaciones. `set_targets` valida todas las referencias y no sustituye parcialmente una trayectoria; `tick` avanza las cinco muestras con `dt` del llamador; STOP borra las trayectorias. La integración KL25 ya enlaza el módulo y maneja ARM como autorización sin movimiento. Hasta que exista un adaptador de flash que recupere pose, calibración y límites dinámicos, el gate permanece cerrado y PWM no se habilita. También falta mapear los extremos de pulso persistidos a `PwmOut`; la integración actual no emite pulsos.

El fixture `firmware/control/control_vectors.csv` es consumido por pruebas C y TypeScript para comparar limitadores y filtro. En compilación cruzada aislada con GCC ARM Cortex-M0+ `-O2`, `ewok_control.c` ocupó 5,240 bytes de `.text` y `ewok_runtime.c` 560 bytes; cada objeto informó `.data=0` y `.bss=0`. La instancia `ewok_runtime_t` ocupa 488 bytes de BSS en el ABI de esa toolchain. Estos tamaños excluyen integración, bibliotecas matemáticas, temporales de stack y enlazado final. No se midieron ciclos ni temporización en placa; production KL25 PlatformIO build passed locally; cycles, WCET, and physical timing remain unmeasured.


### KL25 runtime integration

`firmware/kl25/src/main.cpp` links `ewok_control.c` and `ewok_runtime.c`. The nominal 10 ms loop advances quintic references only when session, armed, and runtime-ready flags are true. ARM authorizes only; it creates no target. SET_JOINTS uses the runtime. STOP, DISARM, and timeout cancel the trajectory, invalidate the runtime pose, and disable PWM. A new motion therefore needs an explicitly validated starting pose; the old commanded reference is not treated as a measurement. The target has no FlashIAP adapter, calibration, initial pose, or persisted V/A/J limits, so runtime initialization fails closed and PWM remains disabled. SG90 position is not measured.

Separate Cortex-M0+ GCC `-O2` objects use 5,240 B `.text` for control and 560 B `.text` for runtime; one runtime instance is 488 B BSS. These are object-level figures, not final ELF usage. The loop is configured at 100 Hz; WCET, jitter, latency, and physical COP behavior have not been measured.

## Shared control core in EWOK Mini V3

The separate `firmware/esp32-mini` target directly compiles `ewok_control.c`, `ewok_runtime.c`, `ewok_expression.c`, and `ewok_auth.c` from `firmware/control` and `firmware/security`; it keeps no forks. Expressions produce a monochrome 128x64 framebuffer, and the KL25 SSD1306 renderer consumes that shared rasterizer. Mini currently generates the framebuffer in RAM only: it does not configure I2C or write to an OLED.

Mini initializes an empty, uncalibrated configuration and requires `EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED=0`; runtime does not advance and there are no PWM output calls. Compilation demonstrates that shared code builds with the ESP32 toolchain, not equivalent timing or physical behavior. Before enabling outputs, provide calibrated configuration and HAL, authenticated commands with anti-replay, timeout enforcement on outputs, pinout, and supervised PWM/power tests. Stored state is not treated as measured physical position.
