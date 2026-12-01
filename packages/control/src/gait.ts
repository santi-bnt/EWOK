import type { JointLimits, JointTargets } from "./index";
import { SafeJointTransition } from "./motion";

export type GaitPattern = "diagonal" | "sequential";

export function gaitPhaseOffsets(pattern: GaitPattern): readonly [number, number, number, number] {
  switch (pattern) {
    case "diagonal": return [0, Math.PI, Math.PI, 0];
    case "sequential": return [0, Math.PI / 2, Math.PI, (3 * Math.PI) / 2];
  }
}

/** Four one-DOF-per-leg position references. Phases coordinate leg timing;
 * this is not a contact, balance, or locomotion-stability model.
 */
export function coordinatedGaitReferences(
  pattern: GaitPattern,
  phaseRadians: number,
  amplitudeDeg: number,
  centers: JointTargets,
  limits: JointLimits,
): JointTargets {
  if (![phaseRadians, amplitudeDeg, ...Object.values(centers)].every(Number.isFinite) || amplitudeDeg < 0)
    throw new RangeError("gait inputs must be finite and amplitude nonnegative");
  const offsets = gaitPhaseOffsets(pattern);
  const output = { ...centers };
  output.frontLeft = centers.frontLeft + amplitudeDeg * Math.sin(phaseRadians + offsets[0]);
  output.frontRight = centers.frontRight + amplitudeDeg * Math.sin(phaseRadians + offsets[1]);
  output.rearLeft = centers.rearLeft + amplitudeDeg * Math.sin(phaseRadians + offsets[2]);
  output.rearRight = centers.rearRight + amplitudeDeg * Math.sin(phaseRadians + offsets[3]);
  return validateTargets(output, limits);
}

function validateTargets(targets: JointTargets, limits: JointLimits): JointTargets {
  const names = ["frontLeft", "frontRight", "rearLeft", "rearRight", "head"] as const;
  const output = {} as Record<(typeof names)[number], number>;
  for (const name of names) {
    const value = targets[name];
    const [min, max] = limits[name];
    if (!Number.isFinite(min) || !Number.isFinite(max) || min > max)
      throw new RangeError(`invalid limits for ${name}`);
    if (!Number.isFinite(value) || value < min || value > max)
      throw new RangeError(`gait reference outside calibrated limits: ${name}`);
    output[name] = value;
  }
  return output;
}

/** Coordinates phase patterns and creates an explicitly bounded transition
 * from the currently ordered pose to the requested gait's first pose.
 */
export class GaitCoordinator {
  constructor(readonly limits: JointLimits) {}

  references(
    pattern: GaitPattern,
    phaseRadians: number,
    amplitudeDeg: number,
    centers: JointTargets,
  ): JointTargets {
    return coordinatedGaitReferences(pattern, phaseRadians, amplitudeDeg, centers, this.limits);
  }

  transition(
    current: JointTargets,
    targetPattern: GaitPattern,
    phaseRadians: number,
    amplitudeDeg: number,
    centers: JointTargets,
    durationSeconds: number,
  ): SafeJointTransition {
    const target = this.references(targetPattern, phaseRadians, amplitudeDeg, centers);
    return new SafeJointTransition(current, target, this.limits, durationSeconds);
  }
}
