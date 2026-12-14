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
#include "PuzzleManager.h"
#include <memory>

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

// ── Singleton ─────────────────────────────────────────────────────────────────
Engine& Engine::getInstance() {
    static Engine inst;
    return inst;
}

// ── EGL helpers ───────────────────────────────────────────────────────────────

// Destroy only the window surface.  Context + display + GPU resources survive.
void Engine::destroySurface() {
    if (m_display != EGL_NO_DISPLAY && m_surface != EGL_NO_SURFACE) {
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroySurface(m_display, m_surface);
        m_surface = EGL_NO_SURFACE;
    }
}

// Create a new window surface using the stored EGL config.
bool Engine::createSurface(ANativeWindow* window) {
    if (m_display == EGL_NO_DISPLAY || m_eglConfig == nullptr) {
        LOGE("createSurface: EGL not initialised");
        return false;
    }
    destroySurface();

    EGLint format;
    eglGetConfigAttrib(m_display, m_eglConfig, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);

    m_surface = eglCreateWindowSurface(m_display, m_eglConfig, window, nullptr);
    if (m_surface == EGL_NO_SURFACE) {
        LOGE("createSurface: eglCreateWindowSurface failed (err %d)", eglGetError());
        return false;
    }

    if (!eglMakeCurrent(m_display, m_surface, m_surface, m_context)) {
        LOGE("createSurface: eglMakeCurrent failed (err %d)", eglGetError());
        eglDestroySurface(m_display, m_surface);
        m_surface = EGL_NO_SURFACE;
        return false;
    }

    EGLint w, h;
    eglQuerySurface(m_display, m_surface, EGL_WIDTH,  &w);
    eglQuerySurface(m_display, m_surface, EGL_HEIGHT, &h);
    m_cfg.screenWidth  = w;
    m_cfg.screenHeight = h;
    LOGI("EGL surface (re)created: %d x %d", w, h);
    return true;
}

// Called by JNI whenever Android gives us a new Surface (first time or after resume).
void Engine::handleSurfaceChanged(ANativeWindow* window, int w, int h) {
    (void)w; (void)h;
    if (m_display == EGL_NO_DISPLAY) return; // full init not done yet
    if (createSurface(window)) {
        InputManager::get().setScreenSize(m_cfg.screenWidth, m_cfg.screenHeight);
        m_running = true;
        LOGI("Surface updated — engine running");
    } else {
        LOGE("Surface update failed — engine paused");
    }
}

// ── Full EGL initialisation (first-time only) ─────────────────────────────────
bool Engine::initEGL(ANativeWindow* window) {
    m_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (m_display == EGL_NO_DISPLAY) { LOGE("No EGL display"); return false; }

    if (!eglInitialize(m_display, nullptr, nullptr)) {
        LOGE("eglInitialize failed");
        return false;
    }

    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RED_SIZE,   8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE,  8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };
    EGLConfig cfg;
    EGLint numCfg = 0;
    eglChooseConfig(m_display, attribs, &cfg, 1, &numCfg);
    if (!numCfg) { LOGE("No EGL config"); return false; }

    m_eglConfig = cfg;  // store so we can recreate surfaces later

    const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    m_context = eglCreateContext(m_display, cfg, EGL_NO_CONTEXT, ctxAttribs);
    if (m_context == EGL_NO_CONTEXT) { LOGE("No EGL context"); return false; }

    if (!createSurface(window)) return false;

    LOGI("EGL initialised: %d x %d", m_cfg.screenWidth, m_cfg.screenHeight);
    return true;
}

void Engine::destroyEGL() {
    if (m_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (m_context != EGL_NO_CONTEXT) eglDestroyContext(m_display, m_context);
        if (m_surface != EGL_NO_SURFACE) eglDestroySurface(m_display, m_surface);
        eglTerminate(m_display);
    }
    m_display   = EGL_NO_DISPLAY;
    m_surface   = EGL_NO_SURFACE;
    m_context   = EGL_NO_CONTEXT;
    m_eglConfig = nullptr;
}

