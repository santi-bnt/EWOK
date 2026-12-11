#include "ewok_control.h"
#include "ewok_runtime.h"
#include "ewok_expression.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef EWOK_CONTROL_VECTOR_PATH
#define EWOK_CONTROL_VECTOR_PATH "firmware/control/control_vectors.csv"
#endif

static void close_to(double actual, double expected, double tolerance) {
    assert(isfinite(actual));
    assert(fabs(actual - expected) <= tolerance);
}

static void test_typescript_parity_vectors(void) {
    FILE *vectors = fopen(EWOK_CONTROL_VECTOR_PATH, "r");
    char line[192];
    unsigned count = 0u;
    assert(vectors != NULL);
    while (fgets(line, sizeof(line), vectors) != NULL) {
        char operation[16];
        double initial, target, dt, parameter, expected, actual = NAN;
        if (line[0] == '#') continue;
        assert(sscanf(line, "%15[^,],%lf,%lf,%lf,%lf,%lf", operation,
                      &initial, &target, &dt, &parameter, &expected) == 6);
        if (operation[0] == 'S') {
            ewok_slew_limiter_t state;
            assert(ewok_slew_init(&state, initial, parameter));
            assert(ewok_slew_update(&state, target, dt, &actual));
        } else if (operation[0] == 'A') {
            ewok_acceleration_limiter_t state;
            assert(ewok_acceleration_init(&state, initial, parameter));
            assert(ewok_acceleration_update(&state, target, dt, &actual));
        } else if (operation[0] == 'J') {
            ewok_jerk_limiter_t state;
            assert(ewok_jerk_init(&state, initial, parameter));
            assert(ewok_jerk_update(&state, target, dt, &actual));
        } else if (operation[0] == 'I') {
            ewok_iir1_t state;
            assert(ewok_iir1_init(&state, parameter, true, initial));
            assert(ewok_iir1_update(&state, target, &actual));
        } else {
            assert(!"unknown common parity operation");
        }
        close_to(actual, expected, 1e-13);
        ++count;
    }
    fclose(vectors);
    assert(count == 8u);
}

static void test_bounded_quintic_trajectory(void) {
    const ewok_motion_limits_t limits = {-20.0, 20.0, 2.0, 1.0, 2.0};
    ewok_quintic_trajectory_t trajectory;
    ewok_motion_sample_t sample;
    unsigned i;
    assert(ewok_quintic_start(&trajectory, -10.0, 10.0, &limits));
    assert(trajectory.duration_s > 0.0);
    for (i = 0; i <= 1000; ++i) {
        const double t = trajectory.duration_s * (double)i / 1000.0;
        assert(ewok_quintic_sample(&trajectory, t, &sample));
        assert(sample.position >= -10.0 - 1e-10 && sample.position <= 10.0 + 1e-10);
        assert(fabs(sample.velocity) <= limits.max_velocity + 1e-10);
        assert(fabs(sample.acceleration) <= limits.max_acceleration + 1e-10);
        assert(fabs(sample.jerk) <= limits.max_jerk + 1e-10);
    }
    assert(ewok_quintic_sample(&trajectory, 0.0, &sample));
    close_to(sample.position, -10.0, 1e-14);
    close_to(sample.velocity, 0.0, 1e-14);
    assert(ewok_quintic_sample(&trajectory, trajectory.duration_s, &sample));
    close_to(sample.position, 10.0, 1e-14);
    close_to(sample.velocity, 0.0, 1e-14);

    assert(ewok_quintic_start(&trajectory, 10.0, -10.0, &limits));
    assert(ewok_quintic_sample(&trajectory, trajectory.duration_s / 2.0, &sample));
    assert(sample.velocity < 0.0);
    assert(!ewok_quintic_start(&trajectory, -21.0, 0.0, &limits));
    assert(!ewok_quintic_start(&trajectory, 0.0, 21.0, &limits));
}

