#include "Engine.h"
#include "Logger.h"
#include "Timer.h"
#include "InputManager.h"
#include "GameState.h"
#include "Renderer.h"
#include "World.h"
#include "Player.h"
#include "Granny.h"
#include "UI.h"
#include "ChapterManager.h"
#include "AudioManager.h"
#include <cmath>
#include "AssetManager.h"
#include "ResourceCache.h"
#include "PuzzleManager.h"
#include "InteractionSystem.h"
#include "Settings.h"
#include "Cutscene.h"
#include <memory>
#include <chrono>
#include <algorithm>
#include <pthread.h>
#include <sys/resource.h>

namespace TheWarden {

// ── Internal sub-systems ──────────────────────────────────────────────────────
static Timer            g_timer;
Renderer         g_renderer;
static World            g_world;
static Player           g_player;
static Granny           g_granny;
static HUD              g_hud;
static MainMenu         g_mainMenu;
static PauseMenu        g_pauseMenu;
static TouchControls    g_touch;
static DialogueUI       g_dialogue;
static InventoryUI      g_inventory;
static EndingScreen     g_ending;
static CutsceneSystem   g_cut;
static Cutscene makeIntroCutscene();
static Cutscene makeWakeCutscene();
static Cutscene makeEndingCutscene();

// Touch events are produced by the UI thread faster than we could ever need;
// bound the queue so a stalled render thread cannot grow it without limit.
static constexpr size_t kMaxQueuedTouches = 512;

// Frame pacing: eglSwapInterval(1) normally throttles us to the display
// refresh rate.  Some devices/emulators ignore it, which would turn the render
// loop into a busy loop that burns CPU and battery.  If a frame completes in
// less than kMinFrameMs we sleep up to kTargetFrameMs (~60 fps).
static constexpr int kMinFrameMs    = 4;
static constexpr int kTargetFrameMs = 16;

// ── Singleton ─────────────────────────────────────────────────────────────────
Engine& Engine::getInstance() {
    static Engine inst;
    return inst;
}

static const char* eglErrorName(EGLint e) {
    switch (e) {
    case EGL_SUCCESS:             return "EGL_SUCCESS";
    case EGL_NOT_INITIALIZED:     return "EGL_NOT_INITIALIZED";
    case EGL_BAD_ACCESS:          return "EGL_BAD_ACCESS";
    case EGL_BAD_ALLOC:           return "EGL_BAD_ALLOC";
    case EGL_BAD_ATTRIBUTE:       return "EGL_BAD_ATTRIBUTE";
    case EGL_BAD_CONFIG:          return "EGL_BAD_CONFIG";
    case EGL_BAD_CONTEXT:         return "EGL_BAD_CONTEXT";
    case EGL_BAD_CURRENT_SURFACE: return "EGL_BAD_CURRENT_SURFACE";
    case EGL_BAD_DISPLAY:         return "EGL_BAD_DISPLAY";
    case EGL_BAD_MATCH:           return "EGL_BAD_MATCH";
    case EGL_BAD_NATIVE_PIXMAP:   return "EGL_BAD_NATIVE_PIXMAP";
    case EGL_BAD_NATIVE_WINDOW:   return "EGL_BAD_NATIVE_WINDOW";
    case EGL_BAD_PARAMETER:       return "EGL_BAD_PARAMETER";
    case EGL_BAD_SURFACE:         return "EGL_BAD_SURFACE";
    case EGL_CONTEXT_LOST:        return "EGL_CONTEXT_LOST";
    default:                      return "EGL_?";
    }
}

void Engine::setError(const std::string& msg) {
    LOGE("FATAL: %s", msg.c_str());
    std::lock_guard<std::mutex> lk(m_mtx);
    if (m_lastError.empty()) m_lastError = msg;
}

std::string Engine::getLastError() {
    std::lock_guard<std::mutex> lk(m_mtx);
    return m_lastError;
}

// ══════════════════════════════════════════════════════════════════════════════
//  Thread-safe API (UI / JNI thread)
// ══════════════════════════════════════════════════════════════════════════════

bool Engine::start(const EngineConfig& cfg) {
    if (m_thread.joinable()) { LOGW("Engine::start: already running"); return true; }
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        m_stop       = false;
        m_paused     = false;
        m_windowGen  = m_appliedGen = 0;
        m_pendingWindow = nullptr;
        m_touchQueue.clear();
        m_lastError.clear();
    }
    m_cfg = cfg;
    m_thread = std::thread([this]() { threadMain(); });
    LOGI("Engine::start");
    return true;
}

void Engine::stop() {
    if (!m_thread.joinable()) return;
    LOGI("Engine::stop");
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        m_stop = true;
    }
    m_cv.notify_all();
    m_thread.join();
    std::lock_guard<std::mutex> lk(m_mtx);
    if (m_pendingWindow) { ANativeWindow_release(m_pendingWindow); m_pendingWindow = nullptr; }
}

void Engine::setWindow(ANativeWindow* window, int width, int height) {
    std::unique_lock<std::mutex> lk(m_mtx);
    if (!m_thread.joinable()) {
        // Nobody to hand the window to -- do not leak the reference.
        if (window) ANativeWindow_release(window);
        return;
    }
    if (m_pendingWindow) ANativeWindow_release(m_pendingWindow);  // superseded, never used
    m_pendingWindow = window;
    m_pendingW = width;
    m_pendingH = height;
    const uint32_t myGen = ++m_windowGen;
    m_cv.notify_all();

    if (!window) {
        // Surface is going away: Android requires that we stop using the native
        // window before surfaceDestroyed() returns.  Wait for the render thread
        // to detach EGL and release it.
        bool ok = m_ackCv.wait_for(lk, std::chrono::seconds(2),
                                   [&]() { return m_appliedGen >= myGen || m_stop; });
        if (!ok) LOGW("setWindow(null): render thread did not acknowledge within 2 s");
    }
}

