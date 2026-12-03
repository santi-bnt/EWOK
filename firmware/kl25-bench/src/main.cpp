#include "mbed.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {
constexpr uint32_t kFrameUs = 20000;
constexpr uint32_t kTickMs = 10;
constexpr uint32_t kRampStepUs = 1;
constexpr uint32_t kRampIntervalMs = 20;
constexpr uint32_t kRampMaxDurationMs = 30000;
constexpr uint32_t kArmMaxDurationMs = 30000;
constexpr size_t kLineCapacity = 96;

/* OpenSDA VCOM on this Mbed target is PTA2 TX / PTA1 RX (UART0).
 * Production UART1 pins PTE0/PTE1 remain free for the isolated wire test. */
UnbufferedSerial console(PTA2, PTA1, 115200);
UnbufferedSerial uart1(PTE0, PTE1, 115200);
I2C oledBus(PTC11, PTC10);  // Mbed constructor order: SDA, SCL.
PwmOut servoSignal(PTE29);  // J10-9, TPM0_CH2; single SG90 only.
Timer uptime;

char line[kLineCapacity]{};
size_t lineLength = 0;
bool limitsValid = false;
uint32_t pulseMinUs = 0;
uint32_t pulseMaxUs = 0;
bool armed = false;
bool pwmActive = false;
bool rampActive = false;
bool oledSessionReady = false;
uint8_t oledAddress7 = 0;
uint32_t pulseCurrentUs = 0;
uint32_t rampTargetUs = 0;
uint32_t lastRampStepMs = 0;
uint32_t rampStartedMs = 0;
uint32_t armedStartedMs = 0;

void print(const char* message) {
  console.write(message, std::strlen(message));
}

void print_u32(uint32_t value) {
  char digits[11]{};
  size_t count = 0;
  do {
    digits[count++] = static_cast<char>('0' + (value % 10u));
    value /= 10u;
  } while (value != 0u && count < sizeof(digits));
  while (count > 0u) console.write(&digits[--count], 1);
}

void print_status() {
  print("state=");
  print(armed ? "ARMED_LOCAL" : "DISARMED");
  print(" pwm=");
  print(pwmActive ? "active" : "off");
  print(" limits=");
  print(limitsValid ? "set_in_RAM" : "unset");
  print(" pulse_us=");
  print_u32(pulseCurrentUs);
  print("\r\n");
}

void stop_outputs(const char* reason) {
  rampActive = false;
  armed = false;
  pwmActive = false;
  servoSignal.write(0.0f);
  print("STOP: PWM disabled; ");
  print(reason);
  print("\r\n");
}

void watchdog_start() {
  /* KL25Z COP clocked by its 1 kHz LPO, COPT=3 (~8.2 s nominal). */
  SIM->COPC = SIM_COPC_COPCLKS_MASK | SIM_COPC_COPT(3);
}

void watchdog_kick() {
  SIM->SRVCOP = 0x55u;
  SIM->SRVCOP = 0xAAu;
}

bool parse_u32(const char* text, uint32_t* value) {
  if (text == nullptr || value == nullptr || *text == '\0') return false;
  char* end = nullptr;
  const unsigned long parsed = std::strtoul(text, &end, 10);
  if (*end != '\0' || parsed > 0xFFFFFFFFul) return false;
  *value = static_cast<uint32_t>(parsed);
  return true;
}

char* next_token(char** cursor) {
  if (cursor == nullptr || *cursor == nullptr) return nullptr;
  char* current = *cursor;
  while (*current == ' ' || *current == '\t') ++current;
  if (*current == '\0') {
    *cursor = current;
    return nullptr;
  }
  char* token = current;
  while (*current != '\0' && *current != ' ' && *current != '\t') ++current;
  if (*current != '\0') *current++ = '\0';
  *cursor = current;
  return token;
}

