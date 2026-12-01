export interface TwoSegmentGeometry {
  upperLength: number;
  lowerLength: number;
}

export interface FootPoint {
  x: number;
  y: number;
}

export interface TwoSegmentAngles {
  hipRadians: number;
  kneeRelativeRadians: number;
}

function finite(value: number, name: string): void {
  if (!Number.isFinite(value)) throw new RangeError(`${name} must be finite`);
}

function geometryValid(geometry: TwoSegmentGeometry): void {
  finite(geometry.upperLength, "upperLength");
  finite(geometry.lowerLength, "lowerLength");
  if (geometry.upperLength <= 0 || geometry.lowerLength <= 0)
    throw new RangeError("segment lengths must be positive");
  if (!Number.isFinite(geometry.upperLength + geometry.lowerLength))
    throw new RangeError("segment lengths exceed finite workspace");
}

/** Planar forward kinematics. The knee angle is relative to the upper segment;
 * zero means the two links are collinear. Angles are radians.
 */
export function twoSegmentForwardKinematics(
  geometry: TwoSegmentGeometry,
  hipRadians: number,
  kneeRelativeRadians: number,
): FootPoint {
  geometryValid(geometry);
  finite(hipRadians, "hipRadians");
  finite(kneeRelativeRadians, "kneeRelativeRadians");
  const kneeAbsolute = hipRadians + kneeRelativeRadians;
  const point = {
    x: geometry.upperLength * Math.cos(hipRadians) + geometry.lowerLength * Math.cos(kneeAbsolute),
    y: geometry.upperLength * Math.sin(hipRadians) + geometry.lowerLength * Math.sin(kneeAbsolute),
  };
  if (!Number.isFinite(point.x) || !Number.isFinite(point.y))
    throw new RangeError("kinematic result exceeds finite range");
  return point;
}

/** Two-link inverse geometry for a point target. The returned knee angle is a
 * relative flexion angle; selecting a branch does not imply an actuated knee.
 */
export function twoSegmentInverseKinematics(
  geometry: TwoSegmentGeometry,
  point: FootPoint,
  branch: "positive" | "negative" = "positive",
): TwoSegmentAngles {
  geometryValid(geometry);
  finite(point.x, "point.x");
  finite(point.y, "point.y");
  const { upperLength: a, lowerLength: b } = geometry;
  const radiusSquared = point.x * point.x + point.y * point.y;
  if (!Number.isFinite(radiusSquared) || !Number.isFinite(a * a) || !Number.isFinite(b * b) || !Number.isFinite(2 * a * b))
    throw new RangeError("target or geometry exceeds finite range");
  const radius = Math.sqrt(radiusSquared);
  const reach = a + b;
  const minimumReach = Math.abs(a - b);
  const tolerance = 1e-12 * Math.max(1, reach);
  if (radius > reach + tolerance || radius < minimumReach - tolerance)
    throw new RangeError("target is outside the two-segment workspace");
  const cosKnee = Math.max(-1, Math.min(1, (radiusSquared - a * a - b * b) / (2 * a * b)));
  if (branch !== "positive" && branch !== "negative") throw new RangeError("invalid knee branch");
  const knee = (branch === "positive" ? 1 : -1) * Math.acos(cosKnee);
  const hip = Math.atan2(point.y, point.x) - Math.atan2(b * Math.sin(knee), a + b * Math.cos(knee));
  return { hipRadians: hip, kneeRelativeRadians: knee };
}

export interface PassiveKneeSpring {
  restAngleRadians: number;
  stiffnessNmPerRadian: number;
  minAngleRadians: number;
  maxAngleRadians: number;
}

/** Idealized quasi-static torsion-spring relation: θ = θ₀ + τ/k.
 * This is a parameterized estimate, not measured knee feedback or a dynamic
 * model; actual stiffness, friction, loading, and contact must be measured.
 */
export function passiveKneeEquilibrium(
  spring: PassiveKneeSpring,
  externalTorqueNm: number,
): number {
  for (const [name, value] of Object.entries({ ...spring, externalTorqueNm }))
    finite(value, name);
  if (spring.stiffnessNmPerRadian <= 0 || spring.minAngleRadians > spring.maxAngleRadians)
    throw new RangeError("invalid passive knee spring parameters");
  const angle = spring.restAngleRadians + externalTorqueNm / spring.stiffnessNmPerRadian;
  if (!Number.isFinite(angle)) throw new RangeError("passive knee angle exceeds finite range");
  return Math.max(spring.minAngleRadians, Math.min(spring.maxAngleRadians, angle));
}
