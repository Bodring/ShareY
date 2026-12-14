#pragma once
#include <stddef.h>
enum {HDR, CURSOR, SHADOW, QUICK, DETECT, MAGNIFIER, COMPACT, SAVE, COPY, KEYS, FMT, QUALITY, COMPRESSION, THRESHOLD, TOOLBAR, SCALE, THEME, MODE, STYLE, ACCENT, PAPER, INK, CAPTURE_SOUND, ACTION_SOUND, BIND_REGION, BIND_MONITOR, BIND_WINDOW, BIND_VIDEO, BIND_GIF, BIND_PICK, KEEP_WARM, TOOLBAR_LINKED, RADIUS, WARM_SECONDS, LANG_OPT, FACE_OPT, CAPTION_OPT, EXPORT_SCALE, EXPORT_FILTER, SCALE_ALL, HEAD_HEIGHT, HEAD_SIZE, SHOW_LOGO, SHOW_TITLE, HEAD_SIDE, HEAD_CENTER, RESERVED_EDITOR, HISTORY_ON, FRAME_RATIO, SIDEBAR_SLIM, FRAME_BUTTONS, HEAD_FACE, ACCENT_TITLES, PIXEL_STEP, NSET};
static struct {const wchar_t * key;int def,min,max;}
const meta[NSET]={
 {L"HDR",1,0,1},{L"Cursor",1,0,1},{L"Shadow",1,0,1},{L"FinishOnRelease",1,0,1},
 {L"Detect",1,0,1},{L"Magnifier",1,0,1},{L"Compact",0,0,1},{L"Save",1,0,1},
 {L"Copy",1,0,1},{L"Keys",1,0,1},{L"Format",2,0,2},{L"Quality",100,1,100},
 {L"Compression",1,0,9},{L"Threshold",2048,1,100000},{L"Toolbar",100,75,200},
 {L"Scale",100,75,200},{L"Theme",1,0,SY_THEME_COUNT-1},{L"Mode",2,0,2},
 {L"Style",0,0,2},{L"Accent",16777216,0,16777216},{L"Background",16777216,0,16777216},{L"Foreground",16777216,0,16777216},
 {L"CaptureSound",1,0,1},{L"ActionSound",1,0,1}, SY_KEY_PREFS,
 {L"KeepWarm",1,0,1},{L"ToolbarLinked",1,0,1},{L"Radius",-1,-1,20},{L"WarmSeconds",0,0,20},
 {L"LanguageId",0,0,SY_LANG_COUNT-1},{L"FontIndex",0,0,SY_FACE_COUNT-1},{L"CaptionButtons",0,0,8},
 {L"ExportScale",100,100,800},{L"ExportFilter",0,0,3},{L"ScaleAll",0,0,1},
 {L"BarHeight",40,28,54},{L"ButtonSize",16,12,24},{L"ShowLogo",1,0,1},
 {L"ShowTitle",1,0,1},{L"LeftButtons",0,0,1},{L"CenterTitle",0,0,1},{L"NativeEditor",1,0,1},
 {L"ShowRecent",1,0,1},{L"FrameRatio",0,0,4},{L"SidebarSlim",0,0,1},{L"FrameButtons",0,0,3},
 {L"HeadingFontIndex",-1,-1,SY_FACE_COUNT-1},{L"AccentTitles",0,0,1},{L"PixelStep",0,0,6}
};
_Static_assert(NSET<=54,"Numeric setting IDs cannot overlap FLD");
static const int profileKeys[]={HDR,CURSOR,SHADOW,QUICK,DETECT,MAGNIFIER,SAVE,COPY,FMT,QUALITY,COMPRESSION,THRESHOLD,CAPTURE_SOUND,KEEP_WARM,WARM_SECONDS,EXPORT_SCALE,EXPORT_FILTER,SCALE_ALL,RESERVED_EDITOR,FRAME_RATIO};

static inline int syPreference(int key, int value) {
    if (key < 0 || key >= NSET) return 0;
    return value < meta[key].min || value > meta[key].max ? meta[key].def : value;
}

static inline int syProfileDefault(int profile, int key) {
    if (profile == 1 && (key == SAVE || key == KEEP_WARM)) return 0;
    if (profile == 2 && (key == COPY || key == FMT)) return 0;
    return meta[key].def;
}
