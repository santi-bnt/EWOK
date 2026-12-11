#include "ewok_expression.h"

#include <string.h>

static void pixel(ewok_oled_frame_t *frame, int x, int y) {
    size_t index;
    if (x < 0 || x >= (int)EWOK_OLED_WIDTH || y < 0 || y >= (int)EWOK_OLED_HEIGHT)
        return;
    index = (size_t)x + ((size_t)y / 8u) * EWOK_OLED_WIDTH;
    frame->pages[index] |= (uint8_t)(1u << ((unsigned)y & 7u));
}

static void rect(ewok_oled_frame_t *frame, int x, int y, int width, int height) {
    int py, px;
    for (py = y; py < y + height; ++py)
        for (px = x; px < x + width; ++px) pixel(frame, px, py);
}

static void line(ewok_oled_frame_t *frame, int x0, int y0, int x1, int y1) {
    const int dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    const int sx = x0 < x1 ? 1 : -1;
    const int dy_abs = y1 >= y0 ? y1 - y0 : y0 - y1;
    const int dy = -dy_abs;
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        const int twice = 2 * error;
        pixel(frame, x0, y0);
        if (x0 == x1 && y0 == y1) break;
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}

bool ewok_expression_render(ewok_oled_frame_t *frame, ewok_expression_t expression,
                            int8_t gaze_x) {
    int gaze = gaze_x;
    int eye_y, eye_height, eye_width;
    if (frame == NULL || (int)expression < 0 ||
        expression >= EWOK_EXPRESSION_COUNT) return false;
    memset(frame, 0, sizeof(*frame));
    if (expression == EWOK_EXPRESSION_LOOK_LEFT) gaze -= 5;
    if (expression == EWOK_EXPRESSION_LOOK_RIGHT) gaze += 5;
    if (gaze < -8) gaze = -8;
    if (gaze > 8) gaze = 8;
    eye_y = expression == EWOK_EXPRESSION_SLEEPY || expression == EWOK_EXPRESSION_BLINK
        ? 34 : 27;
    eye_height = expression == EWOK_EXPRESSION_SLEEPY || expression == EWOK_EXPRESSION_BLINK
        ? 3 : 17;
    eye_width = expression == EWOK_EXPRESSION_SURPRISED ? 18 : 22;
    rect(frame, 31 + gaze, eye_y, eye_width, eye_height);
    rect(frame, 75 + gaze, eye_y, eye_width, eye_height);
    switch (expression) {
        case EWOK_EXPRESSION_HAPPY:
            line(frame, 50, 45, 64, 52); line(frame, 64, 52, 78, 45); break;
        case EWOK_EXPRESSION_SAD:
            line(frame, 50, 52, 64, 45); line(frame, 64, 45, 78, 52); break;
        case EWOK_EXPRESSION_ANGRY:
            line(frame, 30, 18, 52, 23); line(frame, 76, 23, 98, 18);
            rect(frame, 58, 45, 12, 3); break;
        case EWOK_EXPRESSION_CURIOUS:
            rect(frame, 59, 47, 9, 5); rect(frame, 91, 22, 3, 3); break;
        case EWOK_EXPRESSION_SURPRISED:
            rect(frame, 59, 45, 11, 11); break;
        case EWOK_EXPRESSION_SLEEPY:
        case EWOK_EXPRESSION_BLINK:
            line(frame, 48, 47, 64, 47); line(frame, 64, 47, 80, 47); break;
        default:
            line(frame, 54, 49, 74, 49); break;
    }
    return true;
}