// ── Init ──────────────────────────────────────────────────────────────────────
bool Engine::init(ANativeWindow* window, const EngineConfig& cfg) {
    m_cfg = cfg;
    LOGI("Engine::init");

    if (!initEGL(window)) return false;

    InputManager::get().setScreenSize(m_cfg.screenWidth, m_cfg.screenHeight);

    RenderConfig rcfg;
    rcfg.width  = m_cfg.screenWidth;
    rcfg.height = m_cfg.screenHeight;
    if (!g_renderer.init(rcfg)) { LOGE("Renderer init failed"); return false; }

    AudioManager::get().init();

    g_world.build();
    g_player.init({0.0f, 0.0f, 2.0f});
    g_player.onFootstep = [&](vec3 position, float intensity) {
        Room* room = g_world.getRoomAt(position);
        const bool woodFloor = room &&
            (room->type == RoomType::CLASSROOM || room->type == RoomType::OFFICE);
        AudioManager::get().playSound(
            woodFloor ? SoundID::SFX_FOOTSTEP_WOOD : SoundID::SFX_FOOTSTEP_CONCRETE,
            intensity);
    };

    // Setup Granny patrol
    std::vector<PatrolNode> patrol = {
        {{  5, 0,  5}, 2.0f},
        {{ 15, 0,  5}, 1.5f},
        {{ 15, 0, 20}, 2.0f},
        {{  5, 0, 20}, 1.5f},
        {{  0, 0, 10}, 2.0f},
    };
    g_granny.init({10.0f, 0.0f, 10.0f}, patrol);
    g_granny.setBaseBoundaryZ(g_world.getUndergroundBoundaryZ());
    g_granny.onPlayerCaught = [&]() {
        AudioManager::get().playSound(SoundID::SFX_GRANNY_BAT_SWING, 1.0f);
        AudioManager::get().playSound(SoundID::SFX_PLAYER_HIT, 1.0f);
        g_player.takeDamage(40.0f);
        g_renderer.flashScreen({1,0,0,0.6f}, 0.3f);
        g_renderer.setBlur(0.8f);
    };

    // Wiring menus
    g_mainMenu.onNewGame  = [&]() {
        GameState::get().reset();
        ChapterManager::get().triggerChapter(1);
        setPhase(GamePhase::CHAPTER_1_HOME);
    };
    g_mainMenu.onContinue = [&]() {
        if (SaveSystem::get().load()) setPhase(GamePhase::CHAPTER_5_CELL);
    };

    g_ending.onRestart  = [&]() { setPhase(GamePhase::MAIN_MENU); }; 
    g_ending.onMainMenu = [&]() { setPhase(GamePhase::MAIN_MENU); };

    ChapterManager::get().onObjectiveUpdate = [&](const std::string& t) {
        g_hud.showObjective(t);
    };
    ChapterManager::get().onDialogue = [&](const std::vector<DialogueLine>& lines,
                                            std::function<void()> cb) {
        g_dialogue.playSequence(lines, cb);
    };

    ChapterManager::get().init();
    setPhase(GamePhase::MAIN_MENU);

    g_timer.reset();
    m_running = true;
    LOGI("Engine ready");
    return true;
}

