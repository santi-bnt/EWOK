import { describe, expect, it } from "vitest";
// @ts-expect-error Node's fs builtin is available in Vitest's Node runtime.
import { readFileSync } from "node:fs";
import {
  AccelerationLimiter,
  ExponentialSmoother,
  JerkLimiter,
  SlewRateLimiter,
} from "../src/index";

const fixtureText = readFileSync(
  new URL("../../../firmware/control/control_vectors.csv", import.meta.url),
  "utf8",
 ) as string;
const fixture = fixtureText
  .split(/\r?\n/)
  .filter((line) => line.length > 0 && !line.startsWith("#"));

describe("native and TypeScript control conformance vectors", () => {
  it("matches each shared reference/filter vector", () => {
    expect(fixture).toHaveLength(8);
    for (const line of fixture) {
      const [operation, initialRaw, targetRaw, dtRaw, parameterRaw, expectedRaw] =
        line.split(",");
      const initial = Number(initialRaw);
      const target = Number(targetRaw);
      const dt = Number(dtRaw);
      const parameter = Number(parameterRaw);
      const expected = Number(expectedRaw);
      let actual: number;
      switch (operation) {
        case "SLEW":
          actual = new SlewRateLimiter(initial, parameter).update(target, dt);
          break;
        case "ACCEL":
          actual = new AccelerationLimiter(initial, parameter).update(target, dt);
          break;
        case "JERK":
          actual = new JerkLimiter(initial, parameter).update(target, dt);
          break;
        case "IIR": {
          const filter = new ExponentialSmoother(1 - parameter);
          filter.reset(initial);
          actual = filter.update(target);
          break;
        }
        default:
          throw new Error(`Unknown parity operation ${operation}`);
      }
      expect(actual).toBeCloseTo(expected, 12);
    }
  });
});
