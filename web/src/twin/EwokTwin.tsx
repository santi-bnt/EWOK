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

const ASSET = '/models/ewok-v2.glb';
const JOINTS = [
  'front_left_hip',
  'front_right_hip',
  'rear_left_hip',
  'rear_right_hip',
  'head_yaw',
  'front_left_knee',
  'front_right_knee',
  'rear_left_knee',
  'rear_right_knee',
] as const;
// Visual-only axis inference from the supplied candidate's Y-up frame. The
// missing external manifest must confirm these before this contract is final.
const LIMB_AXIS = new THREE.Vector3(0, 0, 1);
const HEAD_AXIS = new THREE.Vector3(0, 1, 0);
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
  canvas.width = 128;
  canvas.height = 64;
  const texture = new THREE.CanvasTexture(canvas);
  texture.colorSpace = THREE.SRGBColorSpace;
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
  const bounds = geometry.boundingBox;
  if (!bounds || position.count === 0) return;
  const width = bounds.max.z - bounds.min.z;
  const height = bounds.max.y - bounds.min.y;
  if (width === 0 || height === 0) return;
  const uv = new Float32Array(position.count * 2);
  for (let index = 0; index < position.count; index += 1) {
    uv[index * 2] = (position.getZ(index) - bounds.min.z) / width;
    uv[index * 2 + 1] = (position.getY(index) - bounds.min.y) / height;
  }
  geometry.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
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
  const scene = useMemo(() => gltf.scene.clone(true), [gltf.scene]);
  const jointNodes = useMemo(
    () => JOINTS.map((name) => scene.getObjectByName(name) ?? null),
    [scene],
  );
  const missingJoints = JOINTS.filter((_, index) => !jointNodes[index]);
  if (missingJoints.length > 0)
    throw new Error(`EWOK model is missing pivots: ${missingJoints.join(', ')}`);
  const jointsRef = useRef<(THREE.Object3D | null)[]>([]);
  const baseRotations = useRef<THREE.Quaternion[]>([]);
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
      const axis = index === 4 ? HEAD_AXIS : LIMB_AXIS;
      joint.quaternion
        .copy(base)
        .multiply(
          new THREE.Quaternion().setFromAxisAngle(axis, THREE.MathUtils.degToRad(degrees[index])),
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
      data-expression={expression}
      data-walking={walking}
    >
      <TwinErrorBoundary>
        <Canvas
          frameloop={walking ? 'always' : 'demand'}
          shadows="variance"
          dpr={[1, 1.25]}
          camera={{ position: [0.22, 0.17, 0.29], fov: 38, near: 0.01, far: 10 }}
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
          <mesh rotation={[-Math.PI / 2, 0, 0]} position={[0, -0.005, 0]} receiveShadow>
            <planeGeometry args={[1, 1]} />
            <shadowMaterial transparent opacity={0.15} />
          </mesh>
          <OrbitControls
            makeDefault
            target={[0, 0.07, 0]}
            minDistance={0.16}
            maxDistance={0.72}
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