// ── Update ────────────────────────────────────────────────────────────────────
void Engine::update(float dt) {
    if (!m_running) return;

    auto& state = GameState::get();
    InputManager::get().update(dt);
    g_renderer.updateEffects(dt);
    g_dialogue.update(dt);

    switch (m_phase) {
    case GamePhase::MAIN_MENU:
        g_mainMenu.update(dt);
        break;

    case GamePhase::PAUSED:
        break;

    case GamePhase::GAME_OVER:
    case GamePhase::ENDING:
        g_ending.update(dt);
        if (g_ending.isDone()) setPhase(GamePhase::MAIN_MENU);
        break;

    default: {
        // Gameplay
        g_player.update(dt);
        g_world.update(dt);
        g_hud.update(dt);
        g_granny.update(dt,
            g_player.getPosition(),
            !g_player.isHiding(),
            g_player.isMoving() ? 0.8f : 0.0f,
            g_player.isHiding());
        const int grannyState = static_cast<int>(g_granny.getState());
        if (grannyState != m_lastGrannyAudioState) {
            if (grannyState == static_cast<int>(GrannyState::ALERT) ||
                grannyState == static_cast<int>(GrannyState::CHASE))
                AudioManager::get().playSound(SoundID::SFX_GRANNY_ALERT, 0.8f);
            m_lastGrannyAudioState = grannyState;
        }
        m_grannyStepAudioTimer += dt;
        const vec3 grannyPosition = g_granny.getPosition();
        if (g_granny.isActive && m_grannyStepAudioTimer >= 0.55f &&
            (!m_hasGrannyAudioPosition ||
             (grannyPosition - m_lastGrannyAudioPosition).length() > 0.2f)) {
            AudioManager::get().playSound(SoundID::SFX_GRANNY_WALK, 0.5f);
            m_lastGrannyAudioPosition = grannyPosition;
            m_hasGrannyAudioPosition = true;
            m_grannyStepAudioTimer = 0.0f;
        }
        const bool underground = g_world.isUndergroundPos(g_player.getPosition());
        const SoundID ambience = underground ? SoundID::AMB_UNDERGROUND : SoundID::AMB_SCHOOL_NIGHT;
        const SoundID otherAmbience = underground ? SoundID::AMB_SCHOOL_NIGHT : SoundID::AMB_UNDERGROUND;
        AudioManager::get().stopSound(otherAmbience);
        AudioManager::get().playSound(ambience, 0.55f, true);
        if (g_granny.isChasingPlayer()) {
            AudioManager::get().playSound(SoundID::MUS_CHASE, 0.75f, true);
            if (!m_chaseAudioActive)
                AudioManager::get().playSound(SoundID::SFX_HEARTBEAT, 0.85f);
            m_chaseAudioActive = true;
        } else {
            AudioManager::get().stopSound(SoundID::MUS_CHASE);
            m_chaseAudioActive = false;
        }
        m_ambientAudioTimer += dt;
        if (m_ambientAudioTimer >= 18.0f) {
            AudioManager::get().playSound(
                m_nextAmbientCreak ? SoundID::SFX_AMB_CREAK : SoundID::SFX_AMB_DRIP, 0.35f);
            m_nextAmbientCreak = !m_nextAmbientCreak;
            m_ambientAudioTimer = 0.0f;
        }

        // Chapter manager
        ChapterManager::get().update(dt);

        // Win/lose
        if (g_player.isDead()) {
            AudioManager::get().playSound(SoundID::SFX_PLAYER_FAINT, 0.8f);
            g_ending.show(EndingScreen::Type::GAME_OVER);
            setPhase(GamePhase::GAME_OVER);
        }
        if (state.gateOpen && state.policeCalled) {
            g_ending.show(EndingScreen::Type::VICTORY);
            setPhase(GamePhase::ENDING);
        }
        break;
    }
    }
}

