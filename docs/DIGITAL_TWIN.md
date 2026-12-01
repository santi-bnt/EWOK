# Gemelo digital EWOK V2

## Geometría que debe entregar CAD

El GLB final se desarrollará fuera de este repositorio. EWOK V1 se conserva solo como referencia histórica y no forma parte del gemelo V2. La aplicación debe cargar una ruta configurable cuando exista `ewok-v2.glb`; mientras tanto conserva el avatar de simulación simplificado y lo identifica como modelo provisional.

## Contrato de articulaciones

El nodo raíz recomendado es `ewok_root`. Nueve nodos móviles estables deben tener identificadores semánticos, independientemente de sus nombres visuales:

| Identificador lógico | Tipo | Componente |
|---|---|---|
| `front_left_hip` | Activa | SG90 de pata frontal izquierda |
| `front_right_hip` | Activa | SG90 de pata frontal derecha |
| `rear_left_hip` | Activa | SG90 de pata trasera izquierda |
| `rear_right_hip` | Activa | SG90 de pata trasera derecha |
| `head_yaw` | Activa | SG90 de giro horizontal de cabeza |
| `front_left_knee` | Pasiva | Tornillo M3 + ligas elásticas |
| `front_right_knee` | Pasiva | Tornillo M3 + ligas elásticas |
| `rear_left_knee` | Pasiva | Tornillo M3 + ligas elásticas |
| `rear_right_knee` | Pasiva | Tornillo M3 + ligas elásticas |

El manifest debe especificar pivote local, eje de giro, unidades, límites visuales CAD y geometría de segmentos. Esos límites no equivalen a límites de seguridad del servo y no se usan para calibrarlo.

## Semántica de simulación

La consigna angular activa se toma del núcleo de control. El ángulo de rodilla es una salida estimada del modelo geométrico parametrizado y de la hipótesis elástica seleccionada; nunca se llama medido. Longitudes, rigidez, precarga, masa y fricción no se conocen hasta recibir CAD y medir materiales, por tanto deben seguir como parámetros sin valor operativo validado. No existe cálculo de contacto, equilibrio o locomoción física en este gemelo inicial.

La carga del GLB debe validar los nueve identificadores antes de iniciar la animación y fallar de forma segura a la representación provisional si falta un nodo, el archivo o la ruta. El modo hardware continuará separado del modo simulación.

## Manifest declarativo

`web/src/twin/ewokV2Manifest.ts` mantiene el contrato tipado y la lista de nueve articulaciones aunque el GLB no exista todavía. `EWOK_V2_MODEL_MANIFEST` declara `/models/ewok-v2.glb`, unidades SI y los nodos lógicos esperados. `glbNodeName`, `pivotLocalM`, `axisLocal` y `visualLimitsRad` permanecen `null` hasta que el CAD V2 aprobado defina el mapeo y la geometría. Los límites visuales nunca se reutilizan como calibración ni límites de seguridad.

El validador de nodos marca incompleto el modelo mientras falte cualquier mapeo. Las rodillas llevan `estimatedOnly: true`; el manifest no define realimentación ni valores de resorte. La UI conserva el avatar geométrico de simulación y no intenta descargar el archivo ausente. No se agrega Three.js hasta disponer del CAD y de la convención validada de unidades, ejes y pivotes.
