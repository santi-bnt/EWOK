# Gemelo digital EWOK V2

## Fuente y fidelidad

`web/public/models/ewok-v2.glb` es una copia byte a byte del candidato más reciente recibido localmente, con SHA-256 `b951db5a2377fc13ead34a93225d5eee03fdcd4fd944ee539979a6f16b8043fb`. Contiene las orejas `ear_left`/`ear_right` y nueve nodos nombrados: cuatro caderas, cuatro rodillas y `head_yaw`. No contiene animaciones ni skin. La vista clona la escena en Three.js y no aplica ninguna escala ni sustituye la geometría.

El manifiesto mencionado junto con el adjunto, `ewok-v2.manifest.json`, no está disponible en el workspace. Por ello este GLB se identifica como el candidato más reciente, no como un V2.2 aprobado. No se fijan dimensiones, pivotes, ejes o límites mecánicos a partir de su ausencia. El sistema valida la presencia de los nueve nombres y conserva las matrices originales.

## Articulaciones y ecuaciones de la simulación

- Activas: `front_left_hip`, `front_right_hip`, `rear_left_hip`, `rear_right_hip`, `head_yaw`.
- Pasivas: `front_left_knee`, `front_right_knee`, `rear_left_knee`, `rear_right_knee`; siempre se etiquetan como estimadas.
- La marcha consume `gaitPhaseOffsets` y `gaitReferences` de `packages/control`, con fase `φₖ₊₁ = wrap(φₖ + 2π f Δt)`. La amplitud y frecuencia proceden de Studio; no se aplican filtros a la trayectoria renderizada.
- El modo de acoplamiento visual de rodilla usa `θ̂_knee,i = b_knee,i − κ θ_hip,i`, `0 ≤ κ ≤ 1`. `b_knee` es el ajuste manual de Studio y `κ` inicia en cero. Esto no representa rigidez de liga, carga ni posición medida.
- Para la visualización provisional se usa eje local Z en los nodos de las patas y Y en `head_yaw`, inferidos del marco Y-up y la geometría del candidato. Estos ejes deben ser confirmados contra el manifiesto antes de tratar la animación como contrato del CAD. No se envían al firmware.

## OLED, cámara y rendering

La expresión se dibuja en un canvas monocromático 128×64 y se aplica a `oled_window`. La malla fuente carece de UV, así que se clona en memoria y se agrega el mapeo usando sus coordenadas Y/Z existentes; no se cambian vértices, medidas ni archivo GLB. Orbitar y hacer zoom solo alteran cámara. Hay iluminación hemisférica/direccional y sombra del modelo. Los controles 3D están presentes en Home, Play y Studio, también en viewport móvil, y muestran fallback de carga.

## Límites

Toda postura y articulación de esta vista es simulada. Las rodillas son estimaciones; la orientación de pivotes depende de un eje visual aún no confirmado por el manifiesto. La vista no modela contacto, ligas, tolerancias, carga, tensión, consumo ni respuesta del SG90. No valida marcha real ni habilita movimiento físico.
