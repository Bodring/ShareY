#pragma once
#include <stddef.h>
// IDs are stable across settings.ini and the export worker. All-zero is the
// original yyyy-MM / [application_]random10 convention.
enum { FP_DIR,FP_APP,FP_DATE,FP_TIME,FP_RANDOM,FP_JOIN,FP_COUNT };
typedef struct { int part[FP_COUNT]; } FilePrefs;
static const unsigned fileLimits[]={6,2,4,4,7,4};
static const wchar_t *const fileKeys[]={L"FileDir",L"FileNoApp",L"FileDate",L"FileTime",L"FileRandom",L"FileJoin"};
static const int randomSizes[]={10,0,4,6,8,12,16};
