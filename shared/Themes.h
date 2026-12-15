#pragma once
// Stable IDs from palette.h are also used by older profiles and the capture worker.
enum {
    SX_DARK=1, SX_LIGHT=2, SX_NIGHT=3,
    SX_NORD_DARK=4, SX_NORD_LIGHT=5, SX_DRACULA=6,
    LEGACY_GITHUB=12, THEME_PRISM=24
};
static inline int themeVariant(int theme,int light){
    switch(theme){
        case LEGACY_GITHUB:return THEME_PRISM;
        case SX_DARK:case SX_LIGHT:return light?SX_LIGHT:SX_DARK;
        case SX_NORD_DARK:case SX_NORD_LIGHT:return light?SX_NORD_LIGHT:SX_NORD_DARK;
        // The original light colour arrays for these two entries are ShareX Light.
        case SX_NIGHT:case SX_DRACULA:return light?SX_LIGHT:theme;
        default:return theme;
    }
}
// Public gallery order is independent of profile IDs. Keep retired IDs
// readable in both old .ini files and imported appearance presets.
static const int themeFamilies[]={
    SX_DARK,THEME_PRISM,22, 16,17,19, 14,9,10, 20,15,23, 7,8,21, 13,11,18
};
