#pragma once
enum {
    SY_REGION = 109, SY_MONITOR = 110, SY_WINDOW = 111,
    SY_VIDEO = 112, SY_GIF = 113, SY_PICKER = 103,
    SY_OCR = 1000, SY_REPEAT = 1001
};
// The first six bindings retain their original positions in Windows preferences.
static const unsigned int keyCommand[] = {
    SY_REGION, SY_MONITOR, SY_WINDOW, SY_VIDEO, SY_GIF, SY_PICKER, SY_OCR, SY_REPEAT
};
enum { KEY_COUNT = sizeof(keyCommand) / sizeof(keyCommand[0]) };
