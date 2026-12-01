#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "../ewok_bridge.h"

#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t kUartBaud = 115200;
// Default generic ESP32 DevKit mapping. Confirm the exact ESP32 module/board
// pinout and voltage levels before physical wiring.
constexpr int kUartRxPin = 16;
constexpr int kUartTxPin = 17;
constexpr size_t kSsidMax = 32;
constexpr size_t kPasswordMax = 63;
constexpr size_t kTokenMax = 63;
constexpr size_t kEventCapacity = 8;

struct Credentials {
  char ssid[kSsidMax + 1]{};
  char password[kPasswordMax + 1]{};
  char token[kTokenMax + 1]{};
  bool valid = false;
};
struct Event {
  uint8_t type;
  uint16_t sequence;
  uint64_t sessionId;
  uint16_t length;
};

Preferences preferences;
WebServer server(80);
HardwareSerial controllerUart(2);
Credentials credentials;
ewok_bridge_t bridge{};
Event events[kEventCapacity]{};
size_t eventHead = 0;
size_t eventCount = 0;
bool authenticatedRequest = false;
bool serverStarted = false;
bool hadApClient = false;
uint32_t malformedFrames = 0;
uint32_t httpAuthRejected = 0;

bool uartWrite(void*, const uint8_t* data, size_t length) {
  return data != nullptr && length > 0 && length <= EWOK_MAX_FRAME_SIZE &&
         controllerUart.write(data, length) == length;
}
bool authorizePeer(void*, const char* peer) {
  return authenticatedRequest && peer != nullptr &&
         std::strcmp(peer, "local-ap-client") == 0;
}
void publishFrame(void*, const char*, const ewok_frame_t* frame) {
  if (frame == nullptr || frame->length > EWOK_MAX_PAYLOAD) return;
  const size_t index = (eventHead + eventCount) % kEventCapacity;
  events[index] = {frame->type, frame->sequence, frame->session_id, frame->length};
  if (eventCount < kEventCapacity) ++eventCount;
  else eventHead = (eventHead + 1) % kEventCapacity;
}
void stateChanged(void*, ewok_bridge_state_t) {}

