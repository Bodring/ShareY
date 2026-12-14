#pragma once
typedef struct { int h, s, l; } SYHSL;

// Input is 8-bit sRGB. Round to nearest, including negative hue offsets.
static inline SYHSL syHSL(int r, int g, int b) {
    int hi = r > g ? r : g, lo = r < g ? r : g;
    if (b > hi) hi = b;
    if (b < lo) lo = b;
    int delta = hi - lo, sum = hi + lo;
    SYHSL value = {0, 0, (sum * 100 + 255) / 510};
    if (delta) {
        int degrees = hi == r ? 60 * (g - b) :
                      hi == g ? 120 * delta + 60 * (b - r) : 240 * delta + 60 * (r - g);
        int denominator = sum <= 255 ? sum : 510 - sum;
        int rounded = (degrees + (degrees < 0 ? -delta : delta) / 2) / delta;
        value.h = (rounded + 360) % 360;
        value.s = (delta * 100 + denominator / 2) / denominator;
    }
    return value;
}
