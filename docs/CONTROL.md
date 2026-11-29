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
