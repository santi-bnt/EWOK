#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "ewok_auth.h"
#include "ewok_expression.h"
#include "ewok_runtime.h"

#include <cstring>

#if !defined(EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED) || EWOK_MINI_PHYSICAL_OUTPUTS_ENABLED != 0
#error "EWOK Mini physical outputs must remain fail-closed until validation is complete"
#endif

namespace {
constexpr size_t kSsidMax = 32;
constexpr size_t kSecretMax = 63;

struct NetworkCredentials {
  char ssid[kSsidMax + 1]{};
  char password[kSecretMax + 1]{};
  char token[kSecretMax + 1]{};
  bool valid = false;
};

Preferences preferences;
WebServer server(80);
NetworkCredentials credentials{};
ewok_runtime_t controlRuntime{};
ewok_runtime_config_t runtimeConfig{};
ewok_oled_frame_t expressionFrame{};
ewok_expression_t expression = EWOK_EXPRESSION_HAPPY;
bool expressionFrameReady = false;
bool serverStarted = false;
uint32_t authRejected = 0;

void loadCredentials() {
  const size_t ssid = preferences.getString("ssid", credentials.ssid,
                                            sizeof(credentials.ssid));
  const size_t password = preferences.getString("pass", credentials.password,
                                                sizeof(credentials.password));
  const size_t token = preferences.getString("token", credentials.token,
                                             sizeof(credentials.token));
  credentials.valid = ssid > 0 && password >= 12 && token >= 32;
}

bool saveCredentials(const String& ssid, const String& password, const String& token) {
  if (ssid.isEmpty() || ssid.length() > kSsidMax || password.length() < 12 ||
      password.length() > kSecretMax || token.length() < 32 ||
      token.length() > kSecretMax || ssid.indexOf(' ') >= 0 ||
      password.indexOf(' ') >= 0 || token.indexOf(' ') >= 0) return false;
  if (preferences.putString("ssid", ssid) == 0 ||
      preferences.putString("pass", password) == 0 ||
      preferences.putString("token", token) == 0) return false;
  ssid.toCharArray(credentials.ssid, sizeof(credentials.ssid));
  password.toCharArray(credentials.password, sizeof(credentials.password));
  token.toCharArray(credentials.token, sizeof(credentials.token));
  credentials.valid = true;
  return true;
}

void provisionOverUsb() {
  Serial.println("EWOK Mini V3 development firmware; no motion outputs enabled.");
  Serial.println("USB: SETAP <ssid> <wpa2-password-12..63> <token-32..63>");
  Serial.println("USB: ERASEAP");
  const uint32_t start = millis();
  while (!credentials.valid && millis() - start < 30000u) {
    if (!Serial.available()) { delay(10); continue; }
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line == "ERASEAP") {
      preferences.clear();
      Serial.println("Provisioning erased.");
      continue;
    }
    if (!line.startsWith("SETAP ")) {
      Serial.println("Rejected; provision over local USB only.");
      continue;
    }
    line.remove(0, 6);
    const int first = line.indexOf(' ');
    const int second = first < 0 ? -1 : line.indexOf(' ', first + 1);
    const bool ok = first > 0 && second > first + 1 &&
        saveCredentials(line.substring(0, first),
                        line.substring(first + 1, second), line.substring(second + 1));
    Serial.println(ok ? "Provisioned to NVS; input not echoed." : "Rejected; verify lengths.");
  }
}

bool requireAuth() {
  if (credentials.valid && server.authenticate("ewok", credentials.token)) return true;
  ++authRejected;
  server.requestAuthentication(BASIC_AUTH, "EWOK Mini local",
                               "Token is provisioned locally over USB serial");
  return false;
}

void sendJson(int status, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(status, "application/json", body);
}

void handleStatus() {
  if (!requireAuth()) return;
  String body = R"({"variant":"mini-v3","controller":"ESP32","cad_integrated":false)";
  body += R"(,"manifest_available":false,"runtime_ready":)";
  body += controlRuntime.ready ? "true" : "false";
  body += R"(,"calibration_valid":false,"physical_outputs_enabled":false)";
  body += R"(,"oled_controller_configured":false,"expression_buffer_ready":)";
  body += expressionFrameReady ? "true" : "false";
  body += R"(,"auth_rejected":)" + String(authRejected) + "}";
  sendJson(200, body);
}

void handleExpression() {
  if (!requireAuth()) return;
  if (server.arg("plain").length() != 1) {
    sendJson(400, R"({"error":"expression-id-required"})");
    return;
  }
  const int id = static_cast<uint8_t>(server.arg("plain")[0]);
  if (id < EWOK_EXPRESSION_NORMAL || id >= EWOK_EXPRESSION_COUNT ||
      !ewok_expression_render(&expressionFrame, static_cast<ewok_expression_t>(id), 0)) {
    sendJson(400, R"({"error":"unknown-expression"})");
    return;
  }
  expression = static_cast<ewok_expression_t>(id);
  expressionFrameReady = true;
  sendJson(202, R"({"rendered_in_ram":true,"oled_bus_written":false})");
}

void handleMotion() {
  if (!requireAuth()) return;
  sendJson(423, R"({"error":"mini-in-development","physical_outputs_enabled":false})");
}

void handleRoot() {
  if (!requireAuth()) return;
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8",
      F("<!doctype html><html lang='es'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>EWOK Mini V3</title><style>body{font:16px system-ui;max-width:620px;margin:32px auto;padding:0 18px;background:#f7f4ef;color:#302923}.card{padding:22px;border:1px solid #e1d5c8;border-radius:20px;background:white}small{color:#6e6258}</style><main><h1>EWOK Mini · V3</h1><section class='card'><b>Firmware en desarrollo</b><p>Controlador ESP32 único. El CAD y su manifiesto todavía no están integrados.</p><p>El runtime, la calibración, PWM y el bus OLED físico permanecen bloqueados.</p><small>Este sitio local solo informa estado. No emite movimiento.</small></section></main></html>"));
}
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(1000);
  preferences.begin("ewok-mini", false);
  loadCredentials();
  if (!credentials.valid) provisionOverUsb();

  /* Empty calibration and dynamics are intentional. The shared runtime fails closed. */
  (void)ewok_runtime_init(&controlRuntime, &runtimeConfig);
  (void)ewok_expression_render(&expressionFrame, expression, 0);
  expressionFrameReady = true;

  if (!credentials.valid) {
    Serial.println("No valid local credentials; Mini stays offline and motion locked.");
    return;
  }
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(credentials.ssid, credentials.password, 1, false, 1)) {
    Serial.println("AP failed; Mini remains offline and motion locked.");
    return;
  }
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/expression", HTTP_POST, handleExpression);
  server.on("/api/motion", HTTP_POST, handleMotion);
  server.onNotFound([] { sendJson(404, R"({"error":"not-found"})"); });
  server.begin();
  serverStarted = true;
  Serial.printf("EWOK Mini local status: http://%s/\n", WiFi.softAPIP().toString().c_str());
  Serial.println("PWM and I2C are not initialized. Remote motion is hard-disabled.");
}

void loop() {
  if (serverStarted) server.handleClient();
  /* Never call runtime tick or a board output API until a reviewed pin/HAL,
   * persistent calibration, power validation and safety integration exist. */
  delay(2);
}
