#ifndef __INTRODUCED_IN
#define __INTRODUCED_IN(x)
#endif
#pragma once
struct ANativeWindow;
inline int ANativeWindow_setBuffersGeometry(ANativeWindow*, int, int, int){ return 0; }
inline void ANativeWindow_release(ANativeWindow*){}
inline void ANativeWindow_acquire(ANativeWindow*){}
#ifndef __INTRODUCED_IN
#define __INTRODUCED_IN(x)
#endif
