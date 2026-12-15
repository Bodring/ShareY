#pragma once
#include "Commands.h"
#include "ImageOutput.h"
#include "ScreenFrame.h"
#include "Recording.h"
#include "Tools.h"
#include "ToolNames.h"
#include "IconContrast.h"
#include "WorkspaceLayout.h"

// Win32 uses COLORREF and wide labels. Keep the exact palette order and IDs.
#include <stdint.h>
typedef const wchar_t *LPCWSTR;
typedef uint32_t COLORREF;
#include "../src/palette.h"
#define SY_THEME_COUNT (sizeof(themes) / sizeof(themes[0]))
#define SY_LANG_COUNT 6
#define SY_FACE_COUNT 26
// The six VK codes are Windows-only. each native adapter stores platform bindings separately.
#define SY_KEY_PREFS {0},{0},{0},{0},{0},{0}
#include "Preferences.h"
#include "AppearanceFields.h"
static inline int syLookField(int i) {
    return (unsigned)i < sizeof(lookFields)/sizeof(*lookFields) ? lookFields[i] : -1;
}

static inline unsigned syCommand(unsigned index) {
    return index < KEY_COUNT ? keyCommand[index] : 0;
}
static inline const wchar_t *sySettingName(int id) {
    return id >= 0 && id < NSET ? meta[id].key : NULL;
}
static inline const wchar_t *syToolName(int id) {
    return id >= 1 && id <= LB_TOOLS ? barIds[id-1] : NULL;
}
static inline const wchar_t *syThemeName(unsigned id) {
    return id < SY_THEME_COUNT ? themes[id].name : NULL;
}
static inline unsigned syThemeCount(void) { return SY_THEME_COUNT; }
static inline uint32_t syThemeColor(unsigned id, unsigned mode, unsigned role) {
    return id < SY_THEME_COUNT && mode < 2 && role < 3 ? themes[id].c[mode][role] : 0;
}
#include "Color.h"

#include "Themes.h"
static inline int syThemeFamily(int index) {
    return (unsigned)index < sizeof(themeFamilies)/sizeof(themeFamilies[0]) ? themeFamilies[index] : -1;
}

#include "Files.h"
static inline const wchar_t *syFileKey(unsigned field) {
    return field < FP_COUNT ? fileKeys[field] : NULL;
}
static inline unsigned syFileLimit(unsigned field) {
    return field < FP_COUNT ? fileLimits[field] : 0;
}
static inline int syRandomLength(unsigned index) {
    return index < fileLimits[FP_RANDOM] ? randomSizes[index] : randomSizes[0];
}
#include "Geometry.h"
#include "Adjustments.h"
#include "SettingsINI.h"
#include "CaptureSeries.h"

#include "MarkPalette.h"
static inline unsigned sySymbolCount(void) { return sizeof(mbSymbols) / sizeof(*mbSymbols); }
static inline const wchar_t *sySymbol(unsigned index) {
    return index < sySymbolCount() ? mbSymbols[index] : NULL;
}
static inline unsigned sySwatchCount(void) { return sizeof(mbColors) / sizeof(*mbColors); }
static inline uint32_t sySwatch(unsigned index) {
    return index < sySwatchCount() ? mbColors[index] : 0;
}
