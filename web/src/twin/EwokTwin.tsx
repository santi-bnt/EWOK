import React, {
  Component,
  Suspense,
  useCallback,
  useEffect,
  useMemo,
  useRef,
  useState,
} from 'react';
import { Canvas, useFrame, useLoader } from '@react-three/fiber';
import { Html, OrbitControls } from '@react-three/drei';
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { gaitPhaseOffsets, gaitReferences } from '../../../packages/control/src';
import {
  clampJointDeltaDeg,
  EWOK_V2_CONTROL_ORDER,
  EWOK_V2_MODEL_MANIFEST,
  getJointManifest,
  validateEwokV2JointNodes,
} from './ewokV2Manifest';

const ASSET = EWOK_V2_MODEL_MANIFEST.modelPath;
const JOINTS = EWOK_V2_CONTROL_ORDER;
const ROOT_BOUNDS = new THREE.Box3(
  new THREE.Vector3(...EWOK_V2_MODEL_MANIFEST.boundsM[0]),
  new THREE.Vector3(...EWOK_V2_MODEL_MANIFEST.boundsM[1]),
);
const MODEL_SIZE = ROOT_BOUNDS.getSize(new THREE.Vector3());
const MODEL_CENTER = ROOT_BOUNDS.getCenter(new THREE.Vector3());
const MAX_MODEL_DIMENSION = Math.max(MODEL_SIZE.x, MODEL_SIZE.y, MODEL_SIZE.z);
const CAMERA_POSITION: [number, number, number] = [
  MODEL_CENTER.x + MODEL_SIZE.x * 1.2,
  MODEL_CENTER.y + MODEL_SIZE.y * 0.5,
  MODEL_CENTER.z + MODEL_SIZE.z * 1.95,
];
const GROUND_Y = ROOT_BOUNDS.min.y - MAX_MODEL_DIMENSION * 0.03;
const GROUND_SIZE = MAX_MODEL_DIMENSION * 6;
type Props = {
  expression: string;
  jointTargetsDeg: readonly number[];
  walking?: boolean;
  amplitudeDeg?: number;
  frequencyHz?: number;
  gait?: 'trot' | 'walk';
  kneeCoupling?: number;
  className?: string;
};

function drawOledFace(canvas: HTMLCanvasElement, expression: string) {
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  ctx.fillStyle = '#000';
  ctx.fillRect(0, 0, 128, 64);
  ctx.fillStyle = '#fff';
  const sleeping = expression === 'Dormido' || expression === 'Parpadeo';
  const surprised = expression === 'Sorprendido';
  const eyeWidth = surprised ? 15 : 19;
  const eyeHeight = sleeping ? 3 : surprised ? 18 : 15;
  const eyeY = sleeping ? 34 : 23;
  const gaze = expression === 'Mirada izquierda' ? -5 : expression === 'Mirada derecha' ? 5 : 0;
  ctx.fillRect(31 + gaze, eyeY, eyeWidth, eyeHeight);
  ctx.fillRect(78 + gaze, eyeY, eyeWidth, eyeHeight);
  if (expression === 'Feliz') {
    ctx.fillRect(50, 47, 5, 3);
    ctx.fillRect(55, 50, 18, 4);
    ctx.fillRect(73, 47, 5, 3);
  } else if (expression === 'Triste') {
    ctx.fillRect(50, 48, 5, 3);
    ctx.fillRect(55, 45, 18, 4);
    ctx.fillRect(73, 48, 5, 3);
  } else if (expression === 'Enojado') {
    ctx.fillRect(30, 17, 22, 3);
    ctx.fillRect(76, 17, 22, 3);
    ctx.fillRect(57, 47, 14, 4);
  } else if (expression === 'Sorprendido') {
    ctx.fillRect(58, 45, 12, 12);
  } else if (expression === 'Curioso') {
    ctx.fillRect(60, 47, 8, 4);
    ctx.fillRect(96, 18, 3, 3);
  } else {
    ctx.fillRect(54, 49, 20, 3);
  }
}

function createOledSurface() {
  const canvas = document.createElement('canvas');
  [canvas.width, canvas.height] = EWOK_V2_MODEL_MANIFEST.oled.resolutionPx;
  const texture = new THREE.CanvasTexture(canvas);
  texture.colorSpace = THREE.SRGBColorSpace;
  texture.flipY = true;
  texture.magFilter = THREE.NearestFilter;
  texture.minFilter = THREE.NearestFilter;
  texture.generateMipmaps = false;
  return { canvas, texture };
}

