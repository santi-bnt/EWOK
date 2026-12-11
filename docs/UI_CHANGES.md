# UI changes, solicitudes y preferencias

## Preferencias vigentes

- Identidad “Sand & Copper”, cálida, amable y premium; mascota robótica, no panel industrial.
- Claro/oscuro/automático, responsive, contraste accesible, movimiento sutil y reducible.
- Navegación útil, acciones funcionales, texto conciso; rojo reservado para STOP/crítico.
- Separación visible entre simulación y hardware.

## Historial

- 2026-11-29: documento inicial; no se recibieron correcciones visuales adicionales.
- 2026-11-29: Studio ahora actualiza consignas simuladas por articulación y muestra señal EMA calculada con frecuencia de corte; tema automático sigue el sistema operativo.
- 2026-11-29: Se agregó favicon EWOK, nombres accesibles a la navegación móvil y se elevó el tamaño de textos pequeños para mejorar lectura.
- 2026-11-29: Los movimientos simulados ahora requieren ARM explícito; STOP permanece accesible. Las frases “mira a la izquierda/derecha” ajustan el ángulo ordenado de cabeza.
- 2026-11-29: Studio ahora muestra respuesta temporal y frecuencial del IIR y curvas coordinadas de referencia, velocidad y aceleración. Los gráficos usan el núcleo de control y conservan la etiqueta de simulación, sin aplicar filtrado extra a la marcha.
- 2026-11-29: Diagnostics incorpora mapa eléctrico interactivo por capa con presupuesto de corriente editable; valores eléctricos faltantes aparecen como desconocidos y se advierte no alimentar los servos desde la KL25.
- 2026-11-29: Diagnostics incorpora un mapa eléctrico interactivo por capas con presupuesto editable y advertencias. Se mantienen siete secciones y se marca el modo como simulado/preliminar; los pines del ESP32 quedan pendientes por variante de placa.
- 2026-11-29: La navegación móvil recibió nombres accesibles para iconos sin texto y se revisó el mapa en escritorio y móvil; se corrige compresión del cálculo de corriente en tablet.
- 2026-12-01: El avatar de Home/Play ahora representa la silueta V2 cuadrúpeda baja y alargada: cinco articulaciones activas conceptuales, rodillas pasivas esquemáticas, pies planos, OLED monocroma y cola USB-C. Lleva etiqueta de ilustración provisional; no usa CAD ni el GLB histórico.
- 2026-12-01: La etiqueta de ilustración V2 se mantiene legible en Home móvil dentro del rótulo de EWOK; la vista conserva el estado explícito de simulación.
- 2026-12-03: Home, Play y Studio sustituyen la ilustración provisional por el candidato GLB suministrado más reciente con orejas y nueve pivotes nombrados. Se conserva el archivo binario sin modificar y se carga sin escala adicional. Three.js/React Three Fiber sincroniza los cuatro pares de marcha con `packages/control`, anima cabeza y cuatro rodillas estimadas, permite órbita/zoom y muestra una OLED monocromática 128×64.
- 2026-12-03: Home, Play y Studio integran el GLB suministrado con nueve pivotes nombrados, sin alterar el archivo ni escalarlo. La pantalla OLED recibe UV en una copia de geometría en memoria. El manifiesto original V2.2 se integró el 2026-12-04 y define ejes, pivotes y límites visuales.
- 2026-12-03: Playwright guardó capturas de Home, Play y Studio en escritorio y móvil bajo `artifacts/ewok-v2-*-*.png`. El mesh OLED no incluía UV; se generó un atributo UV en una copia en memoria de su geometría sin alterar los vértices ni las dimensiones del GLB.
# 2026-12-04 — refinamiento final del gemelo móvil

- El área 3D de Home en móvil ahora comienza bajo las acciones y termina antes de la barra de estado; se elimina la etiqueta flotante redundante. Se confirmó en Playwright y en `artifacts/ewok-v2-home-mobile.png`.
- Se fija Three.js en `0.182.0` compatible con React Three Fiber 8 y se usa VSM para las sombras; esto elimina avisos de APIs Three.js retiradas en el navegador.
- La simulación sigue rotulada y el GLB se entrega sin alterar su archivo fuente ni escala.

- 2026-12-04: Se conectó el gemelo al manifiesto original EWOK V2.2. Studio limita controles con sus rangos visuales; las rodillas muestran ángulo estimado absoluto a partir de neutral 35° y delta relativo. Las siete secciones y el diseño general no cambiaron.

## 2026-12-10 - EWOK variant selector

- Mini V3 is selected by default and marked in development/CAD pending; its view neither loads nor imitates geometry.
- Original V2.2 remains selectable and retains its original GLB/manifest twin.
- Changing variant clears simulated ARM and references; the selection persists locally.
- Studio and Diagnostics show what each profile supports and do not invent Mini pins, calibration, or available hardware. Sand & Copper appearance and all seven app sections are retained.
- The selector label is visually hidden but remains accessible, so it does not collide with header controls.
- Mini Home mobile places its CAD-pending card in normal flow; the card no longer overlaps the status row. Original keeps its prior twin layout.
- Production checked at 1440x1000 and 390x844; screenshots are `artifacts/ewok-mini-home-production.png` and `artifacts/ewok-mini-home-mobile-production.png`. Original V2.2 selection was also checked on the deployed app.
- Mini Home en m?vil coloca el estado de CAD en flujo normal; la tarjeta ya no se superpone con la fila de estado. El gemelo Original conserva su layout.
