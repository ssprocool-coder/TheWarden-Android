#!/usr/bin/env bash
# usage: views.sh name "x,y,z,yaw,pitch" ["gx,gy,gz"]  -> out/name.ppm  (needs a prior run.sh build)
cd "$(dirname "$0")"; WARDEN_TP="$2" WARDEN_GR="$3" WARDEN_OUT="$1" EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 ./warden_host >/dev/null 2>&1