void Engine::pause() {
    LOGI("Engine::pause");
    m_releaseInput = true;
    { std::lock_guard<std::mutex> lk(m_mtx); m_paused = true; }
    AudioManager::get().setSuspended(true);       // no sound in the background
    m_cv.notify_all();
}

void Engine::resume() {
    LOGI("Engine::resume");
    { std::lock_guard<std::mutex> lk(m_mtx); m_paused = false; }
    AudioManager::get().setSuspended(false);
    m_cv.notify_all();
}

void Engine::onTouchDown(int id, float x, float y) {
    std::lock_guard<std::mutex> lk(m_mtx);
    if (!m_thread.joinable() || m_touchQueue.size() >= kMaxQueuedTouches) return;
    m_touchQueue.push_back({TouchEvt::DOWN, id, x, y});
}
void Engine::onTouchMove(int id, float x, float y) {
    std::lock_guard<std::mutex> lk(m_mtx);
    if (!m_thread.joinable() || m_touchQueue.size() >= kMaxQueuedTouches) return;
    // Coalesce consecutive moves of the same pointer.
    if (!m_touchQueue.empty()) {
        TouchEvt& last = m_touchQueue.back();
        if (last.kind == TouchEvt::MOVE && last.id == id) { last.x = x; last.y = y; return; }
    }
    m_touchQueue.push_back({TouchEvt::MOVE, id, x, y});
}
void Engine::onTouchUp(int id, float x, float y) {
    std::lock_guard<std::mutex> lk(m_mtx);
    if (!m_thread.joinable()) return;
    m_touchQueue.push_back({TouchEvt::UP, id, x, y});   // never dropped: would leave a stuck touch
}

// ══════════════════════════════════════════════════════════════════════════════
//  EGL (render thread only)
// ══════════════════════════════════════════════════════════════════════════════

bool Engine::ensureContext() {
    if (m_display == EGL_NO_DISPLAY) {
        m_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (m_display == EGL_NO_DISPLAY) { setError("eglGetDisplay failed"); return false; }
        EGLint maj = 0, min = 0;
        if (!eglInitialize(m_display, &maj, &min)) {
            setError(std::string("eglInitialize failed: ") + eglErrorName(eglGetError()));
            m_display = EGL_NO_DISPLAY;
            return false;
        }
        LOGI("EGL %d.%d  vendor=%s", maj, min, eglQueryString(m_display, EGL_VENDOR));
        eglBindAPI(EGL_OPENGL_ES_API);
    }

    if (m_context != EGL_NO_CONTEXT) return true;

    // Try the preferred config first, then progressively simpler ones so that
    // low-end GPUs without a 24-bit depth buffer still work.
    struct Try { EGLint r, g, b, depth; const char* name; };
    const Try tries[] = {
        {8, 8, 8, 24, "RGB888 + D24"},
        {8, 8, 8, 16, "RGB888 + D16"},
        {5, 6, 5, 16, "RGB565 + D16"},
    };
    m_eglConfig = nullptr;
    for (const Try& t : tries) {
        const EGLint attribs[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
            EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
            EGL_RED_SIZE,   t.r,
            EGL_GREEN_SIZE, t.g,
            EGL_BLUE_SIZE,  t.b,
            EGL_DEPTH_SIZE, t.depth,
            EGL_NONE
        };
        EGLConfig cfg = nullptr;
        EGLint num = 0;
        if (eglChooseConfig(m_display, attribs, &cfg, 1, &num) && num > 0) {
            m_eglConfig = cfg;
            LOGI("EGL config chosen: %s", t.name);
            break;
        }
    }
    if (!m_eglConfig) {
        setError("No OpenGL ES 3.0 EGL config available on this device");
        return false;
    }

    const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    m_context = eglCreateContext(m_display, m_eglConfig, EGL_NO_CONTEXT, ctxAttribs);
    if (m_context == EGL_NO_CONTEXT) {
        setError(std::string("eglCreateContext(GLES 3) failed: ") + eglErrorName(eglGetError()));
        return false;
    }
    return true;
}

// Destroy only the window surface.  Context + display + GPU resources survive.
void Engine::destroySurface() {
    if (m_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (m_surface != EGL_NO_SURFACE) eglDestroySurface(m_display, m_surface);
    }
    m_surface = EGL_NO_SURFACE;
}

bool Engine::createSurface(ANativeWindow* window) {
    if (m_display == EGL_NO_DISPLAY || !m_eglConfig || m_context == EGL_NO_CONTEXT) {
        LOGE("createSurface: EGL not initialised");
        return false;
    }
    destroySurface();

    EGLint format = 0;
    eglGetConfigAttrib(m_display, m_eglConfig, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);

    m_surface = eglCreateWindowSurface(m_display, m_eglConfig, (EGLNativeWindowType)window, nullptr);
    if (m_surface == EGL_NO_SURFACE) {
        LOGE("createSurface: eglCreateWindowSurface failed (%s)", eglErrorName(eglGetError()));
        return false;
    }
    if (!eglMakeCurrent(m_display, m_surface, m_surface, m_context)) {
        EGLint err = eglGetError();
        LOGE("createSurface: eglMakeCurrent failed (%s)", eglErrorName(err));
        eglDestroySurface(m_display, m_surface);
        m_surface = EGL_NO_SURFACE;
        if (err == EGL_CONTEXT_LOST) m_contextLost = true;
        return false;
    }
    // Vsync: this is what paces the render loop.
    if (!eglSwapInterval(m_display, 1))
        LOGW("eglSwapInterval(1) failed (%s) -- using software frame limiter", eglErrorName(eglGetError()));

    m_surfaceLost = false;
    onSurfaceSized();
    return true;
}

// Re-read the size of the current EGL surface and propagate it.
void Engine::onSurfaceSized() {
    if (m_surface == EGL_NO_SURFACE) return;
    EGLint w = 0, h = 0;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH,  &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);
    if (w <= 0 || h <= 0) { LOGW("EGL surface reports size %dx%d", w, h); return; }
    m_cfg.screenWidth  = w;
    m_cfg.screenHeight = h;
    InputManager::get().setScreenSize(w, h);
    if (g_renderer.isReady()) g_renderer.resize(w, h);
    LOGI("EGL surface ready: %d x %d", w, h);
}