bool in_limits(uint32_t value) {
  return limitsValid && value >= pulseMinUs && value <= pulseMaxUs &&
         value > 0u && value < kFrameUs;
}

bool set_signal(uint32_t pulseUs) {
  if (!in_limits(pulseUs)) return false;
  servoSignal.pulsewidth_us(pulseUs);
  pulseCurrentUs = pulseUs;
  pwmActive = true;
  return true;
}

bool send_oled_command(uint8_t address7, const uint8_t* data, size_t length) {
  oledBus.start();
  bool ok = oledBus.write(static_cast<int>(address7 << 1)) == 1;
  ok = ok && oledBus.write(0x00) == 1;
  for (size_t i = 0; ok && i < length; ++i) ok = oledBus.write(data[i]) == 1;
  oledBus.stop();
  return ok;
}

bool send_oled_data(uint8_t address7, const uint8_t* data, size_t length) {
  oledBus.start();
  bool ok = oledBus.write(static_cast<int>(address7 << 1)) == 1;
  ok = ok && oledBus.write(0x40) == 1;
  for (size_t i = 0; ok && i < length; ++i) ok = oledBus.write(data[i]) == 1;
  oledBus.stop();
  return ok;
}

bool i2c_ack(uint8_t address7) {
  oledBus.start();
  const int ack = oledBus.write(static_cast<int>(address7 << 1));
  oledBus.stop();
  return ack == 1;
}

void scan_i2c() {
  print("I2C1 scan PTC11/SDA J1-15, PTC10/SCL J1-13: ");
  bool found = false;
  for (uint8_t address = 0x08; address <= 0x77; ++address) {
    if (i2c_ack(address)) {
      print("ACK 0x");
      constexpr char hex[] = "0123456789ABCDEF";
      char value[2] = {hex[address >> 4], hex[address & 0x0Fu]};
      console.write(value, sizeof(value));
      print(" ");
      found = true;
    }
  }
  print(found ? "\r\n" : "none detected\r\n");
}

void oled_ssd1306_test(uint8_t address7) {
  if (!i2c_ack(address7)) {
    print("OLED: no I2C ACK at supplied 7-bit address; no display command sent\r\n");
    return;
  }
  /* Explicit command only: operator must have identified an SSD1306-compatible
   * 128x64 display and supplied its observed 7-bit address. */
  const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00,
                          0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8,
                          0xDA, 0x12, 0x81, 0x7F, 0xD9, 0xF1, 0xDB,
                          0x40, 0xA4, 0xA6, 0xAF};
  if (!send_oled_command(address7, init, sizeof(init))) {
    print("OLED: I2C NACK during SSD1306 init; controller not verified\r\n");
    return;
  }
  const uint8_t window[] = {0x21, 0x00, 0x7F, 0x22, 0x00, 0x07};
  if (!send_oled_command(address7, window, sizeof(window))) {
    print("OLED: I2C NACK while setting SSD1306 test window\r\n");
    return;
  }
  uint8_t checker[32]{};
  for (size_t page = 0; page < 8; ++page) {
    for (size_t offset = 0; offset < 128; offset += sizeof(checker)) {
      for (size_t i = 0; i < sizeof(checker); ++i)
        checker[i] = ((page + offset / sizeof(checker)) & 1u) ? 0x55u : 0xAAu;
      if (!send_oled_data(address7, checker, sizeof(checker))) {
        print("OLED: I2C NACK while drawing checkerboard\r\n");
        return;
      }
    }
  }
  oledAddress7 = address7;
  oledSessionReady = true;
  print("OLED SSD1306 init sent; DISPLAY OFF before disconnecting\r\n");
}

