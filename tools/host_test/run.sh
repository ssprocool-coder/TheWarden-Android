#!/usr/bin/env bash
# Headless host test of the REAL Engine (render thread, EGL, GLES3, menu, tap -> Chapter 1).
# Needs: g++, Mesa (libEGL.so.1, libGLESv2.so.2), JDK headers (jni.h), curl, python3 + pillow.
# Android-only APIs (log, native window, assets, OpenSL) are stubbed; EGL window surface -> pbuffer.
# Output: out/*.ppm frames. This is NOT a device test.
set -euo pipefail
cd "$(dirname "$0")"; ROOT=$(cd ../..; pwd); mkdir -p out hdr/{GLES3,GLES2,EGL,KHR}
B=https://raw.githubusercontent.com/KhronosGroup
for f in GLES3/gl3.h GLES3/gl3platform.h GLES2/gl2platform.h; do [ -f hdr/$f ] || curl -sfL $B/OpenGL-Registry/main/api/$f -o hdr/$f; done
for f in EGL/egl.h EGL/eglext.h EGL/eglplatform.h KHR/khrplatform.h; do [ -f hdr/$f ] || curl -sfL $B/EGL-Registry/main/api/$f -o hdr/$f; done
JH=${JAVA_HOME:-$(dirname $(dirname $(readlink -f $(which javac))))}
python3 - "$ROOT" <<'PY'
import sys
s=open(sys.argv[1]+'/src/core/Engine.cpp').read()
s=s.replace('EGL_WINDOW_BIT','EGL_PBUFFER_BIT').replace('eglCreateWindowSurface(m_display, m_eglConfig, (EGLNativeWindowType)window, nullptr)','host_pbuf(m_display, m_eglConfig)')
s=s.replace('namespace TheWarden {','''#include <cstdio>
static EGLSurface host_pbuf(EGLDisplay d, EGLConfig c){ const EGLint a[]={EGL_WIDTH,1080,EGL_HEIGHT,1920,EGL_NONE}; return eglCreatePbufferSurface(d,c,a);}
static int g_n=0;
static void host_dump(const char* tag){ static unsigned char b[1080*1920*4]; glReadPixels(0,0,1080,1920,GL_RGBA,GL_UNSIGNED_BYTE,b);
 char fn[128]; snprintf(fn,128,"out/%s.ppm",tag); FILE*f=fopen(fn,"wb"); fprintf(f,"P6 1080 1920 255\\n"); for(int y=1919;y>=0;--y) for(int x=0;x<1080;++x) fwrite(b+(y*1080+x)*4,1,3,f); fclose(f);}
namespace TheWarden {''',1)
s=s.replace('    // eglSwapBuffers fails if the surface','    ++g_n; if(g_n==20) host_dump("menu"); if(g_n==360) host_dump("gameplay");\n    if(g_n==380 && getenv("WARDEN_TP")){ float x,y,z,yw,pt=0; sscanf(getenv("WARDEN_TP"),"%f,%f,%f,%f,%f",&x,&y,&z,&yw,&pt); g_player.setPosition({x,y,z}); g_player.getCamera()->setYaw(yw); g_player.getCamera()->setPitch(pt); GameState::get().inventory.set((size_t)ItemID::ITEM_FLASHLIGHT); if(getenv("WARDEN_GR")){ float gx,gy,gz; sscanf(getenv("WARDEN_GR"),"%f,%f,%f",&gx,&gy,&gz); g_granny.init({gx,gy,gz}, std::vector<PatrolNode>{{{gx,gy,gz},99.0f}}); } }\n    if(g_n==420 && getenv("WARDEN_OUT")) host_dump(getenv("WARDEN_OUT"));\n    // eglSwapBuffers fails if the surface',1)
open('Engine_test.cpp','w').write(s)
PY
SRCS=$(ls $ROOT/src/*/*.cpp | grep -v "core/Engine.cpp\|audio/AudioManager.cpp")
g++ -std=c++17 -O1 -w -Iinc -Ihdr -I$ROOT/include -I$ROOT/src -I$JH/include -I$JH/include/linux $SRCS Engine_test.cpp audio_stub.cpp main.cpp -o warden_host -l:libEGL.so.1 -l:libGLESv2.so.2 -lpthread
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./warden_host
echo "frames in tools/host_test/out/"