void Engine::destroyContext() {
    if (m_display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (m_surface != EGL_NO_SURFACE) { eglDestroySurface(m_display, m_surface); m_surface = EGL_NO_SURFACE; }
    if (m_context != EGL_NO_CONTEXT) { eglDestroyContext(m_display, m_context); m_context = EGL_NO_CONTEXT; }
}

// The GL context was lost (GPU reset / driver teardown).  Every GL object is
// gone: rebuild the context and re-create the renderer's GPU resources.
void Engine::recoverContext() {
    LOGW("EGL context lost -- recreating context and GPU resources");
    m_contextLost = false;
    g_renderer.abandon();               // names are invalid, do not call glDelete*
    destroyContext();
    if (!ensureContext()) return;
    if (m_window && createSurface(m_window)) {
        RenderConfig rcfg;
        rcfg.width  = m_cfg.screenWidth;
        rcfg.height = m_cfg.screenHeight;
        if (!g_renderer.init(rcfg)) setError("Renderer re-init after context loss failed");
        m_timerReset = true;
    }
}

// ══════════════════════════════════════════════════════════════════════════════
//  Game initialisation (render thread, GL context current)
// ══════════════════════════════════════════════════════════════════════════════

bool Engine::initGame() {
    LOGI("Engine::initGame");

    AssetManager::get().logAssetReport();

    RenderConfig rcfg;
    rcfg.width  = m_cfg.screenWidth;
    rcfg.height = m_cfg.screenHeight;
    if (!g_renderer.init(rcfg)) {
        setError("Renderer initialisation failed: " + g_renderer.lastError() +
                 " -- see logcat tag TheWarden");
        // Keep going: the frame loop shows a solid error colour instead of black.
    } else if (!g_renderer.lastError().empty()) {
        setError(g_renderer.lastError());    // e.g. fallback shader in use
    }

    if (!AudioManager::get().init())
        LOGW("Audio unavailable -- continuing without sound");
    Settings::get().apply();     // volumes / look sensitivity from settings.cfg

    // ---- world <-> actor hooks (set once; they query the current World) ----
    g_player.resolveMove = [](const vec3& o, const vec3& n) { return g_world.resolveCollision(o, n, 0.35f); };
    g_player.groundHeight = [](const vec3& p) { return g_world.groundY(p); };
    g_granny.resolveMove = [](const vec3& o, const vec3& n) {
        vec3 r = g_world.resolveCollision(o, n, 0.4f); r.y = g_world.groundY(r); return r; };
    g_granny.lineOfSight = [](const vec3& a, const vec3& b) { return g_world.segmentClear(a, b); };
    g_granny.findPath    = [](const vec3& a, const vec3& b, std::vector<vec3>& out) { return g_world.findPath(a, b, out); };
    g_granny.onMoved     = [](const vec3& p) { g_world.openDoorsNear(p, 1.6f); };

    g_player.onFootstep = [](vec3 p, float noise) {
        const bool under = g_world.isUndergroundPos(p);
        AudioManager::get().playSound(under ? SoundID::SFX_FOOTSTEP_CONCRETE : SoundID::SFX_FOOTSTEP_WOOD, 0.35f + 0.35f * noise);
    };
    g_granny.onPlayerCaught = [&]() {
        AudioManager::get().playSound(SoundID::SFX_PLAYER_HIT, 1.0f);
        InteractionSystem::get().ejectFromHiding(g_player);     // dragged out of a locker
        g_player.takeDamage(40.0f);
        g_renderer.flashScreen({1,0,0,0.6f}, 0.3f);
        g_renderer.setBlur(0.8f);
    };

    InteractionSystem::get().notify = [&](const std::string& m) { g_hud.showAlert(m, 2.5f); };
    InteractionSystem::get().onStation = [&](int idx) {
        PuzzleManager::get().activatePuzzle(idx);
        m_puzzleCloseTimer = 0.0f;
    };
    InteractionSystem::get().onLore = [&](const std::string& text) {
        std::vector<DialogueLine> lines = { {"Note", text, 6.0f} };
        g_dialogue.playSequence(lines, nullptr);
    };
    InteractionSystem::get().onNote = [&](int item) {
        const char* txt =
            item == (int)ItemID::ITEM_NOTE_A ? "Scratched into the wall: 4 - 7 - 9 - 1." :
            item == (int)ItemID::ITEM_NOTE_B ? "A torn page: SAFE -- turn the dials to 3, 7, 2." :
                                               "Radio log: tune to 88.5. Gate override code 1987.";
        std::vector<DialogueLine> lines = { {"Note", txt, 5.0f} };
        g_dialogue.playSequence(lines, nullptr);
    };

    ChapterManager::get().onChapterStart = [&](int ch) {
        if (ch == 5) {                       // woken up in the underground cell
            g_player.setPosition({-3.0f, -5.0f, 105.0f});
            g_player.getCamera()->setYaw(0.0f);
            g_granny.isActive = true;
            playCutscene(makeWakeCutscene(), nullptr);
            setPhase(GamePhase::CHAPTER_5_CELL);
            SaveSystem::get().save();
        }
    };

    GameState::get().reset();
    resetGameWorld();

    // Wiring menus
    g_mainMenu.onNewGame  = [&]() {
        resetGameWorld();
        setPhase(GamePhase::CHAPTER_1_HOME);
        playCutscene(makeIntroCutscene(), [&]() { ChapterManager::get().triggerChapter(1); });
    };
    g_mainMenu.onContinue = [&]() {
        if (SaveSystem::get().load()) applyLoadedState();
        else g_hud.showAlert("No saved game", 2.0f);
    };

    g_pauseMenu.onResume   = [&]() { setPhase(m_resumePhase); };
    g_pauseMenu.onMainMenu = [&]() { g_inventory.close(); setPhase(GamePhase::MAIN_MENU); };
    g_pauseMenu.onQuit     = [&]() { m_quit = true; };

    g_mainMenu.onQuit = [&]() { m_quit = true; };

    g_ending.onRestart  = [&]() {                       // CONTINUE after game over
        if (SaveSystem::get().hasSave() && SaveSystem::get().load()) applyLoadedState();
        else setPhase(GamePhase::MAIN_MENU);
    };
    g_ending.onMainMenu = [&]() { setPhase(GamePhase::MAIN_MENU); };

    g_inventory.onUse = [&](int item) {
        if (item >= (int)ItemID::ITEM_NOTE_A && item <= (int)ItemID::ITEM_NOTE_C) {
            g_inventory.close();
            if (InteractionSystem::get().onNote) InteractionSystem::get().onNote(item);
        } else if (item == (int)ItemID::ITEM_FLASHLIGHT) {
            g_hud.showAlert(GameState::get().flashlightOn ? "Flashlight on" : "Flashlight off", 1.2f);
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
        }
    };
    g_player.onFootstep = [&](vec3 p, float loud) { g_granny.hearSound(p, loud); };

    ChapterManager::get().onObjectiveUpdate = [&](const std::string& t) {
        g_hud.showObjective(t);
    };
    ChapterManager::get().onDialogue = [&](const std::vector<DialogueLine>& lines,
                                            std::function<void()> cb) {
        g_dialogue.playSequence(lines, cb);
    };

    ChapterManager::get().init();
    setPhase(GamePhase::MAIN_MENU);

    m_timerReset = true;
    m_gameReady  = true;
    LOGI("Engine ready");
    return true;
}

// Decorative models, kept clear of every interactable.
static void populateWorldProps() {
    std::vector<vec3> reserved;
    InteractionSystem::get().positions(reserved);
    g_world.populateProps(reserved);
}

// ── Audio director: ambience, music, heartbeat, random one-shots (presentation only) ──
void Engine::updateAudio(float dt) {
    auto& au = AudioManager::get();
    switch (m_phase) {
    case GamePhase::MAIN_MENU:
        au.stopSound(SoundID::AMB_SCHOOL_NIGHT); au.stopSound(SoundID::AMB_UNDERGROUND); au.stopSound(SoundID::MUS_CHASE);
        au.playSound(SoundID::MUS_MENU, 0.6f);
        return;
    case GamePhase::PAUSED:
        return;
    case GamePhase::GAME_OVER: case GamePhase::ENDING:
        au.stopAll(); return;
    default: break;
    }
    au.stopSound(SoundID::MUS_MENU);
    const bool under = g_world.isUndergroundPos(g_player.getPosition());
    au.stopSound(under ? SoundID::AMB_SCHOOL_NIGHT : SoundID::AMB_UNDERGROUND);
    au.playSound(under ? SoundID::AMB_UNDERGROUND : SoundID::AMB_SCHOOL_NIGHT, 0.55f);

    const bool chased = g_granny.isActive && g_granny.isChasingPlayer();
    if (chased) {
        au.playSound(SoundID::MUS_CHASE, 0.7f);
        m_hbTimer -= dt;
        if (m_hbTimer <= 0.0f) { au.playSound(SoundID::SFX_HEARTBEAT, 0.9f); m_hbTimer = 1.0f; }
    } else {
        au.stopSound(SoundID::MUS_CHASE);
        m_hbTimer = 0.0f;
    }
    m_nextAmb -= dt;
    if (m_nextAmb <= 0.0f) {
        m_ambSeed = m_ambSeed * 1664525u + 1013904223u;
        au.playSound((m_ambSeed >> 16) & 1 ? SoundID::SFX_AMB_CREAK : SoundID::SFX_AMB_DRIP, 0.5f);
        m_nextAmb = 9.0f + (float)((m_ambSeed >> 8) & 0xFF) / 255.0f * 14.0f;
    }
}

// First-person arm holding the flashlight (only once the player owns it).
void Engine::drawViewModel() {
    if (!GameState::get().inventory.test((size_t)ItemID::ITEM_FLASHLIGHT)) return;
    if (g_player.isHiding() || PuzzleManager::get().isActive()) return;
    const Mesh* arm = ResourceCache::get().mesh("player_arm");
    if (!arm) return;                                          // optional asset
    Camera* cam = g_player.getCamera();
    vec3 f = cam->getForward(), r = cam->getRight(), u = r.cross(f);
    float bob = g_player.isMoving() ? std::sin(m_time * 7.0f) * 0.012f : std::sin(m_time * 1.5f) * 0.003f;
    vec3 pos = cam->getPosition() + f * 0.5f + r * 0.23f + u * (-0.21f + bob);
    mat4 M = mat4::fromBasis(r * -1.0f, u, f, pos) * mat4::rotateY(0.12f);
    g_renderer.setLights(nullptr, 0);
    g_renderer.setMaterial(ResourceCache::get().texture("textures/characters"), Renderer::MapMode::MESH, 1.0f, 0.45f);
    g_renderer.drawViewModel(*arm, M, {1, 1, 1, 1});
    g_renderer.clearMaterial();
}

void Engine::playCutscene(const Cutscene& c, std::function<void()> onDone) {
    g_cut.play(c, std::move(onDone));
    if (!c.lines.empty()) g_dialogue.playSequence(c.lines, nullptr);
}

static Cutscene makeIntroCutscene() {
    Cutscene c;
    // Starts in the (lit) entrance hall and drifts towards where the player will stand.
    c.keys = { {{-3.5f, 2.7f, 0.8f}, 0.55f, -0.14f, 5.0f},
               {{ 1.5f, 2.1f, 2.0f}, 0.15f, -0.06f, 4.0f},
               {{ 2.5f, 1.65f, 3.0f}, 0.00f,  0.00f, 1.0f} };
    c.lines = { {"NARRATOR", "Night falls over the old school. Everyone said it was abandoned.", 4.0f},
                {"NARRATOR", "Tonight, something inside is wide awake.", 3.5f} };
    c.fadeIn = 1.2f; c.fadeOut = 0.8f;
    return c;
}

static Cutscene makeWakeCutscene() {
    Cutscene c;
    c.keys = { {{-3.0f, -4.55f, 105.5f}, 0.0f, 1.05f, 3.0f},      // lying on the floor, looking at the ceiling
               {{-3.0f, -3.35f, 105.0f}, 0.0f, 0.00f, 1.0f} };    // standing up
    c.fadeIn = 2.2f; c.fadeOut = 0.0f;
    return c;
}

static Cutscene makeEndingCutscene() {
    Cutscene c;
    c.keys = { {{5.0f, 1.7f, -33.0f}, 0.0f,  0.05f, 5.0f},
               {{5.0f, 3.2f, -27.0f}, 0.0f, -0.15f, 4.0f} };
    c.lines = { {"NARRATOR", "Sirens echo across the yard. The gates swing open.", 4.0f},
                {"NARRATOR", "Blue lights flood the school. It is finally over.", 4.0f} };
    c.fadeIn = 0.6f; c.fadeOut = 1.6f;
    return c;
}

void Engine::resetGameWorld() {
    m_grannyRevealed = false; m_endingStarted = false;
    GameState::get().reset();
    PuzzleManager::get().deactivatePuzzle();
    g_world.build();
    // Spawn on the floor: Player adds eye height (1.65 m) for the camera.
    g_player.init({0.0f, 0.0f, 2.0f});
    g_player.getCamera()->setYaw(0.0f);

    // Granny patrols the school (the pathfinder routes her through doorways).
    std::vector<PatrolNode> patrol = {
        {{ 2.5f, 0,  6}, 2.0f}, {{12, 0, 25}, 1.5f}, {{-12, 0, 20}, 2.0f}, {{12, 0, 25}, 1.0f},
        {{12, 0, 40}, 1.5f}, {{-12, 0, 36}, 2.0f}, {{12, 0, 40}, 1.0f}, {{12, 0, 50}, 2.0f},
        {{-12, 0, 50}, 2.0f}, {{12, 0, 50}, 1.0f}, {{12, 0, 40}, 1.0f}, {{12, 0, 25}, 1.0f},
    };
    g_granny.init({12.0f, 0.0f, 25.0f}, patrol);
    g_granny.setBaseBoundaryZ(g_world.getUndergroundBoundaryZ());
    g_granny.isActive = false;            // wakes up in chapter 5

    PuzzleManager::get().init();
    for (int i = 0; i < NUM_PUZZLES; ++i) {
        PuzzleBase* pz = PuzzleManager::get().getPuzzle(i);
        if (!pz) continue;
        auto old = pz->onSolve;
        pz->onSolve = [this, old, i]() { if (old) old(); onPuzzleSolved(i); };
    }
    InteractionSystem::get().build(g_world);
    populateWorldProps();
    m_puzzleCloseTimer = 0.0f;
    m_resumePhase = GamePhase::CHAPTER_1_HOME;
}

void Engine::onPuzzleSolved(int idx) {
    auto& gs = GameState::get();
    auto& inter = InteractionSystem::get();
    LOGI("onPuzzleSolved(%d)", idx);
    m_puzzleCloseTimer = 1.4f;                         // overlay closes itself

    if (idx == 0)  g_player.pickUpItem(ItemID::ITEM_KEY_CELL_BLOCK);    // key from the pipes
    if (idx == 13) g_player.pickUpItem(ItemID::ITEM_KEY_MAIN_GATE);     // door mechanism releases the gate key

    if (idx < NUM_STUDENTS) {                           // puzzle i frees student i
        gs.students[idx].rescued = true;
        inter.rescueStudent(idx);
        for (auto& d : g_world.doors)
            if (d.cellIndex == idx) { d.locked = false; d.open = true; }
        int n = gs.studentsRescued();
        g_hud.showAlert(gs.students[idx].name + " rescued! (" + std::to_string(n) + "/10)", 3.0f);
        g_hud.showObjective("Rescue the students (" + std::to_string(n) + "/10).");
        AudioManager::get().playSound(SoundID::SFX_PUZZLE_SUCCESS, 1.0f);
    } else {
        g_hud.showAlert("Solved: " + gs.puzzles[idx].name, 2.5f);
    }
    if (idx == 12) ChapterManager::get().triggerChapter(7);   // radio -> police call -> final chase
    g_player.saveCheckpoint();
    SaveSystem::get().save();
}

void Engine::closePuzzle() { PuzzleManager::get().deactivatePuzzle(); m_puzzleCloseTimer = 0.0f; }

void Engine::applyLoadedState() {
    auto& gs = GameState::get();
    g_world.build();
    PuzzleManager::get().deactivatePuzzle();
    g_player.init({5.0f, -5.0f, 76.0f});
    g_player.getCamera()->setYaw(0.0f);
    g_granny.init({12.0f, 0.0f, 25.0f}, std::vector<PatrolNode>{{{2.5f,0,6},2.0f},{{12,0,25},1.5f},{{12,0,40},1.5f}});
    g_granny.setBaseBoundaryZ(g_world.getUndergroundBoundaryZ());
    g_granny.isActive = true;
    PuzzleManager::get().init();
    for (int i = 0; i < NUM_PUZZLES; ++i) {
        PuzzleBase* pz = PuzzleManager::get().getPuzzle(i);
        if (!pz) continue;
        auto old = pz->onSolve;
        pz->onSolve = [this, old, i]() { if (old) old(); onPuzzleSolved(i); };
    }
    for (int i = 0; i < NUM_PUZZLES; ++i) if (gs.puzzles[i].solved) PuzzleManager::get().markSolved(i);
    for (auto& d : g_world.doors)
        if (d.cellIndex >= 0 && gs.students[d.cellIndex].rescued) { d.locked = false; d.open = true; }
    InteractionSystem::get().build(g_world);   // syncs collected pickups / rescued students
    populateWorldProps();
    setPhase(GamePhase::CHAPTER_5_CELL);
    g_hud.showObjective("Rescue the students (" + std::to_string(gs.studentsRescued()) + "/10).");
}

// ══════════════════════════════════════════════════════════════════════════════
//  Render thread
// ══════════════════════════════════════════════════════════════════════════════

void Engine::applyPendingWindow() {
    ANativeWindow* win = nullptr;
    int w = 0, h = 0;
    uint32_t gen = 0;
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_windowGen == m_appliedGen) return;
        win = m_pendingWindow;
        m_pendingWindow = nullptr;
        w = m_pendingW; h = m_pendingH;
        gen = m_windowGen;
    }
    LOGI("applyPendingWindow: window=%p %dx%d", (void*)win, w, h);

    if (win && win == m_window) {
        // Same native window, new size (resize / rotation): keep the EGL surface.
        ANativeWindow_release(win);            // we already own a reference
        if (m_surface != EGL_NO_SURFACE) onSurfaceSized();
        else if (!createSurface(m_window)) LOGW("surface re-creation failed");
    } else {
        // Window replaced or removed: detach from the old one first.
        destroySurface();
        if (m_window) { ANativeWindow_release(m_window); m_window = nullptr; }
        m_window = win;
        if (m_window) {
            if (m_contextLost) recoverContext();
            if (ensureContext() && createSurface(m_window)) {
                if (!m_gameReady) initGame();
                else if (!g_renderer.isReady()) {
                    RenderConfig rcfg;
                    rcfg.width  = m_cfg.screenWidth;
                    rcfg.height = m_cfg.screenHeight;
                    g_renderer.init(rcfg);
                }
                m_timerReset = true;
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        m_appliedGen = gen;
    }
    m_ackCv.notify_all();
}

void Engine::drainTouches() {
    if (m_releaseInput.exchange(false)) InputManager::get().releaseAll();
    std::vector<TouchEvt> local;
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        local.swap(m_touchQueue);
    }
    if (!m_gameReady) return;
    for (const TouchEvt& e : local) dispatchTouch(e);
}

