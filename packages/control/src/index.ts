/** Hardware-independent EWOK control primitives. No measured position is implied. */

export type JointName =
  "frontLeft" | "frontRight" | "rearLeft" | "rearRight" | "head";
export type JointLimits = Readonly<
  Record<JointName, readonly [minDeg: number, maxDeg: number]>
>;
export type JointTargets = Readonly<Record<JointName, number>>;

export function clamp(value: number, min: number, max: number): number {
  if (
    !Number.isFinite(value) ||
    !Number.isFinite(min) ||
    !Number.isFinite(max) ||
    min > max
  ) {
    throw new RangeError("clamp requires finite values and min <= max");
  }
  return Math.min(max, Math.max(min, value));
}

/** Linear deadband with continuous rescaling outside the dead zone. */
export function applyDeadzone(value: number, threshold: number): number {
  if (
    !Number.isFinite(value) ||
    !Number.isFinite(threshold) ||
    threshold < 0 ||
    threshold >= 1
  ) {
    throw new RangeError("value must be finite and deadzone in [0, 1)");
  }
  const magnitude = Math.abs(value);
  if (magnitude <= threshold) return 0;
  return Math.sign(value) * ((magnitude - threshold) / (1 - threshold));
}

/** One-pole EMA, alpha in (0, 1]; smaller alpha smooths more and adds lag. */
export class ExponentialSmoother {
  private value: number | undefined;
  constructor(readonly alpha: number) {
    if (!Number.isFinite(alpha) || alpha <= 0 || alpha > 1)
      throw new RangeError("alpha must be in (0, 1]");
  }
  reset(value?: number): void {
    if (value !== undefined && !Number.isFinite(value))
      throw new RangeError("reset value must be finite");
    this.value = value;
  }
  update(input: number): number {
    if (!Number.isFinite(input)) throw new RangeError("input must be finite");
    const next =
      this.value === undefined
        ? input
        : this.alpha * input + (1 - this.alpha) * this.value;
    if (!Number.isFinite(next))
      throw new RangeError("smoothed value overflowed finite range");
    this.value = next;
    return next;
  }
  get current(): number | undefined {
    return this.value;
  }
}

/** Sample-rate-aware one-pole low-pass with an exact digital -3 dB frequency parameter. */
export class OnePoleLowPass {
  private state: number | undefined;
  readonly coefficient: number;
  constructor(sampleRateHz: number, cutoffHz: number) {
    if (
      !Number.isFinite(sampleRateHz) ||
      !Number.isFinite(cutoffHz) ||
      sampleRateHz <= 0 ||
      cutoffHz <= 0 ||
      cutoffHz >= sampleRateHz / 2
    ) {
      throw new RangeError("require 0 < cutoffHz < Nyquist < sampleRateHz");
    }
    // Solve |H(e^jωc)| = 1/√2 for α, with p = 1-α.
    // This gives α = 2 sin(ωc/2) / (sin(ωc/2) + √(1 + sin²(ωc/2))).
    const halfAngle = Math.sin((Math.PI * cutoffHz) / sampleRateHz);
    const alpha =
      (2 * halfAngle) / (halfAngle + Math.sqrt(1 + halfAngle * halfAngle));
    if (!Number.isFinite(alpha) || alpha <= 0 || alpha >= 1)
      throw new RangeError(
        "cutoff/sample rate ratio is outside representable precision",
      );
    this.coefficient = 1 - alpha;
  }
  reset(value?: number): void {
    if (value !== undefined && !Number.isFinite(value))
      throw new RangeError("reset value must be finite");
    this.state = value;
  }
  update(input: number): number {
    if (!Number.isFinite(input)) throw new RangeError("input must be finite");
    const next =
      this.state === undefined
        ? input
        : this.coefficient * this.state + (1 - this.coefficient) * input;
    if (!Number.isFinite(next))
      throw new RangeError("filtered value overflowed finite range");
    this.state = next;
    return next;
  }
  get current(): number | undefined {
    return this.state;
  }
}

/** Bounded reference generator. Limits are chosen per joint after calibration. */
export class SlewRateLimiter {
  private value: number;
  constructor(
    initial: number,
    readonly maxRatePerSecond: number,
  ) {
    if (
      !Number.isFinite(initial) ||
      !Number.isFinite(maxRatePerSecond) ||
      maxRatePerSecond <= 0
    )
      throw new RangeError("invalid slew limiter configuration");
    this.value = initial;
  }
  reset(value: number): void {
    if (!Number.isFinite(value)) throw new RangeError("value must be finite");
    this.value = value;
  }
  update(target: number, dtSeconds: number): number {
    if (
      !Number.isFinite(target) ||
      !Number.isFinite(dtSeconds) ||
      dtSeconds < 0
    )
      throw new RangeError("target must be finite and dt nonnegative");
    const step = this.maxRatePerSecond * dtSeconds;
    if (!Number.isFinite(step))
      throw new RangeError("rate × dt exceeds finite range");
    if (target > this.value) {
      const next = this.value + step;
      this.value = next >= target ? target : next;
    } else if (target < this.value) {
      const next = this.value - step;
      this.value = next <= target ? target : next;
    }
    return this.value;
  }
  get current(): number {
    return this.value;
  }
}

/** Quintic time scaling with zero endpoint velocity and acceleration. */
export function quinticBlend(
  elapsedSeconds: number,
  durationSeconds: number,
): number {
  if (
    !Number.isFinite(elapsedSeconds) ||
    !Number.isFinite(durationSeconds) ||
    durationSeconds <= 0
  )
    throw new RangeError("duration must be positive");
  const u = clamp(elapsedSeconds / durationSeconds, 0, 1);
  return 10 * u ** 3 - 15 * u ** 4 + 6 * u ** 5;
}

