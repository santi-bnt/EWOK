from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[3]
PROFILE = ROOT / "firmware" / "esp32-mini"


class MiniProfileSafetyTests(unittest.TestCase):
    def test_build_requires_physical_outputs_disabled(self):
        platformio = (PROFILE / "platformio.ini").read_text(encoding="utf-8")
        source = (PROFILE / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("-DEWOK_MINI_PHYSICAL_OUTPUTS_ENABLED=0", platformio)
        self.assertIn("EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED != 0", source)

    def test_runtime_has_no_unvalidated_configuration_or_output_calls(self):
        source = (PROFILE / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("ewok_runtime_init(&controlRuntime, &runtimeConfig)", source)
        self.assertNotIn("ewok_runtime_tick(", source)
        self.assertNotIn("ledcWrite(", source)
        self.assertNotIn("ledcAttachPin(", source)
        self.assertNotIn("analogWrite(", source)
        self.assertNotIn("Wire.begin(", source)
        self.assertIn("sendJson(423", source)

    def test_shared_control_security_and_expression_modules_are_compiled(self):
        source = (PROFILE / "src" / "shared_core.cpp").read_text(encoding="utf-8")
        for module in (
            "ewok_control.c",
            "ewok_runtime.c",
            "ewok_expression.c",
            "ewok_auth.c",
        ):
            self.assertIn(module, source)

    def test_credentials_are_provisioned_without_defaults(self):
        source = (PROFILE / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn("SETAP <ssid>", source)
        self.assertIn("password.length() < 12", source)
        self.assertIn("token.length() < 32", source)
        self.assertIn("bool valid = false;", source)


if __name__ == "__main__":
    unittest.main()
