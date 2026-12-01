import type { JointLimits, JointTargets } from "./index";

function finite(value: number, label: string): void {
  if (!Number.isFinite(value)) throw new RangeError(`${label} must be finite`);
}

function positive(value: number, label: string): void {
  finite(value, label);
  if (value <= 0) throw new RangeError(`${label} must be positive`);
}

/** Schmitt trigger for a scalar signal. The active edge uses highThreshold;
 * the release edge uses lowThreshold, preventing chatter between them.
 */
export class HysteresisGate {
  private active: boolean;

  constructor(
    readonly lowThreshold: number,
    readonly highThreshold: number,
    initialState = false,
  ) {
    finite(lowThreshold, "lowThreshold");
    finite(highThreshold, "highThreshold");
    if (lowThreshold >= highThreshold)
      throw new RangeError("lowThreshold must be below highThreshold");
    this.active = initialState;
  }

  reset(active = false): void {
    this.active = active;
  }

  update(value: number): boolean {
    finite(value, "value");
    if (!this.active && value >= this.highThreshold) this.active = true;
    else if (this.active && value <= this.lowThreshold) this.active = false;
    return this.active;
  }

  get isActive(): boolean {
    return this.active;
  }
}

/** Limits change in target velocity per second; state is velocity in units/s. */
export class AccelerationLimiter {
  private velocity: number;

  constructor(initialVelocity: number, readonly maxAcceleration: number) {
    finite(initialVelocity, "initialVelocity");
    positive(maxAcceleration, "maxAcceleration");
    this.velocity = initialVelocity;
  }

  reset(velocity: number): void {
    finite(velocity, "velocity");
    this.velocity = velocity;
  }

  update(targetVelocity: number, dtSeconds: number): number {
    finite(targetVelocity, "targetVelocity");
    finite(dtSeconds, "dtSeconds");
    if (dtSeconds < 0) throw new RangeError("dtSeconds must be nonnegative");
    const step = this.maxAcceleration * dtSeconds;
    if (!Number.isFinite(step)) throw new RangeError("acceleration × dt overflowed");
    if (targetVelocity > this.velocity) {
      const candidate = this.velocity + step;
      this.velocity = !Number.isFinite(candidate) || candidate >= targetVelocity
        ? targetVelocity
        : candidate;
    } else if (targetVelocity < this.velocity) {
      const candidate = this.velocity - step;
      this.velocity = !Number.isFinite(candidate) || candidate <= targetVelocity
        ? targetVelocity
        : candidate;
    }
    return this.velocity;
  }

  get current(): number {
    return this.velocity;
  }
}

/** Limits change in target acceleration per second; state is acceleration. */
export class JerkLimiter {
  private acceleration: number;

  constructor(initialAcceleration: number, readonly maxJerk: number) {
    finite(initialAcceleration, "initialAcceleration");
    positive(maxJerk, "maxJerk");
    this.acceleration = initialAcceleration;
  }

  reset(acceleration: number): void {
    finite(acceleration, "acceleration");
    this.acceleration = acceleration;
  }

  update(targetAcceleration: number, dtSeconds: number): number {
    finite(targetAcceleration, "targetAcceleration");
    finite(dtSeconds, "dtSeconds");
    if (dtSeconds < 0) throw new RangeError("dtSeconds must be nonnegative");
    const step = this.maxJerk * dtSeconds;
    if (!Number.isFinite(step)) throw new RangeError("jerk × dt overflowed");
    if (targetAcceleration > this.acceleration) {
      const candidate = this.acceleration + step;
      this.acceleration = !Number.isFinite(candidate) || candidate >= targetAcceleration
        ? targetAcceleration
        : candidate;
    } else if (targetAcceleration < this.acceleration) {
      const candidate = this.acceleration - step;
      this.acceleration = !Number.isFinite(candidate) || candidate <= targetAcceleration
        ? targetAcceleration
        : candidate;
    }
    return this.acceleration;
  }

  get current(): number {
    return this.acceleration;
  }
}

export interface MotionSample {
  position: number;
  velocity: number;
  acceleration: number;
  jerk: number;
}

/** Rest-to-rest trapezoidal velocity profile. If the requested distance is
 * too short to reach maxVelocity, the profile becomes triangular.
 */