/** Four-leg sinusoidal position references. This is a kinematic animation, not proof of gait stability. */
export function gaitReferences(
  phaseRadians: number,
  amplitudeDeg: number,
  phaseOffsets: readonly [number, number, number, number],
  centerDeg: number,
): Pick<JointTargets, "frontLeft" | "frontRight" | "rearLeft" | "rearRight"> {
  if (
    ![phaseRadians, amplitudeDeg, centerDeg, ...phaseOffsets].every(
      Number.isFinite,
    ) ||
    amplitudeDeg < 0
  )
    throw new RangeError(
      "gait values must be finite and amplitude nonnegative",
    );
  const [fl, fr, rl, rr] = phaseOffsets;
  const frontLeft = centerDeg + amplitudeDeg * Math.sin(phaseRadians + fl);
  const frontRight = centerDeg + amplitudeDeg * Math.sin(phaseRadians + fr);
  const rearLeft = centerDeg + amplitudeDeg * Math.sin(phaseRadians + rl);
  const rearRight = centerDeg + amplitudeDeg * Math.sin(phaseRadians + rr);
  return { frontLeft, frontRight, rearLeft, rearRight };
}

export function validateTargets(
  targets: Partial<Record<JointName, number>>,
  limits: JointLimits,
): JointTargets {
  const names: readonly JointName[] = [
    "frontLeft",
    "frontRight",
    "rearLeft",
    "rearRight",
    "head",
  ];
  const result = {} as Record<JointName, number>;
  for (const name of names) {
    const value = targets[name];
    const [min, max] = limits[name];
    if (!Number.isFinite(min) || !Number.isFinite(max) || min > max)
      throw new RangeError(`invalid limits for ${name}`);
    if (
      value === undefined ||
      !Number.isFinite(value) ||
      value < min ||
      value > max
    )
      throw new RangeError(`target out of configured limits: ${name}`);
    result[name] = value;
  }
  return result;
}

export type SafetyState = "DISARMED" | "ARMED" | "STOPPED" | "FAULT";
export type SafetyEvent =
  "ARM" | "DISARM" | "STOP" | "CLEAR_STOP" | "FAULT" | "HEARTBEAT";

/** Logical interlock only. Hardware must implement its own watchdog and STOP path. */
export class SafetyController {
  private _state: SafetyState = "DISARMED";
  private lastSequence = -1;
  private lastHeartbeatMs: number | undefined;
  constructor(readonly watchdogTimeoutMs: number) {
    if (!Number.isFinite(watchdogTimeoutMs) || watchdogTimeoutMs <= 0)
      throw new RangeError("watchdog timeout must be positive");
  }
  get state(): SafetyState {
    return this._state;
  }
  get acceptsMotion(): boolean {
    return this._state === "ARMED";
  }
  handle(event: SafetyEvent, nowMs: number): SafetyState {
    if (!Number.isFinite(nowMs)) throw new RangeError("time must be finite");
    // STOP has unconditional priority, including while disarmed or faulted.
    if (event === "STOP") {
      if (this._state !== "FAULT") this._state = "STOPPED";
      this.lastHeartbeatMs = undefined;
      return this._state;
    }
    switch (event) {
      case "ARM":
        if (this._state === "DISARMED") {
          this._state = "ARMED";
          this.lastHeartbeatMs = nowMs;
        }
        break;
      case "DISARM":
        if (this._state !== "FAULT") this._state = "DISARMED";
        this.lastHeartbeatMs = undefined;
        break;
      case "CLEAR_STOP":
        if (this._state === "STOPPED") this._state = "DISARMED";
        break;
      case "FAULT":
        this._state = "FAULT";
        this.lastHeartbeatMs = undefined;
        break;
      case "HEARTBEAT":
        if (this._state === "ARMED") this.lastHeartbeatMs = nowMs;
        break;
    }
    return this._state;
  }
  /** Sequence numbers must strictly increase; call only after envelope/CRC authentication. */
  acceptSequence(sequence: number): boolean {
    if (
      !Number.isSafeInteger(sequence) ||
      sequence < 0 ||
      sequence <= this.lastSequence
    )
      return false;
    this.lastSequence = sequence;
    return true;
  }
  /** Preferred atomic command path: STOP/DISARM bypass freshness; all other events consume a new sequence before policy evaluation. */
  dispatch(
    event: SafetyEvent,
    sequence: number,
    nowMs: number,
  ): { accepted: boolean; state: SafetyState } {
    if (!Number.isFinite(nowMs)) throw new RangeError("time must be finite");
    if (
      event !== "STOP" &&
      event !== "DISARM" &&
      !this.acceptSequence(sequence)
    ) {
      return { accepted: false, state: this._state };
    }
    return { accepted: true, state: this.handle(event, nowMs) };
  }
  tick(nowMs: number): SafetyState {
    if (!Number.isFinite(nowMs)) throw new RangeError("time must be finite");
    if (
      this._state === "ARMED" &&
      this.lastHeartbeatMs !== undefined &&
      nowMs - this.lastHeartbeatMs > this.watchdogTimeoutMs
    ) {
      this._state = "DISARMED";
      this.lastHeartbeatMs = undefined;
    }
    return this._state;
  }
}

export * from './motion';
export * from './gait';
export * from './kinematics';
