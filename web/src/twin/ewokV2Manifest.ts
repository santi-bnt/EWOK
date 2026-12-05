import sourceManifest from '../../../ewok-v2.manifest.json';

export type JointControlKey = 'frontLeft' | 'frontRight' | 'rearLeft' | 'rearRight' | 'head';
export type Vector3Tuple = readonly [number, number, number];
export type LimitsTuple = readonly [number, number];

type SourceJoint = {
  id: string;
  glbNodeName: string;
  parent: string;
  pivotLocalM: Vector3Tuple;
  axisLocal: Vector3Tuple;
  visualLimitsRad: LimitsTuple;
  neutralPhysicalAngleDeg: number;
  estimatedOnly: boolean;
  rotationConvention: string;
};

export interface EwokV2JointManifestEntry extends SourceJoint {
  readonly role: 'active' | 'passive';
  readonly component: string;
  readonly parentJointId: string;
  readonly controlKey?: JointControlKey;
}

type SourceManifest = {
  modelPath: string;
  rootNode: string;
  units: 'm';
  coordinateSystem: { forward: string; up: string; right: string };
  joints: SourceJoint[];
  neutralPose: { hipDeg: number; kneeDeg: number; headYawDeg: number };
  segmentLengthsM: number[];
  oled: {
    node: string;
    activeWidthM: number;
    activeHeightM: number;
    resolutionPx: [number, number];
    monochrome: boolean;
    faceNormalLocal: Vector3Tuple;
    referenceOnly: boolean;
    expressionNodes: string[];
  };
  boundsM: [Vector3Tuple, Vector3Tuple];
  rootGroundOffsetM: number;
  notes: string[];
  ears: { nodes: string[]; parent: string; actuated: boolean };
};

const raw = sourceManifest as unknown as SourceManifest;
const controlByJointId: Readonly<Record<string, JointControlKey>> = {
  front_left_hip: 'frontLeft',
  front_right_hip: 'frontRight',
  rear_left_hip: 'rearLeft',
  rear_right_hip: 'rearRight',
  head_yaw: 'head',
};

export const EWOK_V2_CONTROL_ORDER = [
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

export const EWOK_V2_MODEL_MANIFEST = {
  ...raw,
  modelId: 'ewok-v2',
  assetPath: raw.modelPath,
  rootNodeId: raw.rootNode,
  linearUnit: raw.units,
  angularUnit: 'rad',
  joints: raw.joints.map((joint) => ({
    ...joint,
    role: joint.estimatedOnly ? ('passive' as const) : ('active' as const),
    component: joint.estimatedOnly ? 'passive knee hinge' : 'active servo joint',
    parentJointId: joint.parent,
    controlKey: controlByJointId[joint.id],
  })),
  dimensionsM: {
    x: raw.boundsM[1][0] - raw.boundsM[0][0],
    y: raw.boundsM[1][1] - raw.boundsM[0][1],
    z: raw.boundsM[1][2] - raw.boundsM[0][2],
  },
} as const;

export type EwokV2ModelManifest = typeof EWOK_V2_MODEL_MANIFEST;

export function getJointManifest(id: string) {
  const joint = EWOK_V2_MODEL_MANIFEST.joints.find((entry) => entry.id === id);
  if (!joint) throw new Error(`Unknown EWOK V2 joint: ${id}`);
  return joint;
}

export function getJointVisualLimitsDeg(id: string): LimitsTuple {
  const [minimum, maximum] = getJointManifest(id).visualLimitsRad;
  return [radiansToDegrees(minimum), radiansToDegrees(maximum)];
}

export function clampJointDeltaDeg(id: string, deltaDeg: number): number {
  const [minimum, maximum] = getJointVisualLimitsDeg(id);
  return Math.max(minimum, Math.min(maximum, deltaDeg));
}

function radiansToDegrees(value: number) {
  return Math.round(((value * 180) / Math.PI) * 1e6) / 1e6;
}

export function validateEwokV2JointNodes(
  manifest: EwokV2ModelManifest,
  availableNodeNames: readonly string[],
): { valid: boolean; missing: string[] } {
  const missing = manifest.joints.flatMap((joint) =>
    availableNodeNames.includes(joint.glbNodeName) ? [] : [joint.id],
  );
  return { valid: missing.length === 0, missing };
}
