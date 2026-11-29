# EWOK control core

Pure TypeScript control primitives intended to be deterministic and testable on a computer before porting selected routines to the KL25. Every angle here is a commanded reference. SG90s do not report measured output position, so this package makes no claim of measured or estimated joint state.

## Included and rationale

- `applyDeadzone`: removes small joystick noise and rescales the remainder to keep full-scale input unchanged.
- `ExponentialSmoother`: optional one-pole EMA for noisy user input. It should not be placed in a cascade with the low-pass without measured need; smoothing adds lag.
- `OnePoleLowPass`: first-order IIR designed for exact digital −3 dB at `fc`. Let `Ωc=2πfc/fs`, `s=sin(Ωc/2)`, and `α=2s/(s+√(1+s²))`; then `y[n]=(1−α)y[n−1]+αx[n]`, `p=1−α`, `H(z)=α/(1−pz⁻¹)`. The pole lies in `(0,1)` and the filter is stable. Its group delay is frequency-dependent: `(p cosΩ−p²)/(1−2p cosΩ+p²)` samples. Cost is one multiply/add per sample. No tuning values are asserted for the robot.
- `SlewRateLimiter`: clamps reference change to `rate × dt`; it limits velocity only, not acceleration/jerk. Rejects a nonfinite rate-times-dt product. Keep configured rate conservative and test unloaded before connecting servos.
- `quinticBlend`: normalized `10u³-15u⁴+6u⁵` transition, with zero endpoint velocity and acceleration; useful to shape references over a known duration.
- `gaitReferences`: sinusoidal one-DOF-per-leg reference generator with explicit phase offsets. It is a geometry/reference primitive, not a contact model, balance controller, or evidence of physical locomotion.
- `validateTargets`: requires all five joint targets and caller-supplied calibrated limits. No fabricated calibration defaults are supplied.
- `SafetyController`: host-side logical state/sequence/watchdog model for simulation and protocol tests. Prefer `dispatch(event, sequence, nowMs)` so sequence freshness and state transition are applied atomically. The KL25 must independently enforce startup-disarmed behavior, STOP, timeout, output limits, and watchdog. This software state machine cannot disable physical power by itself.

No PID, sensor fusion, acceleration/jerk limiter, or cascaded filter is included: the specified SG90 setup has no external angle feedback or inertial sensor. Calibration must supply mechanical limits before targets are accepted.

## Test

`npm.cmd test --prefix packages/control` runs Vitest; `npm.cmd run typecheck --prefix packages/control` checks the TypeScript API. Values in tests are software behavior fixtures, not physical calibration recommendations.
