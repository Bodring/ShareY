#pragma once

// Premultiplied BGRA. Return -1 for a dark backdrop, +1 for a light
// backdrop, or zero if at least a fifth of the icon is distinguishable.
static inline int syToolbarPlate(const unsigned char *p, int pixels, int background) {
    int count = 0, visible = 0, sum = 0;
    for (int i = 0; i < pixels; ++i, p += 4) {
        if (p[3] < 140) continue;
        int value = (p[2]*299 + p[1]*587 + p[0]*114)*255 / (1000*p[3]);
        int delta = value - background;
        if (delta >= 47 || delta <= -47) ++visible;
        ++count;
        sum += value;
    }
    if (count < 2 || visible*5 >= count) return 0;
    return sum/count > 128 ? -1 : 1;
}
