# THE WARDEN - Recovery Report

## Summary
Source repaired and extended; **APK NOT built** (Android SDK/NDK/Gradle hosts unreachable from the work
environment: dl.google.com, maven.google.com, services.gradle.org all fail). Nothing was pushed or uploaded.

## A. Tests actually passed (host-side, OpenGL ES 3.2 on Mesa llvmpipe, stub Android headers)
- All 56 C++ files compile with `-Wall -Wextra`: 0 errors, 0 warnings.
- MainActivity.java compiles (javac) against hand-written stubs of the android.* classes it uses.
- Real Engine end-to-end: start, surface attach, menu frame, New Game tap, story tap-through to Chapter 5
  (player wakes in underground cell), pause (0 frames while paused), surface destroy/recreate, 30 rapid
  lifecycle cycles, stop, restart in the same process. Repeated under -O0, -O2 and AddressSanitizer+UBSan: clean.
- All GL calls happen on the single render thread (verified by instrumenting eglSwapBuffers).
- Rendered output verified from captured frames: main menu with readable text, gameplay with HUD, chapter-5 cell.
- World test: flood-fill with real collision from the player's cell reaches every pickup, puzzle station, student
  and the entrance (32/32 points); Granny door-pathfinding succeeds on 4 cross-building routes.

## B. Tests failed
- None at the end. During testing an optimized build crashed (heap corruption); root cause below (fixed).

## C. NOT possible here (never run)
- Real NDK compile, Gradle `assembleDebug`, APK packaging, emulator/device run, Logcat inspection,
  Mali/Adreno shader behaviour, real OpenSL ES audio (audio was only compiled against stub headers).
- Solving each of the 15 puzzles by hand; the puzzle chain, rescue/door/ending flow is wired but was only
  exercised up to the first puzzle screen logic, not played through.

## Bugs fixed
Compile: truncated GameState.h (ItemID/ITEM_COUNT reconstructed), AssetManager.h <cstdint>, World.cpp include.
Black screen: EGL context on wrong thread (now one native render thread owns EGL+GL); Mesh copy deleted GL
buffers (move-only); UI quad culled + wrong anchor; no lights/gamma (world ~black); floor culled; camera 3.3 m high;
no viewport update; no frame pacing; no context-loss handling; fallback shader + visible error banner.
Crash: MemoryPuzzle shuffle used signed-overflow UB -> heap corruption at -O1+ (fixed).
Gameplay (were stubs/disconnected): PuzzleManager::init was never called; Granny boundary check inverted (she could
never move) and ignored walls; no collision; rooms had no doorways; no pickups/interaction; hiding was overwritten
every frame; pause/inventory/ending taps unwired; Chapter 1 never led to Chapter 2; dialogue callback re-entrancy;
audio player leak; save path.

## Features added / recovered
Collision (walls with doorways, closed doors), stairs ramp to the underground, 38 doors with keys, 13 pickups
(keys, fuse, battery, wire, valve handle, keycard, flashlight, 3 notes), 15 puzzle stations in sequence with the
original puzzle screens (stretched to a 1080x1920 canvas), 8 lockers to hide in, 10 caged students rescued by puzzles
0-9, Granny patrol/hear/see (line of sight)/chase through doors/stun after a hit and never enters the underground,
police-call chapter from the Radio puzzle, victory when gate opened + police called, game over, save/continue
(including collected pickups), main-menu Quit, readable text (built-in 5x7 font), fallback shader.
Added room: "Back Corridor" (original layout had no route to the back of the school). Garage and Main Gate rooms
moved so they no longer overlap other rooms.

## Still incomplete / limitations
- Settings menu button does nothing. Puzzle "hint" text can be long for small phones. Granny has no real pathfinding
  beyond room/door routing and may clip furniture (there is almost no furniture). Granny model is basic boxes.
- Game balance (speeds, damage) untouched and untested by hand. Audio is generated tones only (no audio assets).
- assets/ is empty by design (everything is procedural). ABI: arm64-v8a only (as in the original README).
- Camera glow (RenderConfig::playerGlow) and gamma are my additions for visibility; tune in Renderer.h.

## Build instructions
Android Studio: open the `android/` folder; JDK 17; SDK platform 33, build-tools 33.0.2, NDK 25.2.9519653, CMake 3.22.1;
Build > Build APK(s). CLI: `cd android && ./gradlew assembleDebug` (JDK 17). CI: `.github/workflows/android.yml`.
Run `adb logcat -s TheWarden` to check the first frames and any renderer/shader errors.
