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
    assert "return limitsValid && value >= pulseMinUs && value <= pulseMaxUs" in source
    assert "if (!armed || !pwmActive)" in source
    assert "!limitsValid || !parse_u32(startText, &startUs) || !in_limits(startUs)" in source
    assert "if (!set_signal(startUs))" in source


def test_stop_disarms_and_disables_pwm():
    source = SOURCE.read_text(encoding="utf-8")
    stop = source.split("void stop_outputs(", 1)[1].split("void watchdog_start", 1)[0]
    assert "armed = false;" in stop
    assert "pwmActive = false;" in stop
    assert "servoSignal.write(0.0f);" in stop