void test_uart1() {
  print("UART1 loopback: connect J2-18 TX(PTE0) to J2-20 RX(PTE1), then type UART TEST\r\n");
  static const char probe[] = "EWOK-UART-LOOPBACK\r\n";
  uart1.set_blocking(false);
  while (uart1.readable()) {
    char discard;
    (void)uart1.read(&discard, 1);
  }
  (void)uart1.write(probe, sizeof(probe) - 1u);
  const uint32_t start = static_cast<uint32_t>(uptime.read_ms());
  size_t received = 0;
  while (static_cast<uint32_t>(uptime.read_ms()) - start < 100u &&
         received < sizeof(probe) - 1u) {
    if (uart1.readable()) {
      char byte;
      if (uart1.read(&byte, 1) == 1 && byte == probe[received]) ++received;
      else received = 0;
    }
  }
  print(received == sizeof(probe) - 1u ? "UART1 PASS (loopback observed)\r\n"
                                       : "UART1 FAIL/no loopback; no remote protocol tested\r\n");
  uart1.set_blocking(true);
}

void begin_ramp(uint32_t targetUs) {
  if (!armed || !pwmActive) {
    print("NACK: ARM <start_us> first; servo must be unloaded for initial pulse\r\n");
    return;
  }
  if (!in_limits(targetUs)) {
    print("NACK: target outside explicitly entered RAM limits\r\n");
    return;
  }
  rampTargetUs = targetUs;
  rampStartedMs = static_cast<uint32_t>(uptime.read_ms());
  lastRampStepMs = rampStartedMs;
  rampActive = true;
  print("RAMP started at 1 us per 20 ms; target is ordered, not measured\r\n");
}

void handle_line(char* input) {
  char* context = input;
  char* command = next_token(&context);
  if (command == nullptr) return;

  if (std::strcmp(command, "HELP") == 0) {
    print("Commands: HELP STATUS LIMITS <min_us> <max_us> ARM <start_us> RAMP <target_us> STOP\r\n");
    print("          UART TEST I2C SCAN OLED SSD1306 <addr7> DISPLAY OFF\r\n");
    print("Limits are operator-entered per unloaded servo; not stored; no defaults.\r\n");
  } else if (std::strcmp(command, "STATUS") == 0) {
    print_status();
  } else if (std::strcmp(command, "STOP") == 0 || std::strcmp(command, "DISARM") == 0) {
    stop_outputs("local request");
  } else if (std::strcmp(command, "LIMITS") == 0) {
    uint32_t low = 0, high = 0;
    char* lowText = next_token(&context);
    char* highText = next_token(&context);
    if (armed || !parse_u32(lowText, &low) || !parse_u32(highText, &high) ||
        low == 0u || high >= kFrameUs || low >= high) {
      print("NACK: LIMITS require DISARMED and 0 < min < max < 20000 us\r\n");
      return;
    }
    pulseMinUs = low;
    pulseMaxUs = high;
    limitsValid = true;
    print("Limits accepted in RAM only; operator must verify travel with horn removed\r\n");
  } else if (std::strcmp(command, "ARM") == 0) {
    uint32_t startUs = 0;
    char* startText = next_token(&context);
    if (!limitsValid || !parse_u32(startText, &startUs) || !in_limits(startUs)) {
      print("NACK: enter LIMITS then ARM <start_us> within those limits\r\n");
      return;
    }
    /* This first pulse can move the servo immediately. The bench procedure
     * requires horn/linkage removed and servo power switched only afterward. */
    armed = true;
    armedStartedMs = static_cast<uint32_t>(uptime.read_ms());
    if (!set_signal(startUs)) {
      stop_outputs("invalid start pulse");
      return;
    }
    print("ARMED_LOCAL; only this SG90; STOP disables PWM (not servo power)\r\n");
  } else if (std::strcmp(command, "RAMP") == 0) {
    uint32_t targetUs = 0;
    char* targetText = next_token(&context);
    if (!parse_u32(targetText, &targetUs)) {
      print("NACK: RAMP <target_us>\r\n");
      return;
    }
    begin_ramp(targetUs);
  } else if (std::strcmp(command, "UART") == 0) {
    char* sub = next_token(&context);
    if (sub != nullptr && std::strcmp(sub, "TEST") == 0) test_uart1();
    else print("NACK: UART TEST\r\n");
  } else if (std::strcmp(command, "I2C") == 0) {
    char* sub = next_token(&context);
    if (sub != nullptr && std::strcmp(sub, "SCAN") == 0) scan_i2c();
    else print("NACK: I2C SCAN\r\n");
  } else if (std::strcmp(command, "OLED") == 0) {
    char* sub = next_token(&context);
    char* addressText = next_token(&context);
    uint32_t address = 0;
    if (sub == nullptr || std::strcmp(sub, "SSD1306") != 0 || addressText == nullptr) {
      print("NACK: OLED SSD1306 <addr7> (only after controller identification)\r\n");
      return;
    }
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(addressText, &end, 0);
    if (*end != '\0' || parsed < 0x08u || parsed > 0x77u) {
      print("NACK: address must be an observed 7-bit value 0x08..0x77\r\n");
      return;
    }
    address = static_cast<uint32_t>(parsed);
    oled_ssd1306_test(static_cast<uint8_t>(address));
  } else if (std::strcmp(command, "DISPLAY") == 0) {
    char* sub = next_token(&context);
    if (sub != nullptr && std::strcmp(sub, "OFF") == 0 && oledSessionReady) {
      const uint8_t off = 0xAE;
      if (send_oled_command(oledAddress7, &off, 1u)) {
        oledSessionReady = false;
        print("OLED display disabled\r\n");
      } else print("OLED: NACK while disabling display\r\n");
    } else print("NACK: DISPLAY OFF requires successful OLED SSD1306 test first\r\n");
  } else {
    print("NACK: unknown command; type HELP\r\n");
  }
}