function refreshOled(surface: ReturnType<typeof createOledSurface>, expression: string) {
  drawOledFace(surface.canvas, expression);
  surface.texture.needsUpdate = true;
}

function applyOledUv(mesh: THREE.Mesh) {
  mesh.geometry = mesh.geometry.clone();
  const geometry = mesh.geometry;
  const position = geometry.getAttribute('position');
  geometry.computeBoundingBox();
  if (!geometry.boundingBox || position.count === 0) throw new Error('OLED has no geometry bounds');
  const up = axisVector(EWOK_V2_MODEL_MANIFEST.coordinateSystem.up);
  const normal = new THREE.Vector3(...EWOK_V2_MODEL_MANIFEST.oled.faceNormalLocal).normalize();
  if (Math.abs(up.dot(normal)) > 1e-6) throw new Error('OLED normal is not perpendicular to up');
  const right = up.clone().cross(normal).normalize();
  const horizontal = new Array<number>(position.count);
  const vertical = new Array<number>(position.count);
  let minHorizontal = Infinity;
  let maxHorizontal = -Infinity;
  let minVertical = Infinity;
  let maxVertical = -Infinity;
  const point = new THREE.Vector3();
  for (let index = 0; index < position.count; index += 1) {
    point.fromBufferAttribute(position, index);
    horizontal[index] = point.dot(right);
    vertical[index] = point.dot(up);
    minHorizontal = Math.min(minHorizontal, horizontal[index]);
    maxHorizontal = Math.max(maxHorizontal, horizontal[index]);
    minVertical = Math.min(minVertical, vertical[index]);
    maxVertical = Math.max(maxVertical, vertical[index]);
  }
  const width = maxHorizontal - minHorizontal;
  const height = maxVertical - minVertical;
  if (width === 0 || height === 0) throw new Error('OLED active area is degenerate');
  if (
    Math.abs(width - EWOK_V2_MODEL_MANIFEST.oled.activeWidthM) > 1e-6 ||
    Math.abs(height - EWOK_V2_MODEL_MANIFEST.oled.activeHeightM) > 1e-6
  )
    throw new Error('OLED mesh dimensions do not match the original manifest');
  const uv = new Float32Array(position.count * 2);
  for (let index = 0; index < position.count; index += 1) {
    uv[index * 2] = (horizontal[index] - minHorizontal) / width;
    uv[index * 2 + 1] = (vertical[index] - minVertical) / height;
  }
  geometry.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
}

function axisVector(value: string) {
  const sign = value.startsWith('-') ? -1 : 1;
  const axis = value.slice(1).toLowerCase();
  if (axis === 'x') return new THREE.Vector3(sign, 0, 0);
  if (axis === 'y') return new THREE.Vector3(0, sign, 0);
  if (axis === 'z') return new THREE.Vector3(0, 0, sign);
  throw new Error(`Unsupported EWOK coordinate axis: ${value}`);
}

function isDescendantOf(node: THREE.Object3D, ancestor: THREE.Object3D) {
  for (let current = node.parent; current; current = current.parent) {
    if (current === ancestor) return true;
  }
  return false;
}