void Engine::dispatchTouch(const TouchEvt& e) {
    switch (e.kind) {
    case TouchEvt::DOWN: {
        const vec2 ui = g_renderer.screenToUI(e.x, e.y);          // default UI canvas (render resets it)
        if (g_cut.active() && m_phase != GamePhase::MAIN_MENU) {
            if (g_cut.hitSkip(ui.x, ui.y)) { g_dialogue.skipAll(); g_cut.skip(); }
            else if (g_dialogue.isPlaying()) g_dialogue.onTouch();
            return;
        }
        // A puzzle overlay owns the screen.  Its authored 1080x1920 canvas region (80,230,920,900)
        // is fitted into the screen, so map the touch back through the same transform.
        if (PuzzleManager::get().isActive() && m_phase != GamePhase::PAUSED &&
            m_phase != GamePhase::MAIN_MENU && !g_dialogue.isPlaying()) {
            const float W = (float)m_cfg.screenWidth, H = (float)m_cfg.screenHeight;
            const float S = std::min(W / 920.0f, H / 900.0f);
            const float vx = (e.x - ((W - 920.0f * S) * 0.5f - 80.0f * S)) / S;
            const float vy = (e.y - ((H - 900.0f * S) * 0.5f - 230.0f * S)) / S;
            if (vx >= 390 && vx <= 690 && vy >= 1010 && vy <= 1090) closePuzzle();
            else if (m_puzzleCloseTimer <= 0.0f) PuzzleManager::get().onInteract((int)vx, (int)vy);
            return;
        }
        if (m_phase == GamePhase::MAIN_MENU) { g_mainMenu.onTouch(ui.x, ui.y); return; }
        if (m_phase == GamePhase::GAME_OVER || m_phase == GamePhase::ENDING) { g_ending.onTouch(ui.x, ui.y); return; }
        if (g_dialogue.isPlaying()) {
            if (g_dialogue.hitSkip(ui.x, ui.y)) g_dialogue.skipAll(); else g_dialogue.onTouch();
            return;
        }
        if (m_phase == GamePhase::PAUSED) { g_pauseMenu.onTouch(ui.x, ui.y); return; }
        if (g_inventory.isOpen()) { g_inventory.onTouch(ui.x, ui.y); return; }
        InputManager::get().onTouchDown(e.id, e.x, e.y);
        break;
    }
    case TouchEvt::MOVE: InputManager::get().onTouchMove(e.id, e.x, e.y); break;
    case TouchEvt::UP:   InputManager::get().onTouchUp  (e.id, e.x, e.y); break;
    }
}

