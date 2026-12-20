#pragma once
struct ANativeWindow { int w,h; };
inline void ANativeWindow_release(ANativeWindow*){}
inline int ANativeWindow_setBuffersGeometry(ANativeWindow*,int,int,int){return 0;}
