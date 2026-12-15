#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    COLORREF stroke, fill; // line color and background, text uses stroke for foreground
    int alpha, fillAlpha; // 0..255
    int width, size, amount; // stroke px (0..40), font px (8..160), effect strength (1..50)
    int radius, dash, bold; // shape radius px, dash 0 solid 1 dash 2 dotted
    WCHAR font[LF_FACESIZE];
    WCHAR emoji[16];
    COLORREF outline; int outlineAlpha; // plain text outline
    int pointer; // 0 vector arrow, 1..11 system shapes
} MarkStyle;
typedef struct {
    int tool; // 5..22, names in LaunchBar.h
    MarkStyle style;
    POINT a,b; // absolute endpoints; shapes and text use normalized box
    POINT src; // clone source top left
    int number;
    const POINT *points; int count; // absolute pen path
    const WCHAR *text;
    void *image; // markImage
    double angle; // clockwise radians around the local box centre
    BOOL locked;
    int origin; // 1-based index of the original project layer, also carried by history
} Mark;
typedef struct {
    HDC dc; DWORD *pixels; int w,h; // top down DIB of size w*h, stride w
    int x,y; // screen pixel of top left in capture coordinates
    const DWORD *source; int sourceW,sourceH; // immutable top-down full frame for sampling effects
} MarkCanvas;
BOOL markPaintLights(MarkCanvas *surface,const Mark *marks,int count,const RECT *area);
BOOL markPaintStart(void);
void markPaintStop(void);
BOOL markPaint(MarkCanvas *surface,const Mark *m);
// Composes annotations on a freshly rendered opaque crop. The supplied area
// is its original preview rectangle, in the same coordinate space as marks.
BOOL markPaintRendered(MarkCanvas *surface,const Mark *marks,int count,RECT area);
SIZE markTextSize(const Mark *m);
BOOL markTextCaret(const Mark *m,int index,RECT *caret);
void *markImage(const WCHAR *path,int *w,int *h);
void *markImageFromBitmap(HBITMAP bmp,int *w,int *h);
void markFreeImage(void *image);
#ifdef __cplusplus
}
#endif
