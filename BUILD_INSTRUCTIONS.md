# THE WARDEN — Build Instructions

## Requirements (install on your machine)

| Tool | Version | Download |
|------|---------|----------|
| Android Studio | Hedgehog+ | https://developer.android.com/studio |
| Android SDK | API 33 | via SDK Manager |
| Android NDK | 25.2.9519653 | via SDK Manager |
| CMake | 3.22.1 | via SDK Manager |
| JDK | 17 | bundled with Android Studio |

---

## Step 1 — Get gradle-wrapper.jar

```bash
cd android
# Option A: download directly
curl -L "https://services.gradle.org/distributions/gradle-8.1.1-bin.zip" \
     -o gradle-8.1.1-bin.zip
# Option B: let Android Studio handle it automatically when you open the project
```

Or simply open `android/` in Android Studio — it will prompt to download Gradle automatically.

---

## Step 2 — Set NDK path

In `android/local.properties` (create if missing):
```
sdk.dir=/path/to/your/Android/sdk
ndk.dir=/path/to/your/Android/sdk/ndk/25.2.9519653
```

---

## Step 3 — Build

```bash
cd android
chmod +x gradlew
./gradlew assembleDebug
```

APK output:
```
android/app/build/outputs/apk/debug/app-debug.apk
```

---

## Step 4 — Install on device

```bash
adb install android/app/build/outputs/apk/debug/app-debug.apk
```

---

## Project Summary

| Item | Value |
|------|-------|
| Package | com.thewarden |
| Min SDK | 24 (Android 7.0) |
| Target SDK | 33 (Android 13) |
| ABI | arm64-v8a |
| Renderer | OpenGL ES 3.0 |
| Audio | OpenSL ES |
| Engine | Custom C++17 NDK |
| CMake | 3.22.1 |
| Gradle | 8.1.1 |
| AGP | 8.1.1 |

## Architecture

```
TheWarden/
├── CMakeLists.txt          ← Native build (56 .cpp files)
├── include/                ← 19 headers
├── src/
│   ├── core/               ← Engine, GameState, InputManager, Timer, Logger, AssetManager
│   ├── renderer/           ← OpenGL ES renderer, shaders, meshes, camera
│   ├── player/             ← First-person player, inventory, health
│   ├── enemy/              ← Granny AI (patrol/chase/search/boundary)
│   ├── gameplay/           ← Chapters 1-8, dialogue, objectives, students
│   ├── puzzles/            ← All 15 puzzles with full interactive UI
│   ├── world/              ← Procedural school + underground base
│   ├── audio/              ← OpenSL ES sound system
│   ├── ui/                 ← HUD, menus, touch controls, inventory
│   └── save/               ← Binary save system
└── android/                ← Gradle/AGP Android wrapper
    └── app/src/main/
        ├── cpp/jni_bridge.cpp   ← JNI entry point
        ├── java/.../MainActivity.java
        └── AndroidManifest.xml
```

## Shaders (embedded in Renderer.cpp)

- **World shader** — Phong lighting, up to 4 point lights, exponential fog
- **UI shader** — Screen-space 2D rendering for HUD and menus

All shaders are GLSL ES 3.00 and embedded directly in the source code (no asset files needed for shaders).

## Runtime assets

The Android asset source set packages the repository's `assets/` directory. It contains 33
`.wmesh` models (WMS1), 21 `.wtex` ETC2 textures (WTX1), and 28 mono 22.05 kHz/16-bit WAV
clips. Models and textures are loaded and cached on demand; missing or invalid graphics assets
use procedural geometry or flat-color fallbacks. Audio clips are parsed during audio
initialization; missing or invalid clips are logged and skipped.

## Notes

- All 15 puzzles have full touch-interactive UIs
- Granny AI respects the underground base boundary (never enters)
- 10 students to rescue, each with unique dialogue
- All 8 chapters implemented with story sequences
- OpenSL ES plays the bundled WAV audio assets
- Save system writes to app internal storage
