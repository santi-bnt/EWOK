from pathlib import Path


SOURCE = Path(__file__).parents[1] / "src" / "main.cpp"


def test_boot_initializes_pwm_off_before_any_console_command():
    source = SOURCE.read_text(encoding="utf-8")
    main = source.split("int main()", 1)[1]
    assert main.index("servoSignal.period_us(kFrameUs)") < main.index("servoSignal.write(0.0f)")
    assert main.index("servoSignal.write(0.0f)") < main.index("for (;;)")


def test_pwm_can_only_be_enabled_after_explicit_limits_and_arm():
    source = SOURCE.read_text(encoding="utf-8")
    assert "bool limitsValid = false;" in source
    assert "bool armed = false;" in source
    assert "bool in_limits(uint32_t value)" in source
    assert "return limitsValid && limitsAttested && value >= pulseMinUs" in source
    assert "pulseMaxUs < kFrameUs" in source
    assert "if (!armed || !pwmActive)" in source
    assert "!limitsValid || !limitsAttested || extra != nullptr" in source
    assert "if (!set_signal(startUs))" in source


def test_stop_disarms_and_disables_pwm():
    source = SOURCE.read_text(encoding="utf-8")
    stop = source.split("void stop_outputs(", 1)[1].split("void watchdog_start", 1)[0]
    assert "armed = false;" in stop
    assert "pwmActive = false;" in stop
    assert "servoSignal.write(0.0f);" in stop
    assert "pulseCurrentUs = 0u;" in stop
    assert "rampTargetUs = 0u;" in stop


def test_limits_require_operator_documentation_and_local_calibration_attestation():
    source = SOURCE.read_text(encoding="utf-8")
    limits = source.split('std::strcmp(command, "LIMITS") == 0', 1)[1].split(
        'std::strcmp(command, "ARM") == 0', 1
    )[0]
    assert '<model>@<datasheet_ref> CONFIRMED' in limits
    assert "provenanceValid" in limits
    assert 'std::strcmp(confirmation, "CONFIRMED") != 0' in limits
    assert "limitsValid = false;" in limits


def test_arm_rejects_active_session_and_resets_old_references_before_new_pulse():
    source = SOURCE.read_text(encoding="utf-8")
    arm = source.split('std::strcmp(command, "ARM") == 0', 1)[1].split(
        'std::strcmp(command, "RAMP") == 0', 1
    )[0]
    assert "if (armed || pwmActive || rampActive" in arm
    assert "rampTargetUs = 0u;" in arm
    assert "pulseCurrentUs = 0u;" in arm
    assert arm.index("pulseCurrentUs = 0u;") < arm.index("set_signal(startUs)")


def test_console_and_auxiliary_serial_work_have_per_loop_byte_budgets():
    source = SOURCE.read_text(encoding="utf-8")
    assert "constexpr size_t kConsoleByteBudget = 16;" in source
    assert "constexpr size_t kAuxByteBudget = 8;" in source
    poll = source.split("void poll_console()", 1)[1].split("void ramp_tick", 1)[0]
    assert "size_t budget = kConsoleByteBudget;" in poll
    assert "while (budget > 0u && console.readable())" in poll
    assert 'std::memcmp(line, "STOP", 4u) == 0' in poll
    assert 'std::memcmp(line, "DISARM", 6u) == 0' in poll
    uart = source.split("void uart_test_tick", 1)[1].split("void begin_ramp", 1)[0]
    assert "while (budget > 0u" in uart
    assert "uart1.set_blocking(false);" in source
    assert "console.set_blocking(false);" in source
    main_loop = source.split("for (;;) {", 1)[1]
    assert main_loop.index("poll_console();") < main_loop.index("ramp_tick(nowMs);")
    assert "console_tx_tick();" in main_loop


def test_uart_i2c_and_oled_checks_are_gated_from_live_servo_output():
    source = SOURCE.read_text(encoding="utf-8")
    for function_name in ("void scan_i2c()", "void oled_ssd1306_test(", "void test_uart1()"):
        body = source.split(function_name, 1)[1].split("\n}", 1)[0]
        assert "armed || pwmActive" in body
    assert "if (!i2cScanActive || armed || pwmActive) return;" in source
    assert "if (!oledDrawActive || armed || pwmActive) return;" in source
    assert "one address per loop" in source
    assert "checkerboard drawing asynchronously" in source


def test_oled_i2c_transfers_are_chunked_and_poll_stop_between_chunks():
    source = SOURCE.read_text(encoding="utf-8")
    assert "constexpr size_t kI2cPayloadBudget = 8;" in source
    for function_name in ("bool send_oled_command(", "bool send_oled_data("):
        body = source.split(function_name, 1)[1].split("\n}", 1)[0]
        assert body.index("i2cTransferBusy = true;") < body.index("poll_console();")
        assert "poll_console();" in body
        assert "generation != stopGeneration" in body
        assert "length - offset > kI2cPayloadBudget" in body
        assert "oledBus.stop();" in body
