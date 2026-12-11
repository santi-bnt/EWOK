#include "oled_ssd1306.hpp"

#include <cstring>

bool EwokOledSsd1306::command(uint8_t value) {
  char bytes[2] = {0x00, static_cast<char>(value)};
  return bus_.write(address_, bytes, sizeof(bytes)) == 0;
}

bool EwokOledSsd1306::begin(uint8_t address7Bit) {
  if (address7Bit > 0x7f) return false;
  address_ = static_cast<uint8_t>(address7Bit << 1);
  ready_ = true;
  const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
                         0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
                         0x81, 0x7F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6,
                         0x2E, 0xAF};
  for (uint8_t value : init) {
    if (!command(value)) {
      ready_ = false;
      return false;
    }
  }
  return clear();
}

bool EwokOledSsd1306::renderExpression(uint8_t expression, int8_t gazeX) {
  if (!ready_ || !ewok_expression_render(&framebuffer_,
          static_cast<ewok_expression_t>(expression), gazeX)) return false;
  return flush();
}

bool EwokOledSsd1306::clear() {
  std::memset(&framebuffer_, 0, sizeof(framebuffer_));
  return ready_ && flush();
}

bool EwokOledSsd1306::flush() {
  if (!ready_) return false;
  char packet[17];
  packet[0] = 0x40;
  for (uint8_t page = 0; page < 8; ++page) {
    if (!command(static_cast<uint8_t>(0xB0 | page)) || !command(0x00) || !command(0x10))
      return false;
    for (uint8_t start = 0; start < 128; start += 16) {
      for (uint8_t i = 0; i < 16; ++i)
        packet[i + 1] = static_cast<char>(framebuffer_.pages[page * 128 + start + i]);
      if (bus_.write(address_, packet, sizeof(packet)) != 0) return false;
    }
  }
  return true;
}
