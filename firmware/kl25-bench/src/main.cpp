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
constexpr size_t kConsoleByteBudget = 16;
constexpr size_t kAuxByteBudget = 8;
constexpr size_t kConsoleTxCapacity = 512;
constexpr size_t kI2cPayloadBudget = 8;

/* OpenSDA VCOM on this Mbed target is PTA2 TX / PTA1 RX (UART0).
 * Production UART1 pins PTE0/PTE1 remain free for the isolated wire test. */
UnbufferedSerial console(PTA2, PTA1, 115200);
UnbufferedSerial uart1(PTE0, PTE1, 115200);
I2C oledBus(PTC11, PTC10);  // Mbed constructor order: SDA, SCL.
PwmOut servoSignal(PTE29);  // J10-9, TPM0_CH2; single SG90 only.
Timer uptime;

char line[kLineCapacity]{};
size_t lineLength = 0;
char consoleTx[kConsoleTxCapacity]{};
size_t consoleTxHead = 0;
size_t consoleTxCount = 0;
bool limitsValid = false;
bool limitsAttested = false;
uint32_t pulseMinUs = 0;
uint32_t pulseMaxUs = 0;
bool armed = false;
bool pwmActive = false;
bool rampActive = false;
bool oledSessionReady = false;
uint8_t oledAddress7 = 0;
bool i2cScanActive = false;
uint8_t i2cScanAddress = 0x08;
bool i2cScanFound = false;
enum class AuxTest : uint8_t { None, Uart, Oled };
AuxTest auxTest = AuxTest::None;
bool uartTestActive = false;
size_t uartTxIndex = 0;
size_t uartRxIndex = 0;
uint32_t uartTestStartedMs = 0;
bool oledDrawActive = false;
bool i2cTransferBusy = false;
uint8_t oledPage = 0;
uint8_t oledColumn = 0;
uint32_t pulseCurrentUs = 0;
uint32_t rampTargetUs = 0;
uint32_t lastRampStepMs = 0;
uint32_t rampStartedMs = 0;
uint32_t armedStartedMs = 0;
uint32_t stopGeneration = 0;

void poll_console();

void print(const char* message) {
  if (message == nullptr) return;
  for (size_t i = 0; message[i] != '\0'; ++i) {
    if (consoleTxCount == kConsoleTxCapacity) break;
    const size_t tail = (consoleTxHead + consoleTxCount) % kConsoleTxCapacity;
    consoleTx[tail] = message[i];
    ++consoleTxCount;
  }
}

void console_tx_tick() {
  size_t budget = kConsoleByteBudget;
  while (budget > 0u && consoleTxCount > 0u && console.writable()) {
    const char byte = consoleTx[consoleTxHead];
    if (console.write(&byte, 1u) != 1) return;
    consoleTxHead = (consoleTxHead + 1u) % kConsoleTxCapacity;
    --consoleTxCount;
    --budget;
  }
}

void print_u32(uint32_t value) {
  char digits[11]{};
  size_t count = 0;
  do {
    digits[count++] = static_cast<char>('0' + (value % 10u));
    value /= 10u;
  } while (value != 0u && count < sizeof(digits));
  while (count > 0u) {
    const char digit = digits[--count];
    if (consoleTxCount == kConsoleTxCapacity) break;
    const size_t tail = (consoleTxHead + consoleTxCount) % kConsoleTxCapacity;
    consoleTx[tail] = digit;
    ++consoleTxCount;
  }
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
  /* Disable the electrical signal before touching diagnostics or state. */
  servoSignal.write(0.0f);
  rampActive = false;
  armed = false;
  pwmActive = false;
  pulseCurrentUs = 0u;
  rampTargetUs = 0u;
  lastRampStepMs = 0u;
  rampStartedMs = 0u;
  armedStartedMs = 0u;
  ++stopGeneration;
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
  return limitsValid && limitsAttested && value >= pulseMinUs &&
         value <= pulseMaxUs && pulseMinUs > 0u && pulseMinUs < pulseMaxUs &&
         pulseMaxUs < kFrameUs;
}