void Engine::runFrame(bool& frameOk) {
    frameOk = false;
    float dt = g_timer.tick();                       // already capped at 0.1 s
    if (m_timerReset) { dt = 0.016f; m_timerReset = false; }

    drainTouches();
    if (m_gameReady) update(dt);
    render();
    frameOk = true;
}

void Engine::threadMain() {
    pthread_setname_np(pthread_self(), "WardenRender");
    setpriority(PRIO_PROCESS, 0, -4);   // ~THREAD_PRIORITY_DISPLAY; failure is harmless
    LOGI("render thread started");

    using Clock = std::chrono::steady_clock;

    for (;;) {
        // ── Sleep until there is something to do ─────────────────────────────
        // (no busy loop while paused / without a surface)
        {
            std::unique_lock<std::mutex> lk(m_mtx);
            m_cv.wait(lk, [&]() {
                return m_stop ||
                       m_windowGen != m_appliedGen ||
                       (m_surface != EGL_NO_SURFACE && !m_paused);
            });
            if (m_stop) break;
        }

        applyPendingWindow();
        if (m_contextLost) recoverContext();

        bool paused;
        { std::lock_guard<std::mutex> lk(m_mtx); paused = m_paused; }
        if (paused || m_surface == EGL_NO_SURFACE) {
            // A surface can be lost without a Java callback (e.g. swap error):
            // try to get it back if we still own a window.
            if (!paused && m_surface == EGL_NO_SURFACE && m_window && m_surfaceLost) {
                if (!createSurface(m_window)) m_surfaceLost = false;   // wait for a new window
            }
            continue;
        }

        // ── One frame ────────────────────────────────────────────────────────
        const auto t0 = Clock::now();
        bool ok = false;
        runFrame(ok);

        if (m_surfaceLost && m_window) {
            LOGW("EGL surface lost -- recreating");
            destroySurface();
            if (!createSurface(m_window)) { m_surfaceLost = false; /* wait for a new window */ }
        }

        // Software frame limiter (see kMinFrameMs).
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0);
        if (elapsed.count() < kMinFrameMs)
            std::this_thread::sleep_for(std::chrono::milliseconds(kTargetFrameMs) - elapsed);
    }

    teardown();
    LOGI("render thread exiting");
}

