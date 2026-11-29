import { describe, expect, it } from "vitest";
import {
  applyDeadzone,
  ExponentialSmoother,
  gaitReferences,
  OnePoleLowPass,
  quinticBlend,
  SafetyController,
  SlewRateLimiter,
  validateTargets,
  type JointLimits,
} from "../src/index";

describe("EWOK control primitives", () => {
  it("rescales deadzone continuously and smooths with the configured EMA", () => {
    expect(applyDeadzone(0.1, 0.2)).toBe(0);
    expect(applyDeadzone(1, 0.2)).toBeCloseTo(1);
    const ema = new ExponentialSmoother(0.25);
    expect(ema.update(4)).toBe(4);
    expect(ema.update(8)).toBe(5);
    const oppositeSigns = new ExponentialSmoother(0.5);
    oppositeSigns.update(Number.MAX_VALUE);
    expect(oppositeSigns.update(-Number.MAX_VALUE)).toBe(0);
  });
  it("low-pass initializes without a startup transient and attenuates a step", () => {
    const filter = new OnePoleLowPass(50, 5);
    expect(filter.update(2)).toBe(2);
    const next = filter.update(10);
    expect(next).toBeGreaterThan(2);
    expect(next).toBeLessThan(10);
    expect(() => filter.reset(Number.NaN)).toThrow(/finite/);
    const omega = (2 * Math.PI * 5) / 50;
    const pole = filter.coefficient;
    const alpha = 1 - pole;
    const magnitude =
      alpha / Math.sqrt(1 + pole * pole - 2 * pole * Math.cos(omega));
    expect(magnitude).toBeCloseTo(1 / Math.sqrt(2), 10);
    expect(pole).toBeGreaterThan(0);
    expect(pole).toBeLessThan(1);
    expect(
      () => new OnePoleLowPass(Number.MAX_VALUE, Number.MIN_VALUE),
    ).toThrow(/precision/);
  });
  it("bounds reference velocity and quintic blend endpoints", () => {
    const limiter = new SlewRateLimiter(0, 10);
    expect(limiter.update(90, 0.1)).toBeCloseTo(1);
    expect(() => new SlewRateLimiter(0, Number.MAX_VALUE).update(1, 2)).toThrow(
      /finite range/,
    );
    expect(quinticBlend(0, 1)).toBe(0);
    expect(quinticBlend(1, 1)).toBe(1);
    expect(quinticBlend(0.5, 1)).toBeCloseTo(0.5);
  });
  it("creates a phase-coordinated four-leg reference", () => {
    const refs = gaitReferences(Math.PI / 2, 10, [0, Math.PI, Math.PI, 0], 90);
    expect(refs.frontLeft).toBeCloseTo(100);
    expect(refs.frontRight).toBeCloseTo(80);
    expect(refs.rearLeft).toBeCloseTo(80);
    expect(refs.rearRight).toBeCloseTo(100);
  });
  it("rejects non-finite and uncalibrated/out-of-limit targets", () => {
    const limits: JointLimits = {
      frontLeft: [20, 160],
      frontRight: [20, 160],
      rearLeft: [20, 160],
      rearRight: [20, 160],
      head: [30, 150],
    };
    expect(() => validateTargets({ frontLeft: 90 }, limits)).toThrow();
    expect(() =>
      validateTargets(
        {
          frontLeft: 10,
          frontRight: 90,
          rearLeft: 90,
          rearRight: 90,
          head: 90,
        },
        limits,
      ),
    ).toThrow(/frontLeft/);
  });
  it("requires explicit arm, prioritizes STOP, rejects replay, and times out", () => {
    const safety = new SafetyController(500);
    expect(safety.acceptsMotion).toBe(false);
    safety.handle("ARM", 100);
    expect(safety.acceptsMotion).toBe(true);
    expect(safety.acceptSequence(4)).toBe(true);
    expect(safety.acceptSequence(4)).toBe(false);
    expect(safety.handle("STOP", 110)).toBe("STOPPED");
    expect(safety.acceptsMotion).toBe(false);
    expect(safety.handle("CLEAR_STOP", 120)).toBe("DISARMED");
    safety.handle("ARM", 200);
    expect(safety.tick(701)).toBe("DISARMED");
  });
  it("keeps faults latched through STOP, DISARM, and clear-stop", () => {
    const safety = new SafetyController(500);
    safety.handle("FAULT", 1);
    expect(safety.handle("STOP", 2)).toBe("FAULT");
    expect(safety.handle("DISARM", 3)).toBe("FAULT");
    expect(safety.handle("CLEAR_STOP", 4)).toBe("FAULT");
    expect(safety.handle("ARM", 5)).toBe("FAULT");
    expect(safety.acceptsMotion).toBe(false);
  });
  it("offers an atomic sequenced path that leaves STOP and DISARM available", () => {
    const safety = new SafetyController(500);
    expect(safety.dispatch("ARM", 9, 10)).toEqual({
      accepted: true,
      state: "ARMED",
    });
    expect(safety.dispatch("HEARTBEAT", 9, 20)).toEqual({
      accepted: false,
      state: "ARMED",
    });
    expect(safety.dispatch("STOP", 1, 30)).toEqual({
      accepted: true,
      state: "STOPPED",
    });
    expect(safety.dispatch("DISARM", 0, 40)).toEqual({
      accepted: true,
      state: "DISARMED",
    });
  });
});
