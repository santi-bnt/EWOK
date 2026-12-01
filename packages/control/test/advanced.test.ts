import { describe, expect, it } from "vitest";
import {
  AccelerationLimiter,
  asymmetricCycle,
  coordinatedGaitReferences,
  GaitCoordinator,
  HysteresisGate,
  JerkLimiter,
  passiveKneeEquilibrium,
  SCurveProfile,
  SafeJointTransition,
  TrapezoidalProfile,
  twoSegmentForwardKinematics,
  twoSegmentInverseKinematics,
  type JointLimits,
  type JointTargets,
} from "../src/index";

const limits: JointLimits = {
  frontLeft: [-30, 30],
  frontRight: [-30, 30],
  rearLeft: [-30, 30],
  rearRight: [-30, 30],
  head: [-45, 45],
};

const neutral: JointTargets = {
  frontLeft: 0,
  frontRight: 0,
  rearLeft: 0,
  rearRight: 0,
  head: 0,
};

describe("EWOK advanced reference generation", () => {
  it("uses separate rising and falling thresholds for hysteresis", () => {
    const gate = new HysteresisGate(0.3, 0.6);
    expect(gate.update(0.59)).toBe(false);
    expect(gate.update(0.6)).toBe(true);
    expect(gate.update(0.45)).toBe(true);
    expect(gate.update(0.3)).toBe(false);
    expect(() => new HysteresisGate(1, 1)).toThrow(/below/);
  });

  it("bounds velocity change by acceleration and acceleration change by jerk", () => {
    const velocity = new AccelerationLimiter(0, 2);
    expect(velocity.update(100, 0.1)).toBeCloseTo(0.2);
    expect(velocity.update(-100, 0.1)).toBeCloseTo(0);
    const acceleration = new JerkLimiter(0, 4);
    expect(acceleration.update(100, 0.1)).toBeCloseTo(0.4);
    expect(acceleration.update(-100, 0.1)).toBeCloseTo(0);
    expect(() => velocity.update(2, Number.MAX_VALUE)).toThrow(/overflowed/);
  });

  it("samples triangular and trapezoidal velocity profiles at bounded endpoints", () => {
    const triangular = new TrapezoidalProfile(0, 1, 10, 2);
    expect(triangular.cruiseTime).toBe(0);
    expect(triangular.sample(triangular.duration).position).toBe(1);
    expect(triangular.sample(triangular.duration / 2).velocity).toBeCloseTo(Math.sqrt(2));

    const trapezoid = new TrapezoidalProfile(1, 11, 2, 1);
    expect(trapezoid.cruiseTime).toBeGreaterThan(0);
    expect(trapezoid.sample(trapezoid.accelerationTime + 0.5).velocity).toBeCloseTo(2);
    expect(trapezoid.sample(trapezoid.duration).position).toBe(11);

    const reverse = new TrapezoidalProfile(3, -1, 2, 1);
    expect(reverse.sample(reverse.accelerationTime / 2).velocity).toBeLessThan(0);
    expect(reverse.sample(reverse.duration).position).toBe(-1);
    expect(() => new TrapezoidalProfile(0, Number.MIN_VALUE, 1, Number.MIN_VALUE)).toThrow(/finite range/);
  });

  it("keeps seven-phase S-curve position, velocity, acceleration, and jerk bounded", () => {
    for (const [start, target] of [[0, 10], [10, 0], [0, 0]] as const) {
      const profile = new SCurveProfile(start, target, 2, 1, 2);
      const distance = Math.abs(target - start);
      for (let t = 0; t <= profile.duration; t += Math.max(profile.duration / 300, 1e-4)) {
        const sample = profile.sample(t);
        expect(sample.position).toBeGreaterThanOrEqual(Math.min(start, target) - 1e-8);
        expect(sample.position).toBeLessThanOrEqual(Math.max(start, target) + 1e-8);
        expect(Math.abs(sample.velocity)).toBeLessThanOrEqual(2 + 1e-8);
        expect(Math.abs(sample.acceleration)).toBeLessThanOrEqual(1 + 1e-8);
        expect(Math.abs(sample.jerk)).toBeLessThanOrEqual(2 + 1e-8);
      }
      expect(profile.sample(0).position).toBe(start);
      expect(profile.sample(profile.duration).position).toBe(target);
      expect(profile.sample(profile.duration).velocity).toBe(0);
      if (distance === 0) expect(profile.duration).toBe(0);
    }
    expect(new SCurveProfile(0, 100, 2, 1, 2).cruiseTime).toBeGreaterThan(0);
    expect(new SCurveProfile(0, 0.01, 2, 1, 2).cruiseTime).toBe(0);
    expect(() => new SCurveProfile(0, Number.MIN_VALUE, 1, 1, 1)).toThrow(/finite range/);
  });

  it("creates unequal-time periodic motion with smooth reversals", () => {
    const start = asymmetricCycle(0, 2, -10, 10, 0.25);
    const high = asymmetricCycle(0.25, 2, -10, 10, 0.25);
    const returnStart = asymmetricCycle(0.25 + 1e-8, 2, -10, 10, 0.25);
    expect(start.position).toBe(-10);
    expect(start.velocity).toBe(0);
    expect(high.position).toBe(10);
    expect(high.velocity).toBeCloseTo(0);
    expect(returnStart.position).toBeCloseTo(10, 5);
    expect(returnStart.velocity).toBeCloseTo(0, 5);
    expect(asymmetricCycle(1, 2, -10, 10, 0.25).position).toBe(-10);
  });

  it("coordinates diagonal references and transitions only within calibrated limits", () => {
    const refs = coordinatedGaitReferences("diagonal", Math.PI / 2, 10, neutral, limits);
    expect(refs.frontLeft).toBeCloseTo(10);
    expect(refs.rearRight).toBeCloseTo(10);
    expect(refs.frontRight).toBeCloseTo(-10);
    expect(refs.rearLeft).toBeCloseTo(-10);
    expect(() => coordinatedGaitReferences("diagonal", Math.PI / 2, 50, neutral, limits)).toThrow(/limits/);

    const coordinator = new GaitCoordinator(limits);
    const transition = coordinator.transition(neutral, "diagonal", Math.PI / 2, 10, neutral, 2);
    for (let i = 0; i <= 100; i += 1) {
      const sample = transition.sample((2 * i) / 100);
      for (const joint of Object.keys(neutral) as (keyof JointTargets)[]) {
        expect(sample[joint]).toBeGreaterThanOrEqual(limits[joint][0]);
        expect(sample[joint]).toBeLessThanOrEqual(limits[joint][1]);
      }
    }
    expect(transition.sample(0)).toEqual(neutral);
    expect(transition.sample(2)).toEqual(refs);
    expect(() => new SafeJointTransition(neutral, { ...neutral, head: 50 }, limits, 2)).toThrow(/limits/);
  });

  it("round-trips two-segment planar kinematics and clamps the passive spring estimate", () => {
    const geometry = { upperLength: 0.1, lowerLength: 0.08 };
    const expected = { hipRadians: 0.3, kneeRelativeRadians: 0.5 };
    const point = twoSegmentForwardKinematics(geometry, expected.hipRadians, expected.kneeRelativeRadians);
    const actual = twoSegmentInverseKinematics(geometry, point);
    expect(actual.hipRadians).toBeCloseTo(expected.hipRadians, 10);
    expect(actual.kneeRelativeRadians).toBeCloseTo(expected.kneeRelativeRadians, 10);
    expect(() => twoSegmentInverseKinematics(geometry, { x: 1, y: 1 })).toThrow(/workspace/);
    expect(() => twoSegmentInverseKinematics(geometry, point, "unknown" as "positive")).toThrow(/branch/);

    const spring = {
      restAngleRadians: 0.2,
      stiffnessNmPerRadian: 2,
      minAngleRadians: 0,
      maxAngleRadians: 0.5,
    };
    expect(passiveKneeEquilibrium(spring, 0.2)).toBeCloseTo(0.3);
    expect(passiveKneeEquilibrium(spring, 10)).toBe(0.5);
    expect(() => passiveKneeEquilibrium({ ...spring, stiffnessNmPerRadian: 0 }, 0)).toThrow(/parameters/);
  });
});
