#pragma once
#include <stdint.h>

// A single SDR frame is a top-down array of tightly packed BGRA pixels.
// Check before creating either a shared section or a capture surface.
static inline uint32_t syScreenFrameBytes(int32_t width,int32_t height){
    if(width<=0||height<=0||width>65535||height>65535)return 0;
    uint64_t pixels=(uint64_t)width*height;
    return pixels<=67108864?(uint32_t)(pixels*4):0;
}