export class TrapezoidalProfile {
  readonly direction: number;
  readonly distance: number;
  readonly peakVelocity: number;
  readonly accelerationTime: number;
  readonly cruiseTime: number;
  readonly duration: number;

  constructor(
    readonly startPosition: number,
    readonly targetPosition: number,
    readonly maxVelocity: number,
    readonly maxAcceleration: number,
  ) {
    finite(startPosition, "startPosition");
    finite(targetPosition, "targetPosition");
    positive(maxVelocity, "maxVelocity");
    positive(maxAcceleration, "maxAcceleration");
    const delta = targetPosition - startPosition;
    if (!Number.isFinite(delta)) throw new RangeError("position delta overflowed");
    this.direction = Math.sign(delta);
    this.distance = Math.abs(delta);
    if (this.distance === 0) {
      this.peakVelocity = 0;
      this.accelerationTime = 0;
      this.cruiseTime = 0;
      this.duration = 0;
      return;
    }
    const distanceToMaxSpeed = (maxVelocity * maxVelocity) / maxAcceleration;
    if (this.distance <= distanceToMaxSpeed) {
      this.peakVelocity = Math.sqrt(this.distance * maxAcceleration);
      this.accelerationTime = this.peakVelocity / maxAcceleration;
      this.cruiseTime = 0;
    } else {
      this.peakVelocity = maxVelocity;
      this.accelerationTime = maxVelocity / maxAcceleration;
      this.cruiseTime = (this.distance - distanceToMaxSpeed) / maxVelocity;
    }
    this.duration = 2 * this.accelerationTime + this.cruiseTime;
    if (
      ![this.peakVelocity, this.accelerationTime, this.cruiseTime, this.duration].every(Number.isFinite) ||
      this.peakVelocity <= 0 || this.accelerationTime <= 0 || this.duration <= 0
    )
      throw new RangeError("profile duration exceeds finite range");
  }

  sample(timeSeconds: number): MotionSample {
    finite(timeSeconds, "timeSeconds");
    if (timeSeconds <= 0 || this.distance === 0)
      return { position: this.startPosition, velocity: 0, acceleration: 0, jerk: 0 };
    if (timeSeconds >= this.duration)
      return { position: this.targetPosition, velocity: 0, acceleration: 0, jerk: 0 };
    const a = this.maxAcceleration;
    const direction = this.direction;
    const ta = this.accelerationTime;
    const tc = this.cruiseTime;
    let distance: number;
    let velocity: number;
    let acceleration: number;
    if (timeSeconds < ta) {
      distance = 0.5 * a * timeSeconds * timeSeconds;
      velocity = a * timeSeconds;
      acceleration = a;
    } else if (timeSeconds < ta + tc) {
      const cruiseElapsed = timeSeconds - ta;
      distance = 0.5 * a * ta * ta + this.peakVelocity * cruiseElapsed;
      velocity = this.peakVelocity;
      acceleration = 0;
    } else {
      const remaining = this.duration - timeSeconds;
      distance = this.distance - 0.5 * a * remaining * remaining;
      velocity = a * remaining;
      acceleration = -a;
    }
    return {
      position: this.startPosition + direction * distance,
      velocity: direction * velocity,
      acceleration: direction * acceleration,
      jerk: 0,
    };
  }
}

type JerkPhase = { duration: number; jerkSign: number };

/** Symmetric seven-phase, rest-to-rest S-curve with bounded jerk and
 * acceleration. It shortens the acceleration plateau/cruise for short moves.
 */
export class SCurveProfile {
  readonly direction: number;
  readonly distance: number;
  readonly peakVelocity: number;
  readonly jerkRampTime: number;
  readonly constantAccelerationTime: number;
  readonly cruiseTime: number;
  readonly duration: number;
  private readonly phases: readonly JerkPhase[];

