#pragma once
#include <memory>
#include <string>
#include <functional>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <cstdint>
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

// ── Threading model ───────────────────────────────────────────────────────────
// The engine owns ONE native render thread.  Every EGL call, every GL call and
// every piece of game state is touched only by that thread.  The Android UI
// thread (via JNI) only talks to the engine through the thread-safe API below:
//
//     start() / stop()            create / join the render thread
//     setWindow()                 hand over (or take away) the ANativeWindow
//     pause() / resume()          Activity lifecycle
//     onTouchDown/Move/Up()       queued, consumed on the render thread
//
// (The previous design created the EGL context on the UI thread inside
//  surfaceChanged() and then rendered from a different Java thread.  An EGL
//  context can only be current on one thread, so the render thread had no
//  context: every GL call was a no-op and the screen stayed black.)
class Engine {
public:
    static Engine& getInstance();

    // ── Thread-safe API (call from the UI / JNI thread) ──────────────────────
    bool start(const EngineConfig& cfg);   // idempotent
    void stop();                           // joins the thread, frees GL + EGL

    // Takes ownership of ONE reference to `window` (as returned by
    // ANativeWindow_fromSurface).  nullptr = the Surface is being destroyed:
    // the call blocks until the render thread has released the old window, so
    // it is safe to return from SurfaceHolder.Callback.surfaceDestroyed().
    void setWindow(ANativeWindow* window, int width, int height);

    void pause();
    void resume();

    void onTouchDown(int id, float x, float y);
    void onTouchMove(int id, float x, float y);
    void onTouchUp  (int id, float x, float y);

    // Last fatal initialisation problem ("" if none) -- shown by MainActivity.
    std::string getLastError();
    bool consumeQuitRequest() { return m_quit.exchange(false); }   // Quit button -> Activity.finish()

    // ── Render-thread only ───────────────────────────────────────────────────
    void setPhase(GamePhase phase);
    GamePhase getPhase() const { return m_phase; }

    int getScreenWidth()  const { return m_cfg.screenWidth; }
    int getScreenHeight() const { return m_cfg.screenHeight; }

private:
    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    struct TouchEvt { enum Kind { DOWN, MOVE, UP } kind; int id; float x, y; };

    // thread body + helpers (render thread)
    void threadMain();
    void applyPendingWindow();
    void runFrame(bool& frameOk);
    void drainTouches();
    void dispatchTouch(const TouchEvt& e);
    void update(float deltaTime);
    void render();
    void teardown();

    void resetGameWorld();         // fresh world/puzzles/items/player (new game)
    void applyLoadedState();       // after SaveSystem::load()
    void onPuzzleSolved(int idx);
    void closePuzzle();
    void playCutscene(const struct Cutscene& c, std::function<void()> onDone);
    bool initGame();               // game systems + renderer (needs current context)
    bool ensureContext();          // EGL display + config + context
    bool createSurface(ANativeWindow* window);
    void destroySurface();         // detach from + destroy the EGL window surface
    void destroyContext();
    void recoverContext();         // after EGL_CONTEXT_LOST
    void onSurfaceSized();
    void setError(const std::string& msg);

    // ── shared between threads (guarded by m_mtx) ────────────────────────────
    std::mutex              m_mtx;
    std::condition_variable m_cv;       // wakes the render thread
    std::condition_variable m_ackCv;    // wakes setWindow() callers
    bool            m_stop          = false;
    bool            m_paused        = false;
    ANativeWindow*  m_pendingWindow = nullptr;
    int             m_pendingW      = 0, m_pendingH = 0;
    uint32_t        m_windowGen     = 0;   // bumped by setWindow()
    uint32_t        m_appliedGen    = 0;   // set by the render thread
    std::vector<TouchEvt> m_touchQueue;
    std::string     m_lastError;

    std::thread     m_thread;

    // ── render-thread state ──────────────────────────────────────────────────
    ANativeWindow* m_window     = nullptr;   // we hold one reference
    EGLDisplay m_display    = EGL_NO_DISPLAY;
    EGLSurface m_surface    = EGL_NO_SURFACE;
    EGLContext m_context    = EGL_NO_CONTEXT;
    EGLConfig  m_eglConfig  = nullptr;

    GamePhase    m_phase   = GamePhase::MAIN_MENU;
    EngineConfig m_cfg;
    bool         m_gameReady    = false;   // game systems built
    bool         m_timerReset   = true;
    bool         m_contextLost  = false;
    bool         m_surfaceLost  = false;
    int          m_frameCount   = 0;
    GamePhase    m_resumePhase  = GamePhase::CHAPTER_1_HOME;   // phase to return to from PAUSED
    bool         m_prevPause    = false, m_prevInv = false, m_prevUse = false;
    float        m_time = 0.0f;
    bool         m_grannyRevealed = false, m_endingStarted = false;
    float        m_sirenFlash = 0.0f;
    float        m_hbTimer = 0.0f;
    float        m_nextAmb = 10.0f;
    unsigned     m_ambSeed = 7u;
    void updateAudio(float dt);
    void drawViewModel();
    float        m_puzzleCloseTimer = 0.0f;
    std::atomic<bool> m_quit{false};
    std::atomic<bool> m_releaseInput{false};   // set by pause(): drop held touches/buttons     // edge detection for buttons
};

} // namespace TheWarden
