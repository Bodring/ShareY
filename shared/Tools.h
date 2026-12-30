#pragma once
#include <stddef.h>
// The first frame and the annotation workspace share one tool order. Entries
// are stable toolbar IDs, not display names, so presets work in every locale.
enum { LB_TOOLS=22, LB_MOVE=23, LB_OK=24, LB_CANCEL=25, LB_SCALE=26, LB_UNDO=27, LB_REDO=28, LB_SETTINGS=29, LB_BODY=30, BAR_TOOLTIP=6601 };
static const wchar_t *const barIds[LB_TOOLS]={
    L"RegionRectangle",L"RegionEllipse",L"RegionFreehand",L"Select",L"Rectangle",
    L"Ellipse",L"Line",L"Arrow",L"Freehand",L"Text",L"SpeechBalloon",L"Step",
    L"Image",L"Clone",L"Emoji",L"Cursor",L"Highlight",L"SmartEraser",L"Blur",
    L"Pixelate",L"Magnify",L"Spotlight"
};
enum { MAX_MARKS=256, MARK_HISTORY=64, MARK_PATH=32768, MARK_TEXT=65537 };
enum { PROJECT_PIXELS=80000000, PROJECT_BYTES=256*1024*1024 };

// Back-to-front order. Skip capture masks and fixed overlays.
// A blocked move returns the current index so it never consumes an undo step.
static inline int syLayerTarget(const unsigned char *movable, int count, int current, int forward, int extreme) {
    if (!movable || current < 0 || current >= count || !movable[current]) return current;
    int step = forward ? 1 : -1;
    int target = current;
    for (int i = current + step; i >= 0 && i < count; i += step) {
        if (!movable[i]) continue;
        target = i;
        if (!extreme) break;
    }
    return target;
}

// Reorder a selection without reversing it or moving fixed slots. The result
// maps each new slot to its old index, so adapters can restore the selection.
static inline int syOrderLayers(const unsigned char *movable, const unsigned char *selected,
                                int count, int forward, int extreme, int *order) {
    if (!movable || !selected || !order || count <= 0 || count > MAX_MARKS) return 0;
    for (int i = 0; i < count; ++i) order[i] = i;
    int changed = 0;
    for (int n = 0; n < count; ++n) {
        int slot = forward ? count - 1 - n : n;
        if (!movable[slot] || !selected[order[slot]]) continue;
        do {
            int next = syLayerTarget(movable,count,slot,forward,0);
            if (slot == next || selected[order[next]]) break;
            int old = order[slot];
            order[slot] = order[next];
            order[next] = old;
            changed = 1;
            slot = next;
        } while (extreme);
    }
    return changed;
}

// Property availability is shared by the native toolbars. Keep IDs stable.
enum {
    SY_INK=1, SY_FILL=2, SY_OUTLINE=4, SY_WIDTH=8, SY_RADIUS=16, SY_DASH=32,
    SY_FONT=64, SY_SYMBOL=128, SY_STRENGTH=256, SY_OPACITY=512
};
static inline unsigned syToolProperties(int tool) {
    switch (tool) {
    case 5: return SY_INK|SY_FILL|SY_WIDTH|SY_RADIUS|SY_DASH;
    case 6: return SY_INK|SY_FILL|SY_WIDTH|SY_DASH;
    case 7: case 8: case 9: return SY_INK|SY_WIDTH|SY_DASH;
    case 10: case 11: return SY_INK|SY_FILL|SY_OUTLINE|SY_FONT|SY_WIDTH|SY_RADIUS;
    case 12: return SY_INK|SY_FILL|SY_OUTLINE|SY_FONT|SY_WIDTH|SY_DASH;
    case 13: case 14: return SY_OPACITY;
    case 15: return SY_SYMBOL|SY_OPACITY;
    case 16: return SY_INK|SY_FILL|SY_WIDTH;
    case 17: return SY_INK;
    case 19: case 20: case 22: return SY_STRENGTH;
    case 21: return SY_INK|SY_WIDTH|SY_STRENGTH;
    default: return 0;
    }
}