  constructor(
    readonly startPosition: number,
    readonly targetPosition: number,
    readonly maxVelocity: number,
    readonly maxAcceleration: number,
    readonly maxJerk: number,
  ) {
    finite(startPosition, "startPosition");
    finite(targetPosition, "targetPosition");
    positive(maxVelocity, "maxVelocity");
    positive(maxAcceleration, "maxAcceleration");
    positive(maxJerk, "maxJerk");
    const delta = targetPosition - startPosition;
    if (!Number.isFinite(delta)) throw new RangeError("position delta overflowed");
    this.direction = Math.sign(delta);
    this.distance = Math.abs(delta);
    if (this.distance === 0) {
      this.peakVelocity = 0;
      this.jerkRampTime = 0;
      this.constantAccelerationTime = 0;
      this.cruiseTime = 0;
      this.duration = 0;
      this.phases = [];
      return;
    }

    const tJAtMaxAcceleration = maxAcceleration / maxJerk;
    const velocityAtMaxAcceleration = maxAcceleration * tJAtMaxAcceleration;
    let tJ: number;
    let tA: number;
    let peakVelocity: number;
    if (maxVelocity <= velocityAtMaxAcceleration) {
      peakVelocity = maxVelocity;
      tJ = Math.sqrt(peakVelocity / maxJerk);
      tA = 0;
    } else {
      peakVelocity = maxVelocity;
      tJ = tJAtMaxAcceleration;
      tA = peakVelocity / maxAcceleration - tJ;
    }

    const fullAccelerationDuration = 2 * tJ + tA;
    let tV = 0;
    if (this.distance >= peakVelocity * fullAccelerationDuration) {
      tV = (this.distance - peakVelocity * fullAccelerationDuration) / peakVelocity;
    } else {
      tV = 0;
      const distanceToMaxAcceleration =
        2 * (maxAcceleration ** 3) / (maxJerk ** 2);
      if (this.distance < distanceToMaxAcceleration) {
        peakVelocity = (this.distance * Math.sqrt(maxJerk) / 2) ** (2 / 3);
        tJ = Math.sqrt(peakVelocity / maxJerk);
        tA = 0;
      } else {
        const b = maxAcceleration * tJAtMaxAcceleration;
        peakVelocity = (-b + Math.sqrt(b * b + 4 * maxAcceleration * this.distance)) / 2;
        tJ = tJAtMaxAcceleration;
        tA = peakVelocity / maxAcceleration - tJ;
      }
    }
    this.peakVelocity = peakVelocity;
    this.jerkRampTime = tJ;
    this.constantAccelerationTime = tA;
    this.cruiseTime = tV;
    this.duration = 4 * tJ + 2 * tA + tV;
    if (
      ![peakVelocity, tJ, tA, tV, this.duration].every(Number.isFinite) ||
      peakVelocity <= 0 || tJ <= 0 || this.duration <= 0
    )
      throw new RangeError("S-curve profile exceeds finite range");
    this.phases = [
      { duration: tJ, jerkSign: 1 },
      { duration: tA, jerkSign: 0 },
      { duration: tJ, jerkSign: -1 },
      { duration: tV, jerkSign: 0 },
      { duration: tJ, jerkSign: -1 },
      { duration: tA, jerkSign: 0 },
      { duration: tJ, jerkSign: 1 },
    ].filter((phase) => phase.duration > 0);
  }

  sample(timeSeconds: number): MotionSample {
    finite(timeSeconds, "timeSeconds");
    if (timeSeconds <= 0 || this.distance === 0)
      return { position: this.startPosition, velocity: 0, acceleration: 0, jerk: 0 };
    if (timeSeconds >= this.duration)
      return { position: this.targetPosition, velocity: 0, acceleration: 0, jerk: 0 };

    let remaining = timeSeconds;
    let position = 0;
    let velocity = 0;
    let acceleration = 0;
    let activeJerk = 0;
    for (const phase of this.phases) {
      const dt = Math.min(remaining, phase.duration);
      const jerk = this.direction * phase.jerkSign * this.maxJerk;
      position += velocity * dt + 0.5 * acceleration * dt * dt + (jerk * dt * dt * dt) / 6;
      velocity += acceleration * dt + 0.5 * jerk * dt * dt;
      acceleration += jerk * dt;
      remaining -= dt;
      activeJerk = jerk;
      if (remaining <= 0) break;
    }
    return {
      position: this.startPosition + position,
      velocity,
      acceleration,
      jerk: activeJerk,
    };
  }
}