function installManifestPivots(scene: THREE.Group) {
  const before = new THREE.Box3().setFromObject(scene);
  const availableNodeNames: string[] = [];
  scene.traverse((node) => availableNodeNames.push(node.name));
  const validation = validateEwokV2JointNodes(EWOK_V2_MODEL_MANIFEST, availableNodeNames);
  if (!validation.valid)
    throw new Error(`EWOK V2 GLB misses joints: ${validation.missing.join(', ')}`);

  const pivotNodes = new Map<string, THREE.Object3D>();
  for (const joint of EWOK_V2_MODEL_MANIFEST.joints) {
    const node = scene.getObjectByName(joint.glbNodeName);
    const parent = scene.getObjectByName(joint.parent);
    if (!node || !parent || node.parent !== parent)
      throw new Error(`EWOK V2 hierarchy differs from manifest at ${joint.id}`);

    const pivot = new THREE.Object3D();
    pivot.name = `${joint.id}__manifest_pivot`;
    pivot.position.fromArray(joint.pivotLocalM);
    const sourcePosition = node.position.clone();
    parent.add(pivot);
    parent.remove(node);
    node.position.copy(sourcePosition.sub(pivot.position));
    pivot.add(node);
    pivotNodes.set(joint.id, pivot);
  }

  const head = scene.getObjectByName(EWOK_V2_MODEL_MANIFEST.ears.parent);
  if (!head || EWOK_V2_MODEL_MANIFEST.ears.actuated)
    throw new Error('The V2.2 ears must be fixed under the yawing head');
  for (const name of EWOK_V2_MODEL_MANIFEST.ears.nodes) {
    const ear = scene.getObjectByName(name);
    if (!ear || !isDescendantOf(ear, head))
      throw new Error(`The fixed ear ${name} is not attached to ${head.name}`);
  }
  const screen = scene.getObjectByName(EWOK_V2_MODEL_MANIFEST.oled.node);
  if (!screen || !isDescendantOf(screen, head))
    throw new Error('The OLED window must follow the head yaw joint');

  scene.updateMatrixWorld(true);
  const after = new THREE.Box3().setFromObject(scene);
  if (before.min.distanceTo(after.min) > 1e-6 || before.max.distanceTo(after.max) > 1e-6)
    throw new Error('Manifest pivots changed the exported neutral model bounds');
  return pivotNodes;
}

function RobotModel({
  expression,
  jointTargetsDeg,
  walking,
  amplitudeDeg,
  frequencyHz,
  gait,
  kneeCoupling,
  onLoaded,
}: Required<Omit<Props, 'className'>> & { onLoaded: () => void }) {
  const gltf = useLoader(GLTFLoader, ASSET);
  const rig = useMemo(() => {
    const scene = gltf.scene.clone(true);
    return { scene, pivots: installManifestPivots(scene) };
  }, [gltf.scene]);
  const { scene } = rig;
  const jointNodes = useMemo(() => JOINTS.map((id) => rig.pivots.get(id) ?? null), [rig]);
  const jointsRef = useRef<(THREE.Object3D | null)[]>([]);
  const baseRotations = useRef<THREE.Quaternion[]>([]);
  const axes = useMemo(
    () => JOINTS.map((id) => new THREE.Vector3(...getJointManifest(id).axisLocal)),
    [],
  );
  const phase = useRef(0);
  const [oledSurface] = useState(createOledSurface);
  const { texture: screenTexture } = oledSurface;

  useEffect(() => {
    jointsRef.current = jointNodes;
    baseRotations.current = jointsRef.current.map(
      (joint) => joint?.quaternion.clone() ?? new THREE.Quaternion(),
    );
    scene.traverse((object) => {
      if (object instanceof THREE.Mesh) {
        object.castShadow = true;
      }
    });
    const screen = scene.getObjectByName('oled_window') as THREE.Mesh | undefined;
    if (screen?.isMesh) {
      applyOledUv(screen);
      screen.material = new THREE.MeshBasicMaterial({
        map: screenTexture,
        color: '#fff',
        side: THREE.DoubleSide,
        toneMapped: false,
      });
    }
    [
      'eye_left',
      'eye_right',
      'pupil_left',
      'pupil_right',
      'sparkle_left',
      'sparkle_right',
      'mouth',
    ].forEach((name) => {
      const staticFeature = scene.getObjectByName(name);
      if (staticFeature) staticFeature.visible = false;
    });
    onLoaded();
  }, [jointNodes, onLoaded, scene, screenTexture]);

  useEffect(() => {
    refreshOled(oledSurface, expression);
  }, [expression, oledSurface]);

  useFrame((_, delta) => {
    phase.current =
      (phase.current + Math.min(delta, 0.05) * frequencyHz * Math.PI * 2) % (Math.PI * 2);
    const offsets = gaitPhaseOffsets(gait === 'trot' ? 'diagonal' : 'sequential');
    const gaitPose = walking ? gaitReferences(phase.current, amplitudeDeg, offsets, 0) : null;
    const active = gaitPose
      ? [gaitPose.frontLeft, gaitPose.frontRight, gaitPose.rearLeft, gaitPose.rearRight]
      : [0, 0, 0, 0];
    const baseDegrees = [0, 1, 2, 3].map((index) => jointTargetsDeg[index] ?? 0);
    const passiveDegrees = [0, 1, 2, 3].map(
      (index) =>
        (jointTargetsDeg[index + 5] ?? 0) - (baseDegrees[index] + active[index]) * kneeCoupling,
    );
    const degrees = [
      ...baseDegrees.map((value, index) => value + active[index]),
      jointTargetsDeg[4] ?? 0,
      ...passiveDegrees,
    ];
    jointsRef.current.forEach((joint, index) => {
      if (!joint) return;
      const base = baseRotations.current[index];
      const id = JOINTS[index];
      const axis = axes[index];
      joint.quaternion
        .copy(base)
        .multiply(
          new THREE.Quaternion().setFromAxisAngle(
            axis,
            THREE.MathUtils.degToRad(clampJointDeltaDeg(id, degrees[index])),
          ),
        );
    });
  });

  return <primitive object={scene} dispose={null} />;
}

