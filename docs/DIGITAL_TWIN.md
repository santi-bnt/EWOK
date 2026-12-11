# Gemelo digital EWOK V2.2

## Fuente autoritativa

`ewok-v2.manifest.json` es el manifiesto original recibido para el CAD EWOK Proporciones V2.2. El frontend lo importa directamente; no existe una copia transformada que pueda divergir. El modelo servido en `web/public/models/ewok-v2.glb` conserva SHA-256 `b951db5a2377fc13ead34a93225d5eee03fdcd4fd944ee539979a6f16b8043fb`. No se modifica ni escala el GLB.

El manifiesto declara raíz `ewok_root`, unidades metros, ejes `forward=+X`, `up=+Y`, `right=+Z`, y límites de caja `min=[-0.0882000029,0,-0.0735999994]`, `max=[0.0910600004,0.1676528827,0.0735999994]` m. Dimensiones X×Y×Z: `0.1792600033 × 0.1676528827 × 0.1471999988 m` (aprox. `179.260 × 167.653 × 147.200 mm`). Estas son dimensiones del modelo de proporciones, no cotas de fabricación.

## Contrato de articulaciones

La escena contiene nueve nodos móviles: cinco activos y cuatro pasivos estimados. Hips y rodillas rotan sobre Z local; la cabeza rota sobre Y local. El manifiesto suministra pivotes locales exactos y límites visuales en radianes; la aplicación los convierte a grados y limita cada referencia a esos valores. No hay conversión a PWM ni uso en firmware.

Las caderas tienen límites visuales ±15° y neutral 0°. La cabeza tiene límites visuales ±35° y neutral 0°. Las cuatro rodillas tienen neutral exportado de 35° y límites de referencia de −20° a +30° relativos a esa pose; Studio muestra el ángulo absoluto estimado de 15° a 65°. Una referencia de rodilla `β` se aplica como `δ = β − 35°`; la transformación Three.js es `q = q_exportada · q_eje(δ)`. Por tanto, delta cero conserva exactamente la pose exportada y no vuelve a sumar 35°.

Los pivotes se instalan como wrappers en memoria en los `pivotLocalM` del manifiesto. El hijo se traslada por el opuesto del pivote para conservar su transformación mundial neutral. En cada carga se comparan las cajas del modelo antes y después; una diferencia superior a 1e−6 m causa fallback. Se verifica también que la jerarquía de nueve nodos coincide con los padres declarados.

## Cabeza, orejas y OLED

`ear_left` y `ear_right` son piezas fijas hijas del conjunto `head_yaw`; no tienen pivote ni control independiente y siguen el giro de cabeza. `oled_window` también sigue a la cabeza.

La pantalla lógica es monocromática de 128×64. Su normal local del manifiesto es +X y su área activa es 0.021744×0.010864 m. La textura se mapea sobre una copia en memoria de la geometría OLED, sin modificar vértices del GLB. El eje vertical de pantalla es +Y; el horizontal hacia la derecha del observador frontal es `up × normal = −Z`. La carga valida las dimensiones UV contra el manifiesto y fija explícitamente `CanvasTexture.flipY`.

## Límites de uso

Los límites del manifiesto son visuales, no límites mecánicos ni calibración. El propio manifiesto identifica este modelo como referencia proporcional y advierte que no es geometría de fabricación; la cabeza y su montaje no están validados físicamente. La simulación no mide ángulos, contacto, tensión de ligas, carga ni locomoción. Las rodillas son estimadas. No habilita movimiento remoto.

## EWOK Mini V3 profile

The app includes an integration state identifying Mini as the main variant in development and explicitly says CAD is pending. It does not load V2.2 GLB, use EWOK_V1, or create replacement geometry. No Mini manifest will be added until CAD provides authoritative pivots and dimensions. Future joint visualization must use that contract; passive knees remain labeled estimated, never measured. Original V2.2 twin remains under its own profile.
