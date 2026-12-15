#pragma once
#include <stdint.h>
#include <stddef.h>
static const wchar_t *const mbSymbols[]={
    L"😀",L"😃",L"😂",L"😊",L"😉",L"😍",L"😎",L"🥳",L"🤔",L"😲",L"😅",L"😭",
    L"😡",L"🙄",L"🤗",L"🙃",L"😱",L"😴",L"👍",L"👎",L"👏",L"🙏",L"👌",L"✌",
    L"👀",L"👋",L"💪",L"🔥",L"❤",L"💔",L"⭐",L"⚡",L"💡",L"📌",L"🚀",L"🎉",
    L"✅",L"❌",L"⚠",L"❓",L"⏰",L"💬"
};
// Standard 24-bit sRGB swatches. Transparency is a separate control.
static const uint32_t mbColors[]={
    0xff5252,0xff4081,0x2196f3,0x00bcd4,0xb0bec5,0x202124,
    0xe53935,0xe91e63,0x1976d2,0x00796b,0x78909c,0x414141,
    0xff7043,0xc2185b,0x7986cb,0x26c6da,0x607d8b,0x666666,
    0xf4511e,0x9c27b0,0x5c6bc0,0x5f9ea0,0x455a64,0x999999,
    0xff9800,0xba68c8,0x673ab7,0x009688,0x4caf50,0xbdbdbd,
    0xffc107,0xab47bc,0x512da8,0x00c853,0x8bc34a,0xe0e0e0,
    0xffeb3b,0x8e24aa,0x4527a0,0x00897b,0x388e3c,0xffffff
};