bool set_signal(uint32_t pulseUs) {
  if (!in_limits(pulseUs)) return false;
  servoSignal.pulsewidth_us(pulseUs);
  pulseCurrentUs = pulseUs;
  pwmActive = true;
  return true;
}

bool send_oled_command(uint8_t address7, const uint8_t* data, size_t length) {
  if (data == nullptr) return false;
  const uint32_t generation = stopGeneration;
  size_t offset = 0u;
  i2cTransferBusy = true;
  do {
    poll_console();
    if (generation != stopGeneration) {
      i2cTransferBusy = false;
      return false;
    }
    const size_t count = length - offset > kI2cPayloadBudget
                             ? kI2cPayloadBudget
                             : length - offset;
    oledBus.start();
    bool ok = oledBus.write(static_cast<int>(address7 << 1)) == 1;
    ok = ok && oledBus.write(0x00) == 1;
    for (size_t i = 0; ok && i < count; ++i)
      ok = oledBus.write(data[offset + i]) == 1;
    oledBus.stop();
    if (!ok) {
      i2cTransferBusy = false;
      return false;
    }
    offset += count;
  } while (offset < length);
  i2cTransferBusy = false;
  return generation == stopGeneration;
}

bool send_oled_data(uint8_t address7, const uint8_t* data, size_t length) {
  if (data == nullptr) return false;
  const uint32_t generation = stopGeneration;
  size_t offset = 0u;
  i2cTransferBusy = true;
  do {
    poll_console();
    if (generation != stopGeneration) {
      i2cTransferBusy = false;
      return false;
    }
    const size_t count = length - offset > kI2cPayloadBudget
                             ? kI2cPayloadBudget
                             : length - offset;
    oledBus.start();
    bool ok = oledBus.write(static_cast<int>(address7 << 1)) == 1;
    ok = ok && oledBus.write(0x40) == 1;
    for (size_t i = 0; ok && i < count; ++i)
      ok = oledBus.write(data[offset + i]) == 1;
    oledBus.stop();
    if (!ok) {
      i2cTransferBusy = false;
      return false;
    }
    offset += count;
  } while (offset < length);
  i2cTransferBusy = false;
  return generation == stopGeneration;
}

bool i2c_ack(uint8_t address7) {
  oledBus.start();
  const int ack = oledBus.write(static_cast<int>(address7 << 1));
  oledBus.stop();
  return ack == 1;
}

void scan_i2c() {
  if (armed || pwmActive || rampActive || auxTest != AuxTest::None ||
      i2cScanActive) {
    print("NACK: I2C test requires DISARMED and PWM off\r\n");
    return;
  }
  print("I2C1 scan started; one address per loop, PTC11/SDA J1-15, PTC10/SCL J1-13\r\n");
  i2cScanAddress = 0x08;
  i2cScanFound = false;
  i2cScanActive = true;
}

void i2c_scan_tick() {
  if (!i2cScanActive || armed || pwmActive) return;
  if (i2c_ack(i2cScanAddress)) {
    constexpr char hex[] = "0123456789ABCDEF";
    char message[] = "ACK 0x00\r\n";
    message[6] = hex[i2cScanAddress >> 4];
    message[7] = hex[i2cScanAddress & 0x0Fu];
    print(message);
    i2cScanFound = true;
  }
  if (i2cScanAddress == 0x77u) {
    i2cScanActive = false;
    print(i2cScanFound ? "I2C1 scan complete\r\n"
                       : "I2C1 scan complete; none detected\r\n");
    return;
  }
  ++i2cScanAddress;
}

void oled_ssd1306_test(uint8_t address7) {
  if (armed || pwmActive || rampActive || auxTest != AuxTest::None ||
      i2cScanActive || oledDrawActive) {
    print("NACK: OLED test requires DISARMED and PWM off\r\n");
    return;
  }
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
  oledAddress7 = address7;
  oledPage = 0u;
  oledColumn = 0u;
  oledDrawActive = true;
  print("OLED init sent; checkerboard drawing asynchronously; PWM must remain off\r\n");
}

