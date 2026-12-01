#include "oled_ssd1306.hpp"

#include <cstdlib>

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

void EwokOledSsd1306::pixel(int x, int y, bool on) {
  if (x < 0 || x >= 128 || y < 0 || y >= 64) return;
  const size_t index = static_cast<size_t>(x + (y / 8) * 128);
  const uint8_t mask = static_cast<uint8_t>(1u << (y & 7));
  if (on)
    framebuffer_[index] |= mask;
  else
    framebuffer_[index] &= static_cast<uint8_t>(~mask);
}

void EwokOledSsd1306::rect(int x, int y, int width, int height, bool on) {
  for (int py = y; py < y + height; ++py)
    for (int px = x; px < x + width; ++px) pixel(px, py, on);
}

void EwokOledSsd1306::line(int x0, int y0, int x1, int y1, bool on) {
  const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int error = dx + dy;
  for (;;) {
    pixel(x0, y0, on);
    if (x0 == x1 && y0 == y1) break;
    const int twice = 2 * error;
    if (twice >= dy) { error += dy; x0 += sx; }
    if (twice <= dx) { error += dx; y0 += sy; }
  }
}

bool EwokOledSsd1306::renderExpression(uint8_t expression, int8_t gazeX) {
  if (!ready_ || expression > 9) return false;
  framebuffer_.fill(0);
  const int gaze = gazeX < -8 ? -8 : (gazeX > 8 ? 8 : gazeX);
  const int eyeY = expression == 6 || expression == 7 ? 34 : 27;
  const int eyeHeight = expression == 6 || expression == 7 ? 3 : 17;
  const int eyeWidth = expression == 5 ? 18 : 22;
  rect(31 + gaze, eyeY, eyeWidth, eyeHeight);
  rect(75 + gaze, eyeY, eyeWidth, eyeHeight);
  if (expression == 1) {  // happy
    line(50, 45, 64, 52); line(64, 52, 78, 45);
  } else if (expression == 2) {  // sad
    line(50, 52, 64, 45); line(64, 45, 78, 52);
  } else if (expression == 3) {  // angry brows
    line(30, 18, 52, 23); line(76, 23, 98, 18); rect(58, 45, 12, 3);
  } else if (expression == 4) {  // curious
    rect(59, 47, 9, 5); rect(91, 22, 3, 3);
  } else if (expression == 5) {  // surprised
    rect(59, 45, 11, 11);
  } else if (expression == 6) {  // sleepy
    line(48, 47, 64, 47); line(64, 47, 80, 47);
  } else if (expression == 7) {  // blink
    rect(31 + gaze, 34, 22, 3); rect(75 + gaze, 34, 22, 3);
  } else {
    line(54, 49, 74, 49);
  }
  return flush();
}

bool EwokOledSsd1306::clear() {
  framebuffer_.fill(0);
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
        packet[i + 1] = static_cast<char>(framebuffer_[page * 128 + start + i]);
      if (bus_.write(address_, packet, sizeof(packet)) != 0) return false;
    }
  }
  return true;
}
