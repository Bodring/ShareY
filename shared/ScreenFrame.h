#pragma once
#include <stdint.h>

// Validate pixel count before allocating a BGRA8 or RGBA16F surface.
// Row padding, when present, is validated separately by the reader.
static inline uint32_t syScreenSurfaceBytes(int32_t width,int32_t height,int32_t bpp){
    if(bpp!=4&&bpp!=8)return 0;
    if(width<=0||height<=0||width>65535||height>65535)return 0;
    uint64_t pixels=(uint64_t)width*height;
    return pixels<=67108864?(uint32_t)(pixels*bpp):0;
}
static inline uint32_t syScreenFrameBytes(int32_t width,int32_t height){
    return syScreenSurfaceBytes(width,height,4);
}
// A RECT can span the signed coordinate boundary on a virtual desktop.
// Validate the differences before using them as signed GDI dimensions.
static inline uint32_t syScreenRectBytes(int32_t left,int32_t top,int32_t right,int32_t bottom){
    int64_t width=(int64_t)right-left,height=(int64_t)bottom-top;
    if(width<=0||height<=0||width>INT32_MAX||height>INT32_MAX)return 0;
    return syScreenFrameBytes((int32_t)width,(int32_t)height);
}