void oled_draw_tick() {
  if (!oledDrawActive || armed || pwmActive) return;
  uint8_t checker[32]{};
  const size_t stripe = oledColumn / sizeof(checker);
  for (size_t i = 0; i < sizeof(checker); ++i)
    checker[i] = ((oledPage + stripe) & 1u) ? 0x55u : 0xAAu;
  const uint8_t window[] = {0x21, oledColumn,
                            static_cast<uint8_t>(oledColumn + sizeof(checker) - 1u),
                            0x22, oledPage, oledPage};
  if (!send_oled_command(oledAddress7, window, sizeof(window)) ||
      !send_oled_data(oledAddress7, checker, sizeof(checker))) {
    oledDrawActive = false;
    print("OLED: I2C NACK while drawing checkerboard\r\n");
    return;
  }
  oledColumn = static_cast<uint8_t>(oledColumn + sizeof(checker));
  if (oledColumn >= 128u) {
    oledColumn = 0u;
    ++oledPage;
  }
  if (oledPage >= 8u) {
    oledDrawActive = false;
    oledSessionReady = true;
    print("OLED checkerboard complete; DISPLAY OFF before disconnecting\r\n");
  }
}

void test_uart1() {
  if (armed || pwmActive || rampActive || auxTest != AuxTest::None ||
      i2cScanActive || oledDrawActive) {
    print("NACK: UART test requires DISARMED and PWM off\r\n");
    return;
  }
  print("UART1 loopback started; connect J2-18 TX(PTE0) to J2-20 RX(PTE1)\r\n");
  uartTxIndex = 0u;
  uartRxIndex = 0u;
  uartTestStartedMs = static_cast<uint32_t>(uptime.read_ms());
  uartTestActive = true;
  auxTest = AuxTest::Uart;
}

