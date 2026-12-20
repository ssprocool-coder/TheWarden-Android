# Host-side end-to-end tests (desktop OpenGL ES via Mesa; not part of the Android build)

Requires: g++, libegl-dev, libgles-dev, mesa (llvmpipe). Run from the project root.

    # 1) landscape scenario: menu, settings, cutscenes, story, stick/look, jump, crouch, inventory, pause, surface recreate
    SRC=$(find src -name '*.cpp' | grep -v core/Engine.cpp)
    g++ -std=c++17 -O1 -w -fno-exceptions -include tools/host_test/e2e/pre.h \
        -Itools/host_test/e2e/stubs -Itools/host_test/inc -Iinclude -Isrc \
        tools/host_test/e2e/land.cpp tools/host_test/e2e/sles_stub.cpp $SRC src/core/Engine.cpp \
        -o /tmp/land -lEGL -lGLESv2 -lpthread
    SLOW=2 EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 /tmp/land      # writes land_*.ppm screenshots

    # 2) world + Granny AI tests (reachability, jump, patrol, detection, hide-bust)
    g++ -std=c++17 -O1 -w -fno-exceptions -Itools/host_test/e2e/stubs -Itools/host_test/inc -Iinclude -Isrc \
        tools/host_test/e2e/aitest.cpp tools/host_test/e2e/sles_stub.cpp $SRC -o /tmp/aitest -lEGL -lGLESv2 -lpthread
    /tmp/aitest
