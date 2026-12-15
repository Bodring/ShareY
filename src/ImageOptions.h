#pragma once
namespace output {
struct Settings { int format,quality,compression,threshold,percent,filter; };
static_assert(sizeof(Settings)==24);
}