void uart_test_tick(uint32_t nowMs) {
  static const char probe[] = "EWOK-UART-LOOPBACK\r\n";
  if (!uartTestActive || armed || pwmActive) return;
  size_t budget = kAuxByteBudget;
  while (budget > 0u && uartTxIndex < sizeof(probe) - 1u && uart1.writable()) {
    if (uart1.write(&probe[uartTxIndex], 1u) != 1) break;
    ++uartTxIndex;
    --budget;
  }
  while (budget > 0u && uart1.readable()) {
    char byte = 0;
    if (uart1.read(&byte, 1u) != 1) break;
    if (uartRxIndex < uartTxIndex && byte == probe[uartRxIndex]) ++uartRxIndex;
    else uartRxIndex = 0u;
    --budget;
  }
  if (uartRxIndex == sizeof(probe) - 1u) {
    uartTestActive = false;
    auxTest = AuxTest::None;
    print("UART1 PASS (loopback observed)\r\n");
  } else if (nowMs - uartTestStartedMs >= 100u) {
    uartTestActive = false;
    auxTest = AuxTest::None;
    print("UART1 FAIL/no loopback; no remote protocol tested\r\n");
  }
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
    print("Commands: HELP STATUS LIMITS <min_us> <max_us> <model>@<datasheet_ref> CONFIRMED ARM <start_us> RAMP <target_us> STOP\r\n");
    print("          UART TEST I2C SCAN OLED SSD1306 <addr7> DISPLAY OFF\r\n");
    print("LIMITS attests exact servo documentation plus unloaded local calibration; values are RAM-only; no defaults.\r\n");
  } else if (std::strcmp(command, "STATUS") == 0) {
    print_status();
  } else if (std::strcmp(command, "STOP") == 0 || std::strcmp(command, "DISARM") == 0) {
    stop_outputs("local request");
  } else if (std::strcmp(command, "LIMITS") == 0) {
    uint32_t low = 0, high = 0;
    char* lowText = next_token(&context);
    char* highText = next_token(&context);
    char* provenance = next_token(&context);
    char* confirmation = next_token(&context);
    char* extra = next_token(&context);
    const char* separator = provenance == nullptr ? nullptr : std::strchr(provenance, '@');
    const bool provenanceValid = provenance != nullptr && separator != provenance &&
                                separator != nullptr && separator[1] != '\0';
    /* A LIMITS attempt starts a fresh operator calibration transaction. A
     * malformed replacement must not leave older bounds armable. */
    limitsValid = false;
    limitsAttested = false;
    if (armed || pwmActive || rampActive || auxTest != AuxTest::None ||
        i2cScanActive || oledDrawActive || extra != nullptr ||
        !provenanceValid || confirmation == nullptr ||
        std::strcmp(confirmation, "CONFIRMED") != 0 ||
        !parse_u32(lowText, &low) || !parse_u32(highText, &high) ||
        low == 0u || high >= kFrameUs || low >= high) {
      print("NACK: LIMITS <min_us> <max_us> <model>@<datasheet_ref> CONFIRMED; DISARMED, 0<min<max<20000\r\n");
      return;
    }
    pulseMinUs = low;
    pulseMaxUs = high;
    limitsValid = true;
    limitsAttested = true;
    print("Limits accepted in RAM by operator attestation; use exact servo documentation and unloaded local calibration\r\n");
  } else if (std::strcmp(command, "ARM") == 0) {
    uint32_t startUs = 0;
    char* startText = next_token(&context);
    char* extra = next_token(&context);
    if (armed || pwmActive || rampActive || auxTest != AuxTest::None ||
        i2cScanActive || oledDrawActive) {
      print("NACK: already active; STOP/DISARM and finish isolated tests before ARM\r\n");
      return;
    }
    if (!limitsValid || !limitsAttested || extra != nullptr ||
        !parse_u32(startText, &startUs) || !in_limits(startUs)) {
      print("NACK: enter LIMITS then ARM <start_us> within those limits\r\n");
      return;
    }
    /* This first pulse can move the servo immediately. The bench procedure
     * requires horn/linkage removed and servo power switched only afterward. */
    /* A fresh local arm starts without any trajectory/reference inherited
     * from a previous session. */
    rampActive = false;
    rampTargetUs = 0u;
    pulseCurrentUs = 0u;
    lastRampStepMs = 0u;
    rampStartedMs = 0u;
    armedStartedMs = static_cast<uint32_t>(uptime.read_ms());
    armed = true;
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
    if (next_token(&context) != nullptr) {
      print("NACK: OLED SSD1306 <addr7> only\r\n");
      return;
    }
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
  size_t budget = kConsoleByteBudget;
  while (budget > 0u && console.readable()) {
    char byte = 0;
    if (console.read(&byte, 1) != 1) break;
    --budget;
    if (byte == '\r' || byte == '\n') {
      if (lineLength != 0u) {
        line[lineLength] = '\0';
        if (!i2cTransferBusy) handle_line(line);
        lineLength = 0u;
      }
    } else if (byte == 0x08 || byte == 0x7F) {
      if (lineLength != 0u) --lineLength;
    } else if (lineLength + 1u < sizeof(line)) {
      line[lineLength++] = byte;
      /* STOP/DISARM are acted on as soon as the complete token arrives; the
       * newline is optional so buffered trailing input cannot delay shutdown. */
      if ((lineLength == 4u && std::memcmp(line, "STOP", 4u) == 0) ||
          (lineLength == 6u && std::memcmp(line, "DISARM", 6u) == 0)) {
        lineLength = 0u;
        stop_outputs("local priority request");
      }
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
  console.set_blocking(false);
  uart1.set_blocking(false);
  oledBus.frequency(100000);
  uptime.start();
  watchdog_start();
  print("EWOK KL25 LOCAL BENCH — DISARMED; no Wi-Fi; one PWM output; no calibration defaults\r\n");
  print("Disconnect servo power before wiring/flashing. Type HELP.\r\n");

  for (;;) {
    poll_console();
    const uint32_t nowMs = static_cast<uint32_t>(uptime.read_ms());
    i2c_scan_tick();
    oled_draw_tick();
    uart_test_tick(nowMs);
    ramp_tick(nowMs);
    console_tx_tick();
    watchdog_kick();
    ThisThread::sleep_for(std::chrono::milliseconds(kTickMs));
  }
}