void poll_console() {
  while (console.readable()) {
    char byte = 0;
    if (console.read(&byte, 1) != 1) break;
    if (byte == '\r' || byte == '\n') {
      if (lineLength != 0u) {
        line[lineLength] = '\0';
        handle_line(line);
        lineLength = 0u;
      }
    } else if (byte == 0x08 || byte == 0x7F) {
      if (lineLength != 0u) --lineLength;
    } else if (lineLength + 1u < sizeof(line)) {
      line[lineLength++] = byte;
    } else {
      lineLength = 0u;
      print("NACK: line too long\r\n");
    }
  }
}

void ramp_tick(uint32_t nowMs) {
  if (armed && nowMs - armedStartedMs >= kArmMaxDurationMs) {
    stop_outputs("local arm duration limit");
    return;
  }
  if (!rampActive) return;
  if (nowMs - rampStartedMs >= kRampMaxDurationMs) {
    stop_outputs("ramp time limit");
    return;
  }
  if (nowMs - lastRampStepMs < kRampIntervalMs) return;
  lastRampStepMs = nowMs;
  if (pulseCurrentUs == rampTargetUs) {
    rampActive = false;
    stop_outputs("ramp complete; PWM off");
    return;
  }
  const uint32_t next = pulseCurrentUs < rampTargetUs
                            ? pulseCurrentUs + kRampStepUs
                            : pulseCurrentUs - kRampStepUs;
  if (!set_signal(next)) stop_outputs("range check failed");
}
}  // namespace

int main() {
  servoSignal.period_us(kFrameUs);
  servoSignal.write(0.0f);
  uart1.set_blocking(true);
  oledBus.frequency(100000);
  uptime.start();
  watchdog_start();
  print("EWOK KL25 LOCAL BENCH — DISARMED; no Wi-Fi; one PWM output; no calibration defaults\r\n");
  print("Disconnect servo power before wiring/flashing. Type HELP.\r\n");

  for (;;) {
    poll_console();
    ramp_tick(static_cast<uint32_t>(uptime.read_ms()));
    watchdog_kick();
    ThisThread::sleep_for(std::chrono::milliseconds(kTickMs));
  }
}
