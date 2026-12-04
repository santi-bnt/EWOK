export type JointControlKey = 'frontLeft' | 'frontRight' | 'rearLeft' | 'rearRight' | 'head';

export interface EwokV2JointManifestEntry {
  readonly id: string;
  readonly role: 'active' | 'passive';
  readonly component: string;
  readonly parentJointId: string | null;
  readonly controlKey?: JointControlKey;
  readonly estimatedOnly?: true;
  readonly glbNodeName: string | null;
  readonly pivotLocalM: readonly [number, number, number] | null;
  readonly axisLocal: readonly [number, number, number] | null;
  readonly visualLimitsRad: readonly [number, number] | null;
}

export interface EwokV2ModelManifest {
  readonly schemaVersion: 1;
  readonly modelId: 'ewok-v2';
  readonly assetPath: string;
  readonly rootNodeId: 'ewok_root';
  readonly linearUnit: 'm';
  readonly angularUnit: 'rad';
  readonly joints: readonly EwokV2JointManifestEntry[];
}

const active = (id: string, component: string, controlKey: JointControlKey) => ({
  id,
  role: 'active' as const,
  component,
  parentJointId: 'ewok_root',
  controlKey,
  glbNodeName: id,
  pivotLocalM: null,
  axisLocal: null,
  visualLimitsRad: null,
});
const passive = (id: string, parentJointId: string) => ({
  id,
  role: 'passive' as const,
  component: 'M3 hinge + elastic bands',
  parentJointId,
  estimatedOnly: true as const,
  glbNodeName: id,
  pivotLocalM: null,
  axisLocal: null,
  visualLimitsRad: null,
});

/** Joint-name contract audited against the newest supplied GLB (ear_left/right).
 * The supplied ewok-v2.manifest.json is still absent; pivots stay at the GLB's
 * original transforms and visual axes/limits are intentionally not asserted. */
export const EWOK_V2_MODEL_MANIFEST: EwokV2ModelManifest = {
  schemaVersion: 1,
  modelId: 'ewok-v2',
  assetPath: '/models/ewok-v2.glb',
  rootNodeId: 'ewok_root',
  linearUnit: 'm',
  angularUnit: 'rad',
  joints: [
    active('front_left_hip', 'front left leg SG90', 'frontLeft'),
    active('front_right_hip', 'front right leg SG90', 'frontRight'),
    active('rear_left_hip', 'rear left leg SG90', 'rearLeft'),
    active('rear_right_hip', 'rear right leg SG90', 'rearRight'),
    active('head_yaw', 'horizontal head SG90', 'head'),
    passive('front_left_knee', 'front_left_hip'),
    passive('front_right_knee', 'front_right_hip'),
    passive('rear_left_knee', 'rear_left_hip'),
    passive('rear_right_knee', 'rear_right_hip'),
  ],
};

export function validateEwokV2JointNodes(
  manifest: EwokV2ModelManifest,
  availableNodeNames: readonly string[],
): { valid: boolean; missing: string[] } {
  const missing = manifest.joints.flatMap((joint) =>
    joint.glbNodeName && availableNodeNames.includes(joint.glbNodeName) ? [] : [joint.id],
  );
  return { valid: missing.length === 0, missing };
}