void Engine::teardown() {
    if (m_display != EGL_NO_DISPLAY && m_context != EGL_NO_CONTEXT) {
        // GL objects can only be deleted with a current context.
        bool current = false;
        if (m_surface != EGL_NO_SURFACE)
            current = eglMakeCurrent(m_display, m_surface, m_surface, m_context) == EGL_TRUE;
        else
            current = eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, m_context) == EGL_TRUE;
        if (current) g_renderer.shutdown();
        else         g_renderer.abandon();   // context dies with eglDestroyContext below
    } else {
        g_renderer.abandon();
    }
    AudioManager::get().shutdown();
    destroyContext();
    if (m_display != EGL_NO_DISPLAY) { eglTerminate(m_display); m_display = EGL_NO_DISPLAY; }
    m_eglConfig = nullptr;
    if (m_window) { ANativeWindow_release(m_window); m_window = nullptr; }
    {
        std::lock_guard<std::mutex> lk(m_mtx);
        if (m_pendingWindow) { ANativeWindow_release(m_pendingWindow); m_pendingWindow = nullptr; }
        m_appliedGen = m_windowGen;
    }
    m_ackCv.notify_all();
    m_gameReady = false;
}

// ── Update ────────────────────────────────────────────────────────────────────
void Engine::update(float dt) {
    auto& state = GameState::get();
    m_time += dt;
    g_renderer.updateEffects(dt);
    g_dialogue.update(dt);
    updateAudio(dt);

    if (g_cut.active() && m_phase != GamePhase::MAIN_MENU) {          // world is frozen during cutscenes
        g_cut.update(dt, g_dialogue.isPlaying());
        if (m_endingStarted) {                                       // police lights
            m_sirenFlash -= dt;
            if (m_sirenFlash <= 0.0f) {
                static bool red = false; red = !red; m_sirenFlash = 0.45f;
                g_renderer.flashScreen(red ? vec4{0.9f, 0.1f, 0.1f, 0.22f} : vec4{0.1f, 0.2f, 0.95f, 0.22f}, 0.3f);
            }
        }
        InputManager::get().endFrame();
        return;
    }

    switch (m_phase) {
    case GamePhase::MAIN_MENU:
        g_mainMenu.update(dt);
        break;

    case GamePhase::PAUSED: {
        bool pausePressed = InputManager::get().isButtonPressed(Button::PAUSE);
        if (pausePressed && !m_prevPause) setPhase(m_resumePhase);
        m_prevPause = pausePressed;
        break;
    }

    case GamePhase::GAME_OVER:
    case GamePhase::ENDING:
        g_ending.update(dt);
        break;

    default: {
        // Pause / inventory buttons (rising-edge detection done here because
        // InputManager::update() refreshes its "previous" state before us).
        bool pausePressed = InputManager::get().isButtonPressed(Button::PAUSE);
        bool invPressed   = InputManager::get().isButtonPressed(Button::INVENTORY);
        if (pausePressed && !m_prevPause) { m_resumePhase = m_phase; setPhase(GamePhase::PAUSED); }
        if (invPressed && !m_prevInv && !g_dialogue.isPlaying()) g_inventory.toggle();
        m_prevPause = pausePressed; m_prevInv = invPressed;
        if (m_phase == GamePhase::PAUSED) break;

        // USE button (rising edge): doors, pickups, lockers, puzzle stations
        bool usePressed = InputManager::get().isButtonPressed(Button::INTERACT);
        bool puzzleOpen = PuzzleManager::get().isActive();
        if (usePressed && !m_prevUse && !puzzleOpen && !g_dialogue.isPlaying() && !g_inventory.isOpen())
            InteractionSystem::get().interact(g_player, g_world);
        m_prevUse = usePressed;

        if (puzzleOpen) {
            PuzzleManager::get().update(dt);
            if (m_puzzleCloseTimer > 0.0f) {
                m_puzzleCloseTimer -= dt;
                if (m_puzzleCloseTimer <= 0.0f) closePuzzle();
            }
        } else {
            std::string pr = InteractionSystem::get().prompt(g_player, g_world);
            if (!pr.empty() && !g_dialogue.isPlaying()) g_hud.showHint(pr, 0.2f);
            g_player.update(dt);
        }
        g_world.update(dt);
        g_hud.update(dt);
        {
            HudStatus hs;
            hs.noise = g_player.isAirborne() ? 2 : g_player.isRunning() ? 2 : g_player.isMoving() ? 1 : 0;
            hs.hidden = g_player.isHiding(); hs.crouched = g_player.isCrouching();
            hs.grannyActive = g_granny.isActive;
            const GrannyState gsx = g_granny.getState();
            hs.grannyAlert = (gsx == GrannyState::CHASE || gsx == GrannyState::ALERT) ? 2 : g_granny.getAwareness() > 0.3f ? 1 : (gsx == GrannyState::INVESTIGATE || gsx == GrannyState::SEARCH || gsx == GrannyState::ALERT) ? 1 : 0;
            hs.health = g_player.getHealth();
            g_hud.setStatus(hs);
            GameState::get().playTime += dt;
        }
        g_granny.setPlayerStealth(g_player.isCrouching(), GameState::get().inventory.test((size_t)ItemID::ITEM_FLASHLIGHT) && GameState::get().flashlightOn);
        g_granny.update(dt,
            g_player.getPosition(),
            !g_player.isHiding(),
            g_player.currentNoise(),
            g_player.isHiding());

        // Chapter manager
        ChapterManager::get().update(dt);

        // First time she notices the player: short cinematic
        if (!m_grannyRevealed && g_granny.isActive && g_granny.getState() == GrannyState::ALERT) {
            m_grannyRevealed = true;
            const vec3 cp = g_player.getCamera()->getPosition(), gp = g_granny.getPosition() + vec3{0, 1.5f, 0};
            const vec3 d = gp - cp; const float hz = std::sqrt(d.x * d.x + d.z * d.z);
            Cutscene c;
            c.keys = { {cp, g_player.getCamera()->getYaw(), g_player.getCamera()->getPitch(), 0.9f},
                       {cp, std::atan2(d.x, d.z), std::atan2(d.y, hz), 1.1f} };
            c.fadeIn = 0.0f; c.fadeOut = 0.0f;
            AudioManager::get().playSound(SoundID::SFX_GRANNY_ALERT, 1.0f);
            g_renderer.flashScreen({1, 0, 0, 0.35f}, 0.4f);
            playCutscene(c, nullptr);
            InputManager::get().releaseAll();
        }

        // Win/lose
        if (g_player.isDead()) {
            AudioManager::get().playSound(SoundID::SFX_PLAYER_FAINT, 1.0f);
            g_ending.show(EndingScreen::Type::GAME_OVER);
            setPhase(GamePhase::GAME_OVER);
        }
        if (state.gateOpen && state.policeCalled && !m_endingStarted) {
            m_endingStarted = true;
            AudioManager::get().playSound(SoundID::SFX_POLICE_SIREN, 1.0f);
            playCutscene(makeEndingCutscene(), [&]() {
                g_ending.playTime = GameState::get().playTime;
                g_ending.show(EndingScreen::Type::VICTORY);
                setPhase(GamePhase::ENDING);
            });
        }
        break;
    }
    }
    InputManager::get().endFrame();   // after everything has read this frame's input
}