export interface AsymmetricCycleSample {
  position: number;
  velocity: number;
  acceleration: number;
}

/** Periodic low/high reference with unequal travel times in each direction.
 * Each leg uses quintic time-scaling, giving zero velocity/acceleration at
 * reversals. `forwardFraction` is the fraction allocated low -> high.
 */
export function asymmetricCycle(
  phase01: number,
  periodSeconds: number,
  lowPosition: number,
  highPosition: number,
  forwardFraction: number,
): AsymmetricCycleSample {
  finite(phase01, "phase01");
  positive(periodSeconds, "periodSeconds");
  finite(lowPosition, "lowPosition");
  finite(highPosition, "highPosition");
  finite(forwardFraction, "forwardFraction");
  if (lowPosition >= highPosition) throw new RangeError("lowPosition must be below highPosition");
  if (forwardFraction <= 0 || forwardFraction >= 1)
    throw new RangeError("forwardFraction must be in (0, 1)");
  const phase = ((phase01 % 1) + 1) % 1;
  const forward = phase < forwardFraction;
  const segmentFraction = forward ? forwardFraction : 1 - forwardFraction;
  const u = forward
    ? phase / forwardFraction
    : (phase - forwardFraction) / segmentFraction;
  const duration = periodSeconds * segmentFraction;
  const delta = forward ? highPosition - lowPosition : lowPosition - highPosition;
  if (!Number.isFinite(duration) || duration <= 0 || !Number.isFinite(delta) || !Number.isFinite(duration * duration))
    throw new RangeError("asymmetric cycle is outside finite precision");
  const start = forward ? lowPosition : highPosition;
  const blend = 10 * u ** 3 - 15 * u ** 4 + 6 * u ** 5;
  const blendVelocity = 30 * u ** 2 - 60 * u ** 3 + 30 * u ** 4;
  const blendAcceleration = 60 * u - 180 * u ** 2 + 120 * u ** 3;
  const result = {
    position: start + delta * blend,
    velocity: (delta * blendVelocity) / duration,
    acceleration: (delta * blendAcceleration) / (duration * duration),
  };
  if (!Object.values(result).every(Number.isFinite))
    throw new RangeError("asymmetric cycle result exceeds finite range");
  return result;
}

/** Safe rest-to-rest transition between calibrated five-joint references.
 * The quintic blend preserves endpoint position with zero endpoint velocity
 * and acceleration. Callers must cancel this transition on STOP.
 */
export class SafeJointTransition {
  private readonly start: JointTargets;
  private readonly target: JointTargets;

  constructor(
    start: JointTargets,
    target: JointTargets,
    readonly limits: JointLimits,
    readonly durationSeconds: number,
  ) {
    positive(durationSeconds, "durationSeconds");
    this.start = validateJointTargets(start, limits);
    this.target = validateJointTargets(target, limits);
  }

  sample(elapsedSeconds: number): JointTargets {
    finite(elapsedSeconds, "elapsedSeconds");
    const u = Math.max(0, Math.min(1, elapsedSeconds / this.durationSeconds));
    const s = 10 * u ** 3 - 15 * u ** 4 + 6 * u ** 5;
    const result = {} as Record<keyof JointTargets, number>;
    for (const joint of Object.keys(this.start) as (keyof JointTargets)[]) {
      result[joint] = this.start[joint] + (this.target[joint] - this.start[joint]) * s;
    }
    return validateJointTargets(result, this.limits);
  }

  get duration(): number {
    return this.durationSeconds;
  }
}

function validateJointTargets(targets: JointTargets, limits: JointLimits): JointTargets {
  const names: (keyof JointTargets)[] = ["frontLeft", "frontRight", "rearLeft", "rearRight", "head"];
  const result = {} as Record<keyof JointTargets, number>;
  for (const joint of names) {
    const value = targets[joint];
    const [min, max] = limits[joint];
    if (!Number.isFinite(min) || !Number.isFinite(max) || min > max)
      throw new RangeError(`invalid limits for ${joint}`);
    if (!Number.isFinite(value) || value < min || value > max)
      throw new RangeError(`target outside calibrated limits: ${joint}`);
    result[joint] = value;
  }
  return result;
}