class TwinErrorBoundary extends Component<React.PropsWithChildren, { failed: boolean }> {
  state = { failed: false };
  static getDerivedStateFromError() {
    return { failed: true };
  }
  render() {
    if (this.state.failed) {
      return (
        <div className="twin-fallback" role="status">
          No se pudo cargar el modelo EWOK V2. Revisa la conexión e inténtalo de nuevo.
        </div>
      );
    }
    return this.props.children;
  }
}

export function EwokTwin({
  expression,
  jointTargetsDeg,
  walking = false,
  amplitudeDeg = 0,
  frequencyHz = 0.8,
  gait = 'trot',
  kneeCoupling = 0,
  className = '',
}: Props) {
  const [modelLoaded, setModelLoaded] = useState(false);
  const markLoaded = useCallback(() => setModelLoaded(true), []);
  return (
    <div
      className={`ewok-twin ${className}`}
      data-testid="ewok-v2-twin"
      data-joints={JOINTS.length}
      data-loaded-joints={modelLoaded ? JOINTS.length : 0}
      data-model-version="2.2"
      data-neutral-knee-deg={EWOK_V2_MODEL_MANIFEST.neutralPose.kneeDeg}
      data-rotation-convention="delta-from-exported-neutral"
      data-head-assembly-valid={modelLoaded ? 'true' : 'false'}
      data-expression={expression}
      data-walking={walking}
    >
      <TwinErrorBoundary>
        <Canvas
          frameloop={walking ? 'always' : 'demand'}
          shadows="variance"
          dpr={[1, 1.25]}
          camera={{ position: CAMERA_POSITION, fov: 38, near: 0.01, far: 10 }}
        >
          <color attach="background" args={['#f2ebe3']} />
          <ambientLight intensity={1.1} />
          <directionalLight
            position={[0.4, 0.55, 0.35]}
            intensity={2.1}
            castShadow
            shadow-mapSize-width={512}
            shadow-mapSize-height={512}
            shadow-radius={3}
            shadow-bias={-0.0001}
            shadow-normalBias={0.02}
          />
          <hemisphereLight args={['#fff7ed', '#9a775f', 0.7]} />
          <Suspense
            fallback={
              <Html center>
                <span className="twin-loading">Cargando el modelo…</span>
              </Html>
            }
          >
            <RobotModel
              expression={expression}
              jointTargetsDeg={jointTargetsDeg}
              walking={walking}
              amplitudeDeg={amplitudeDeg}
              frequencyHz={frequencyHz}
              gait={gait}
              kneeCoupling={kneeCoupling}
              onLoaded={markLoaded}
            />
          </Suspense>
          <mesh rotation={[-Math.PI / 2, 0, 0]} position={[0, GROUND_Y, 0]} receiveShadow>
            <planeGeometry args={[GROUND_SIZE, GROUND_SIZE]} />
            <shadowMaterial transparent opacity={0.15} />
          </mesh>
          <OrbitControls
            makeDefault
            target={MODEL_CENTER.toArray()}
            minDistance={MAX_MODEL_DIMENSION * 0.95}
            maxDistance={MAX_MODEL_DIMENSION * 4.3}
            minPolarAngle={0.35}
            maxPolarAngle={Math.PI / 2}
            enablePan={false}
          />
        </Canvas>
      </TwinErrorBoundary>
      <span className="twin-sim-label">SIMULACIÓN · 9 pivotes · rodillas estimadas</span>
    </div>
  );
}
