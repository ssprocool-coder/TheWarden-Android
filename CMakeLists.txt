cmake_minimum_required(VERSION 3.22.1)
project(TheWarden VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── Compiler flags ────────────────────────────────────────────────────────────
add_compile_options(
    -Wall -Wextra -Wno-unused-parameter
    -O2 -ffast-math
    -fno-exceptions -fno-rtti
)

# ── Source files ──────────────────────────────────────────────────────────────
set(WARDEN_SOURCES
    # Core
    src/core/Engine.cpp
    src/core/GameState.cpp
    src/core/InputManager.cpp
    src/core/Timer.cpp
    src/core/Logger.cpp
    src/core/AssetManager.cpp

    # Renderer
    src/renderer/Renderer.cpp
    src/renderer/ShaderProgram.cpp
    src/renderer/Mesh.cpp
    src/renderer/ResourceCache.cpp
    src/renderer/Camera.cpp
    src/renderer/Lighting.cpp
    src/renderer/TextRenderer.cpp
    src/renderer/UIRenderer.cpp

    # Player
    src/player/Player.cpp
    src/player/Inventory.cpp
    src/player/Health.cpp

    # Enemy
    src/enemy/Granny.cpp
    src/enemy/AIStateMachine.cpp
    src/enemy/Pathfinding.cpp

    # Gameplay
    src/gameplay/ChapterManager.cpp
    src/gameplay/DialogueSystem.cpp
    src/gameplay/ObjectiveManager.cpp
    src/gameplay/InteractionSystem.cpp
    src/gameplay/CheckpointSystem.cpp
    src/gameplay/StudentManager.cpp

    # Puzzles
    src/puzzles/PuzzleManager.cpp
    src/puzzles/KeyPuzzle.cpp
    src/puzzles/CombinationPuzzle.cpp
    src/puzzles/CircuitPuzzle.cpp
    src/puzzles/FusePuzzle.cpp
    src/puzzles/SymbolPuzzle.cpp
    src/puzzles/MemoryPuzzle.cpp
    src/puzzles/SecurityPuzzle.cpp
    src/puzzles/GeneratorPuzzle.cpp
    src/puzzles/ValvePuzzle.cpp
    src/puzzles/ClassroomPuzzle.cpp
    src/puzzles/SafePuzzle.cpp
    src/puzzles/PassagePuzzle.cpp
    src/puzzles/CommPuzzle.cpp
    src/puzzles/DoorMechPuzzle.cpp
    src/puzzles/GateMechPuzzle.cpp

    # World
    src/world/World.cpp
    src/world/Room.cpp
    src/world/Door.cpp
    src/world/PropSystem.cpp
    src/world/LightingSystem.cpp

    # Audio
    src/audio/AudioManager.cpp

    # UI
    src/ui/HUD.cpp
    src/ui/MainMenu.cpp
    src/ui/PauseMenu.cpp
    src/ui/TouchControls.cpp
    src/ui/InventoryUI.cpp
    src/ui/DialogueUI.cpp
    src/ui/ObjectiveUI.cpp

    # Save
    src/save/SaveSystem.cpp
    src/save/Settings.cpp
    src/gameplay/Cutscene.cpp

    # Android JNI entry
    android/app/src/main/cpp/jni_bridge.cpp
)

# ── Include paths ─────────────────────────────────────────────────────────────
include_directories(
    include
    src
)

# ── Shared library (loaded by Android) ───────────────────────────────────────
add_library(thewarden SHARED ${WARDEN_SOURCES})

# ── Android system libraries ──────────────────────────────────────────────────
find_library(log-lib     log)
find_library(android-lib android)
find_library(gles3-lib   GLESv3)
find_library(egl-lib     EGL)
find_library(opensles-lib OpenSLES)

target_link_libraries(thewarden
    ${log-lib}
    ${android-lib}
    ${gles3-lib}
    ${egl-lib}
    ${opensles-lib}
)

target_compile_definitions(thewarden PRIVATE
    THEWARDEN_VERSION_MAJOR=1
    THEWARDEN_VERSION_MINOR=0
)

# 16 KB page-size compatible ELF segments (Android 15+ devices); harmless elsewhere.
target_link_options(thewarden PRIVATE -Wl,-z,max-page-size=16384)