// ── Render ────────────────────────────────────────────────────────────────────
void Engine::render() {
    // Guard: need a valid display AND surface before making any GL calls
    if (!m_running || m_display == EGL_NO_DISPLAY || m_surface == EGL_NO_SURFACE)
        return;

    g_renderer.beginFrame(0.016f);

    switch (m_phase) {
    case GamePhase::MAIN_MENU:
        g_mainMenu.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        break;

    case GamePhase::GAME_OVER:
    case GamePhase::ENDING:
        g_ending.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        break;

    default:
        g_renderer.setCamera(g_player.getCamera());
        g_world.render(g_renderer);
        g_granny.render();
        g_hud.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        g_touch.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        if (g_inventory.isOpen())
            g_inventory.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        if (g_dialogue.isPlaying())
            g_dialogue.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        if (m_phase == GamePhase::PAUSED)
            g_pauseMenu.render(g_renderer, m_cfg.screenWidth, m_cfg.screenHeight);
        break;
    }

    g_renderer.endFrame();

    // eglSwapBuffers can fail if the surface was lost (e.g. app going to background
    // before onPause fires).  Treat failure as a signal to stop rendering.
    if (eglSwapBuffers(m_display, m_surface) == EGL_FALSE) {
        EGLint err = eglGetError();
        if (err == EGL_BAD_SURFACE || err == EGL_BAD_NATIVE_WINDOW ||
            err == EGL_CONTEXT_LOST) {
            LOGW("eglSwapBuffers failed (err %d) — pausing render", err);
            m_running = false;
        }
    }
}

// ── Touch ─────────────────────────────────────────────────────────────────────
void Engine::onTouchDown(int id, float x, float y) {
    InputManager::get().onTouchDown(id, x, y);

    if (m_phase == GamePhase::MAIN_MENU) {
        g_mainMenu.onTouch(x / m_cfg.screenWidth, y / m_cfg.screenHeight);
        return;
    }
    if (g_dialogue.isPlaying()) { g_dialogue.onTouch(); return; }
    if (m_phase == GamePhase::PAUSED) { g_pauseMenu.onTouch(x, y); return; }
}
void Engine::onTouchMove(int id, float x, float y) {
    InputManager::get().onTouchMove(id, x, y);
}
void Engine::onTouchUp(int id, float x, float y) {
    InputManager::get().onTouchUp(id, x, y);
}

// ── Phase ─────────────────────────────────────────────────────────────────────
void Engine::setPhase(GamePhase phase) {
    m_phase = phase;
    if (phase == GamePhase::MAIN_MENU) {
        AudioManager::get().stopSound(SoundID::MUS_CHASE);
        AudioManager::get().stopSound(SoundID::AMB_SCHOOL_NIGHT);
        AudioManager::get().stopSound(SoundID::AMB_UNDERGROUND);
        AudioManager::get().playSound(SoundID::MUS_MENU, 0.65f, true);
        m_chaseAudioActive = false;
    } else {
        AudioManager::get().stopSound(SoundID::MUS_MENU);
    }
    LOGI("Phase -> %d", (int)phase);
}

// ── Lifecycle ─────────────────────────────────────────────────────────────────
// pause(): called when Activity.onPause fires.  Stop rendering; Android will
// destroy the Surface shortly after, but the EGL context stays alive.
void Engine::pause() {
    m_running = false;
    AudioManager::get().setSuspended(true);
    // Detach from the surface so Android can safely destroy the native window.
    if (m_display != EGL_NO_DISPLAY)
        eglMakeCurrent(m_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
}

// resume(): called when Activity.onResume fires.  The new Surface arrives
// moments later via handleSurfaceChanged(), which re-enables rendering.
void Engine::resume() {
    g_timer.reset();
    AudioManager::get().setSuspended(false);
    // Do NOT set m_running = true here.  We have no surface yet —
    // handleSurfaceChanged() will set m_running once the surface is ready.
}

void Engine::shutdown() {
    const bool contextCurrent =
        m_display != EGL_NO_DISPLAY &&
        m_surface != EGL_NO_SURFACE &&
        m_context != EGL_NO_CONTEXT &&
        eglMakeCurrent(m_display, m_surface, m_surface, m_context);

    AudioManager::get().shutdown();
    if (contextCurrent) {
        g_renderer.shutdown();
    } else {
        LOGW("No current EGL context during shutdown; abandoning GL objects");
        g_renderer.abandon();
    }
    destroyEGL();
    m_running = false;
}

} // namespace TheWarden
