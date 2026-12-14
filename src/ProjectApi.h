#pragma once
#include "MarkApi.h"
#include "../shared/Tools.h"
enum { PROJECT_TEXT=MARK_TEXT-1 };
// Borrowed pointers are valid until projectClose. Capture pixels are BGRA.
typedef struct {
    int width,height,count;
    const DWORD *pixels;
    const Mark *marks;
    void *owner;
} ProjectFrame;
typedef BOOL (*ProjectRead)(LPCWSTR,ProjectFrame*);
typedef BOOL (*ProjectWrite)(LPCWSTR,const ProjectFrame*);
typedef BOOL (*ProjectExport)(LPCWSTR,const DWORD*,int,int,int);
typedef void (*ProjectClose)(ProjectFrame*);
