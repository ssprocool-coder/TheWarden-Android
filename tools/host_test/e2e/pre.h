#pragma once
#include <EGL/egl.h>
#include <GLES3/gl3.h>
extern "C" EGLSurface host_create_surface(EGLDisplay, EGLConfig);
extern "C" EGLBoolean host_swap(EGLDisplay, EGLSurface);
extern "C" EGLBoolean host_choose(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*);
#define eglCreateWindowSurface(d,c,w,a) host_create_surface(d,c)
#define eglSwapBuffers(d,s) host_swap(d,s)
#define eglChooseConfig(d,a,c,n,m) host_choose(d,a,c,n,m)
