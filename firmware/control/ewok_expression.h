#ifndef EWOK_EXPRESSION_H
#define EWOK_EXPRESSION_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EWOK_OLED_WIDTH 128u
#define EWOK_OLED_HEIGHT 64u
#define EWOK_OLED_FRAME_BYTES 1024u

typedef enum {
    EWOK_EXPRESSION_NORMAL = 0,
    EWOK_EXPRESSION_HAPPY = 1,
    EWOK_EXPRESSION_SAD = 2,
    EWOK_EXPRESSION_ANGRY = 3,
    EWOK_EXPRESSION_CURIOUS = 4,
    EWOK_EXPRESSION_SURPRISED = 5,
    EWOK_EXPRESSION_SLEEPY = 6,
    EWOK_EXPRESSION_BLINK = 7,
    EWOK_EXPRESSION_LOOK_LEFT = 8,
    EWOK_EXPRESSION_LOOK_RIGHT = 9,
    EWOK_EXPRESSION_COUNT = 10
} ewok_expression_t;

typedef struct {
    uint8_t pages[EWOK_OLED_FRAME_BYTES];
} ewok_oled_frame_t;

/* Produce a monochrome SSD1306-style page buffer; no I2C or board pins assumed. */
bool ewok_expression_render(ewok_oled_frame_t *frame, ewok_expression_t expression,
                            int8_t gaze_x);

#ifdef __cplusplus
}
#endif

#endif