bool requireAuth() {
  if (credentials.valid && server.authenticate("ewok", credentials.token)) return true;
  ++httpAuthRejected;
  server.requestAuthentication(BASIC_AUTH, "EWOK local bridge",
                              "Token is provisioned locally over USB serial");
  return false;
}
bool storeCredentials(const String& ssid, const String& password, const String& token) {
  if (ssid.length() < 1 || ssid.length() > kSsidMax || password.length() < 12 ||
      password.length() > kPasswordMax || token.length() < 32 || token.length() > kTokenMax ||
      ssid.indexOf(' ') >= 0 || password.indexOf(' ') >= 0 || token.indexOf(' ') >= 0)
    return false;
  if (preferences.putString("ssid", ssid) == 0 ||
      preferences.putString("pass", password) == 0 ||
      preferences.putString("token", token) == 0) return false;
  ssid.toCharArray(credentials.ssid, sizeof(credentials.ssid));
  password.toCharArray(credentials.password, sizeof(credentials.password));
  token.toCharArray(credentials.token, sizeof(credentials.token));
  credentials.valid = true;
  return true;
}
void loadCredentials() {
  const size_t a = preferences.getString("ssid", credentials.ssid, sizeof(credentials.ssid));
  const size_t b = preferences.getString("pass", credentials.password,
                                         sizeof(credentials.password));
  const size_t c = preferences.getString("token", credentials.token,
                                         sizeof(credentials.token));
  credentials.valid = a > 0 && b >= 12 && c >= 32;
}
void serialProvisioning() {
  Serial.println("EWOK bridge offline; no default network credentials.");
  Serial.println("USB: SETAP <ssid> <wpa2-password-12..63> <token-32..63>");
  Serial.println("USB: ERASEAP");
  const uint32_t start = millis();
  while (!credentials.valid && millis() - start < 30000) {
    if (!Serial.available()) { delay(10); continue; }
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line == "ERASEAP") { preferences.clear(); Serial.println("Provisioning erased."); continue; }
    if (!line.startsWith("SETAP ")) { Serial.println("Rejected; provision over local USB only."); continue; }
    line.remove(0, 6);
    const int first = line.indexOf(' ');
    const int second = first < 0 ? -1 : line.indexOf(' ', first + 1);
    const bool ok = first > 0 && second > first + 1 &&
                    storeCredentials(line.substring(0, first),
                                     line.substring(first + 1, second),
                                     line.substring(second + 1));
    Serial.println(ok ? "Provisioned to NVS; input not echoed." : "Rejected; verify lengths.");
  }
}
void json(int code, const String& text) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(code, "application/json", text);
}
String page() {
  return F("<!doctype html><html lang='es'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><meta name='color-scheme' content='light dark'><title>EWOK local</title><style>:root{font:16px system-ui;color:#302923;background:#f7f4ef}body{max-width:680px;margin:36px auto;padding:0 16px}.card{background:white;border:1px solid #e1d5c8;border-radius:20px;padding:22px;margin:14px 0}small{color:#6e6258}.pill{background:#f2ebe3;padding:8px 12px;border-radius:99px}button{padding:12px 16px;margin:8px 5px 0 0;border:0;border-radius:12px;background:#b86e4b;color:white;font-weight:650}.stop{background:#a9342d}.warning{color:#93563a}@media(prefers-color-scheme:dark){:root{color:#e7ded3;background:#1f1a17}.card{background:#2a2420;border-color:#4a4038}small{color:#c6b9ac}}</style><main><h1>EWOK</h1><small>Puente local · estado reportado, sin estimaciones físicas</small><section class='card'><span class='pill'>AP LOCAL · AUTENTICACIÓN REQUERIDA</span><p id='state'>Consultando estado…</p><p id='session'></p><p class='warning'>Movimiento remoto bloqueado en este firmware. Calibración física no validada.</p><button class='stop' onclick='emergency(1)'>STOP</button><button onclick='emergency(2)'>DISARM</button></section><section class='card'><b>Seguridad</b><p><small>STOP y DISARM son solicitudes lógicas. No cortan energía física del servo. Están disponibles aunque la sesión KL25 aún no se conozca.</small></p></section></main><script>let s;async function read(){try{let r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw 0;s=await r.json();document.querySelector('#state').textContent='ESP32 AP activo · KL25: '+(s.kl25_session_known?'sesión detectada':'sin sesión detectada')+' · UART '+(s.uart_ready?'activa':'no lista');document.querySelector('#session').textContent=s.session_id?'Época KL25 '+s.session_id:'Sin sesión KL25; STOP/DISARM siguen disponibles'}catch{document.querySelector('#state').textContent='Sin estado autenticado del controlador'}}async function emergency(op){let n=(Number(sessionStorage.seq||0)+1)&65535;sessionStorage.seq=String(n);let f=new Uint8Array(19),v=new DataView(f.buffer);f.set([165,90,2,16]);v.setBigUint64(4,s?.session_id?BigInt(s.session_id):0n,true);v.setUint16(12,n,true);v.setUint16(14,1,true);f[16]=op;let c=65535;for(let i=2;i<17;i++){c^=f[i]<<8;for(let j=0;j<8;j++)c=c&32768?(c<<1)^4129:c<<1;c&=65535}v.setUint16(17,c,true);try{let r=await fetch('/api/frame',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:f});document.querySelector('#state').textContent=r.ok?'Emergency request sent; awaiting controller acknowledgement':'The bridge rejected this request'}catch{document.querySelector('#state').textContent='UART forwarding failed'}}read();setInterval(read,2500)</script></html>");
}
void handleStatus() {
  if (!requireAuth()) return;
  char epoch[24]{};
  std::snprintf(epoch, sizeof(epoch), "%llu",
                static_cast<unsigned long long>(bridge.current_session_id));
  String body = R"({"wifi_ap":true,"uart_ready":)";
  body += bridge.uart_up ? "true" : "false";
  body += R"(,"kl25_session_known":)";
  body += bridge.session_known ? "true" : "false";
  body += R"(,"session_id":)";
  body += bridge.session_known ? String("\"") + epoch + "\"" : "null";
  body += R"(,"remote_motion_enabled":false,"calibration_valid":false)";
  body += R"(,"frames_forwarded":)" + String(bridge.forwarded_commands);
  body += R"(,"auth_rejected":)" + String(httpAuthRejected + bridge.rejected_auth);
  body += R"(,"crc_errors":)" + String(bridge.rejected_frames + malformedFrames);
  body += R"(,"uart_failures":)" + String(bridge.uart_failures) + "}";
  json(200, body);
}
void handleEvents() {
  if (!requireAuth()) return;
  String body = "[";
  for (size_t i = 0; i < eventCount; ++i) {
    const Event& e = events[(eventHead + i) % kEventCapacity];
    if (i) body += ',';
    body += R"({"type":)" + String(e.type) + R"(,"sequence":)" + String(e.sequence);
    body += R"(,"session_id":")" + String(static_cast<unsigned long long>(e.sessionId));
    body += R"(","payload_length":)" + String(e.length) + "}";
  }
  body += ']';
  eventHead = eventCount = 0;
  json(200, body);
}
void handleFrame() {
  if (!requireAuth()) return;
  const String& body = server.arg("plain");
  if (body.length() < EWOK_FRAME_OVERHEAD || body.length() > EWOK_MAX_FRAME_SIZE) {
    ++malformedFrames; json(400, R"({"error":"invalid-frame-length"})"); return;
  }
  ewok_parser_t parser{};
  ewok_frame_t frame{};
  ewok_parser_init(&parser);
  bool complete = false;
  for (size_t i = 0; i < body.length(); ++i) {
    if (ewok_parser_feed(&parser, static_cast<uint8_t>(body[i]), &frame)) {
      if (complete || i + 1 != body.length()) {
        ++malformedFrames; json(400, R"({"error":"one-frame-required"})"); return;
      }
      complete = true;
    }
  }
  if (!complete || frame.type != EWOK_MSG_COMMAND || frame.length != 1 ||
      (frame.payload[0] != EWOK_OP_STOP && frame.payload[0] != EWOK_OP_DISARM)) {
    json(423, R"({"error":"remote-motion-disabled","allowed":["STOP","DISARM"]})");
    return;
  }
  authenticatedRequest = true;
  const ewok_bridge_result_t result = ewok_bridge_web_bytes(
      &bridge, "local-ap-client", reinterpret_cast<const uint8_t*>(body.c_str()), body.length());
  authenticatedRequest = false;
  if (result != EWOK_BRIDGE_OK) { json(503, R"({"error":"frame-not-forwarded"})"); return; }
  json(202, R"({"forwarded":true,"motion_enabled":false})");
}
void provisionOnSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line == "ERASEAP") {
    preferences.clear(); credentials = {}; WiFi.softAPdisconnect(true);
    Serial.println("Provisioning erased; reboot to setup again.");
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(1000);
  preferences.begin("ewok", false);
  loadCredentials();
  if (!credentials.valid) serialProvisioning();
  if (!credentials.valid) {
    Serial.println("No valid credentials. Offline, fail-closed.");
    return;
  }
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(credentials.ssid, credentials.password, 1, false, 1)) {
    Serial.println("AP failed. Offline, fail-closed.");
    return;
  }
  controllerUart.begin(kUartBaud, SERIAL_8N1, kUartRxPin, kUartTxPin);
  ewok_bridge_callbacks_t cb{};
  cb.authorize_peer = authorizePeer; cb.uart_write = uartWrite;
  cb.publish_frame = publishFrame; cb.state_changed = stateChanged;
  ewok_bridge_init(&bridge, &cb, nullptr);
  ewok_bridge_set_wifi(&bridge, true); ewok_bridge_set_uart(&bridge, true);
  server.on("/", HTTP_GET, [] { server.sendHeader("Cache-Control", "no-store"); server.send(200, "text/html; charset=utf-8", page()); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/events", HTTP_GET, handleEvents);
  server.on("/api/frame", HTTP_POST, handleFrame);
  server.onNotFound([] { json(404, R"({"error":"not-found"})"); });
  server.begin();
  serverStarted = true;
  Serial.printf("EWOK local AP: http://%s/\n", WiFi.softAPIP().toString().c_str());
  Serial.println("Remote movement is hard-disabled; no physical calibration is available.");
}
void loop() {
  provisionOnSerial();
  if (serverStarted) server.handleClient();
  const uint8_t connectedStations = WiFi.softAPgetStationNum();
  if (connectedStations > 0) {
    hadApClient = true;
    if (!bridge.wifi_up) ewok_bridge_set_wifi(&bridge, true);
  } else if (hadApClient) {
    hadApClient = false;
    ewok_bridge_set_wifi(&bridge, false);
  }
  while (controllerUart.available()) {
    const uint8_t byte = static_cast<uint8_t>(controllerUart.read());
    if (!bridge.uart_up) ewok_bridge_set_uart(&bridge, true);
    ewok_bridge_uart_bytes(&bridge, "local-ap-client", &byte, 1);
  }
}