// ── Render ────────────────────────────────────────────────────────────────────
void Engine::render() {
    // Guard: need a valid display AND surface before making any GL calls
    if (m_display == EGL_NO_DISPLAY || m_surface == EGL_NO_SURFACE)
        return;

    if (!g_renderer.isReady()) {
        // Renderer failed to initialise: show a solid dark-red screen rather
        // than a black one so the failure is obvious (details are in logcat and
        // MainActivity shows Engine::getLastError()).
        glViewport(0, 0, m_cfg.screenWidth, m_cfg.screenHeight);
        glClearColor(0.35f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        g_renderer.beginFrame(0.016f);

        switch (m_phase) {
        case GamePhase::MAIN_MENU:
            g_mainMenu.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
            break;

        case GamePhase::GAME_OVER:
        case GamePhase::ENDING:
            g_ending.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
            break;

        default:                      // gameplay phases and PAUSED (drawn over the scene)
            g_renderer.setCamera(g_player.getCamera());
            g_renderer.setFlashlight(GameState::get().inventory.test((size_t)ItemID::ITEM_FLASHLIGHT) &&
                                     GameState::get().flashlightOn && Settings::get().flashlightCone());
            g_world.render(g_renderer);
            InteractionSystem::get().render(g_renderer, m_time);
            g_granny.render();
            drawViewModel();
            if (!PuzzleManager::get().isActive() && !g_cut.active()) {
                g_hud.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
                g_touch.render(g_renderer, g_player.isCrouching());
            }
            if (PuzzleManager::get().isActive()) {
                // Puzzle screens are authored in a 1080x1920 canvas; fit the puzzle region into the screen.
                g_renderer.resetUICanvas();
                g_renderer.drawRect(0, 0, g_renderer.uiWidth(), g_renderer.uiHeight(), {0.0f, 0.0f, 0.0f, 0.72f});
                g_renderer.setUIFit(80.0f, 230.0f, 920.0f, 900.0f);
                PuzzleManager::get().render();
                if (m_puzzleCloseTimer > 0.0f)
                    g_renderer.drawText("SOLVED!", 400, 330, 44.0f, {0.3f, 1.0f, 0.4f, 1.0f});
                g_renderer.drawRect(390, 1010, 300, 80, {0.45f, 0.12f, 0.12f, 0.95f});
                g_renderer.drawText("CLOSE", 470, 1035, 30.0f, {1, 1, 1, 1});
                g_renderer.resetUICanvas();
            }
            if (g_inventory.isOpen())
                g_inventory.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
            if (g_cut.active()) g_cut.render(g_renderer);
            if (g_dialogue.isPlaying())
                g_dialogue.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
            if (m_phase == GamePhase::PAUSED)
                g_pauseMenu.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
            break;
        }

        g_renderer.endFrame();
    }

    if (m_frameCount < 3) {
        ++m_frameCount;
        LOGI("first frames: frame %d drawn (phase %d, %dx%d)", m_frameCount, (int)m_phase,
             m_cfg.screenWidth, m_cfg.screenHeight);
    }

    // eglSwapBuffers fails if the surface or context was lost.
    if (eglSwapBuffers(m_display, m_surface) == EGL_FALSE) {
        EGLint err = eglGetError();
        LOGW("eglSwapBuffers failed: %s", eglErrorName(err));
        if (err == EGL_CONTEXT_LOST || err == EGL_BAD_CONTEXT) m_contextLost = true;
        else                                                  m_surfaceLost = true;
    }
}

// ── Phase ─────────────────────────────────────────────────────────────────────
void Engine::setPhase(GamePhase phase) {
    m_phase = phase;
    LOGI("Phase -> %d", (int)phase);
}

} // namespace TheWarden
