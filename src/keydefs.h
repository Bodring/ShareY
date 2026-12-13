#pragma once
// A preference is VK in the low byte and the MOD_* bitset in the next byte.
// Zero explicitly disables that shortcut.
#define KEY_COMBO(vk,mods) ((int)((vk)|(((unsigned)(mods)&15u)<<8)))
#define KEY_PREFS \
  {L"KeyRegion",  KEY_COMBO(VK_SNAPSHOT,MOD_CONTROL),          0,4095}, \
  {L"KeyMonitor", KEY_COMBO(VK_SNAPSHOT,0),                    0,4095}, \
  {L"KeyWindow",  KEY_COMBO(VK_SNAPSHOT,MOD_ALT),              0,4095}, \
  {L"KeyVideo",   KEY_COMBO(VK_SNAPSHOT,MOD_SHIFT),            0,4095}, \
  {L"KeyGIF",     KEY_COMBO(VK_SNAPSHOT,MOD_CONTROL|MOD_SHIFT),0,4095}, \
  {L"KeyPicker",  KEY_COMBO('I',MOD_CONTROL),                  0,4095}