static void test_validation_and_timeout_sized_steps(void) {
    ewok_motion_limits_t limits = {-1.0, 1.0, 1.0, 1.0, 1.0};
    ewok_slew_limiter_t slew;
    ewok_quintic_trajectory_t trajectory;
    ewok_motion_sample_t sample;
    double value;
    assert(ewok_reference_clamp(2.0, -1.0, 1.0, &value)); close_to(value, 1.0, 0.0);
    assert(!ewok_reference_clamp(NAN, -1.0, 1.0, &value));
    assert(ewok_motion_limits_valid(&limits));
    limits.max_jerk = 0.0;
    assert(!ewok_motion_limits_valid(&limits));
    assert(ewok_slew_init(&slew, 0.0, 1.0));
    assert(!ewok_slew_update(&slew, 1.0, INFINITY, &value));
    limits.max_jerk = 1.0;
    assert(ewok_quintic_start(&trajectory, 0.0, 1.0, &limits));
    assert(ewok_quintic_advance(&trajectory, trajectory.duration_s + 1.0, &sample));
    close_to(sample.position, 1.0, 0.0);
    close_to(sample.velocity, 0.0, 0.0);
}

static void test_runtime_gate_and_atomic_targets(void) {
    ewok_runtime_t runtime;
    ewok_runtime_config_t config = {0};
    double target[EWOK_RUNTIME_JOINTS] = {0.5, -0.5, 0.25, -0.25, 0.0};
    double positions[EWOK_RUNTIME_JOINTS];
    unsigned i;
    assert(!ewok_runtime_init(&runtime, &config));
    config.persistent_state_valid = true;
    config.calibration_valid = false;
    assert(!ewok_runtime_init(&runtime, &config));
    config.calibration_valid = true;
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i) {
        config.initial_position[i] = 0.0;
        config.limits[i] = (ewok_motion_limits_t){-1.0, 1.0, 1.0, 1.0, 1.0};
    }
    assert(ewok_runtime_init(&runtime, &config));
    assert(ewok_runtime_set_targets(&runtime, target));
    assert(ewok_runtime_tick(&runtime, 0.01, positions));
    assert(runtime.moving);
    target[4] = 2.0;
    assert(!ewok_runtime_set_targets(&runtime, target));
    ewok_runtime_stop(&runtime);
    assert(!runtime.moving);
    assert(!runtime.ready);
    assert(!ewok_runtime_set_targets(&runtime, target));
    for (i = 0; i < EWOK_RUNTIME_JOINTS; ++i)
        close_to(runtime.position[i], positions[i], 1e-14);
}

static size_t lit_pixels(const ewok_oled_frame_t *frame) {
    size_t i, count = 0;
    for (i = 0; i < EWOK_OLED_FRAME_BYTES; ++i) {
        uint8_t value = frame->pages[i];
        while (value != 0u) { count += value & 1u; value >>= 1u; }
    }
    return count;
}

static bool pixel_is_lit(const ewok_oled_frame_t *frame, unsigned x, unsigned y) {
    const size_t index = x + (y / 8u) * EWOK_OLED_WIDTH;
    return (frame->pages[index] & (uint8_t)(1u << (y & 7u))) != 0u;
}

static void test_shared_oled_expression_frames(void) {
    ewok_oled_frame_t normal, happy, sad, sleepy, left, right;
    assert(ewok_expression_render(&normal, EWOK_EXPRESSION_NORMAL, 0));
    assert(ewok_expression_render(&happy, EWOK_EXPRESSION_HAPPY, 0));
    assert(ewok_expression_render(&sad, EWOK_EXPRESSION_SAD, 0));
    assert(ewok_expression_render(&sleepy, EWOK_EXPRESSION_SLEEPY, 0));
    assert(ewok_expression_render(&left, EWOK_EXPRESSION_LOOK_LEFT, 0));
    assert(ewok_expression_render(&right, EWOK_EXPRESSION_LOOK_RIGHT, 0));
    assert(lit_pixels(&normal) > 0u);
    assert(memcmp(&happy, &sad, sizeof(happy)) != 0);
    assert(pixel_is_lit(&happy, 64u, 52u));
    assert(pixel_is_lit(&happy, 78u, 45u));
    assert(pixel_is_lit(&sad, 64u, 45u));
    assert(pixel_is_lit(&sad, 78u, 52u));
    assert(lit_pixels(&sleepy) < lit_pixels(&normal));
    assert(memcmp(&left, &right, sizeof(left)) != 0);
    assert(!ewok_expression_render(&normal, (ewok_expression_t)-1, 0));
}

int main(void) {
    test_typescript_parity_vectors();
    test_bounded_quintic_trajectory();
    test_validation_and_timeout_sized_steps();
    test_runtime_gate_and_atomic_targets();
    test_shared_oled_expression_frames();
    puts("EWOK embedded control tests passed");
    return 0;
}
