#pragma once

#include "mbed.h"

#include <array>
#include <cstdint>

/* Optional SSD1306 128x64 I2C renderer. The board/display controller and 7-bit
 * address must be identified before calling begin(); the generic OLED spec
 * alone does not establish either value. */
class EwokOledSsd1306 {
 public:
  explicit EwokOledSsd1306(I2C& bus) : bus_(bus) {}
  bool begin(uint8_t address7Bit);
  bool renderExpression(uint8_t expression, int8_t gazeX = 0);
  bool clear();

 private:
  bool command(uint8_t value);
  bool flush();
  void pixel(int x, int y, bool on = true);
  void rect(int x, int y, int width, int height, bool on = true);
  void line(int x0, int y0, int x1, int y1, bool on = true);
  I2C& bus_;
  std::array<uint8_t, 1024> framebuffer_{};
  uint8_t address_ = 0;
  bool ready_ = false;
};
