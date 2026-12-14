#pragma once
#include "Math.h"
#include <memory>
#include <string>
#include <functional>
#include <android/native_window.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

namespace TheWarden {

enum class GamePhase {
    MAIN_MENU,
    CHAPTER_1_HOME,
    CHAPTER_2_DISAPPEARANCE,
    CHAPTER_3_CHASE,
    CHAPTER_4_SCHOOL,
    CHAPTER_5_CELL,
    CHAPTER_6_PUZZLES,
    CHAPTER_7_POLICE_CALL,
    FINAL_CHAPTER,
    ENDING,
    GAME_OVER,
    PAUSED
};

struct EngineConfig {
    int screenWidth  = 1080;
    int screenHeight = 1920;
    bool debugMode   = false;
};

class Engine {
public:
    static Engine& getInstance();

    bool init(ANativeWindow* window, const EngineConfig& cfg);
    void update(float deltaTime);
    void render();
    void shutdown();
    void pause();
    void resume();

    // Called by JNI when Android recreates the Surface after a pause/resume cycle.
    // Destroys the old EGL window surface and creates a new one — the EGL context
    // and all GPU resources (textures, VAOs, shaders) are preserved.
    void handleSurfaceChanged(ANativeWindow* window, int w, int h);

    void onTouchDown(int id, float x, float y);
    void onTouchMove(int id, float x, float y);
    void onTouchUp(int id, float x, float y);

    void setPhase(GamePhase phase);
    GamePhase getPhase() const { return m_phase; }

    int getScreenWidth()  const { return m_cfg.screenWidth; }
    int getScreenHeight() const { return m_cfg.screenHeight; }

private:
    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool initEGL(ANativeWindow* window);
    void destroyEGL();

    // Destroy only the EGL window surface; keep display + context alive.
    void destroySurface();
    // Create a new window surface from the stored config + given window.
    bool createSurface(ANativeWindow* window);

    EGLDisplay m_display    = EGL_NO_DISPLAY;
    EGLSurface m_surface    = EGL_NO_SURFACE;
    EGLContext m_context    = EGL_NO_CONTEXT;
    EGLConfig  m_eglConfig  = nullptr;  // stored so surface can be recreated

    GamePhase    m_phase   = GamePhase::MAIN_MENU;
    EngineConfig m_cfg;
    bool         m_running = false;
    bool         m_chaseAudioActive = false;
    int          m_lastGrannyAudioState = -1;
    float        m_grannyStepAudioTimer = 0.0f;
    float        m_ambientAudioTimer = 0.0f;
    bool         m_nextAmbientCreak = true;
    vec3         m_lastGrannyAudioPosition;
    bool         m_hasGrannyAudioPosition = false;
};

} // namespace TheWarden
