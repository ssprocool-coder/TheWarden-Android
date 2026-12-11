#pragma once
#include "Math.h"
#include "Renderer.h"
#include "GameState.h"
#include <string>
#include <vector>
#include <functional>

namespace TheWarden {

// ── Touch Controls ────────────────────────────────────────────────────────────
class TouchControls {
public:
    void render(Renderer& rend, int screenW, int screenH);
    // Joystick visual
    vec2 joystickBase   = {0.18f, 0.78f};
    float joystickRad   = 0.09f;
    vec2 joystickKnob   = {0.0f, 0.0f};
    void setKnobOffset(const vec2& off) { m_knobOff = off; }
private:
    vec2 m_knobOff;
};

// ── HUD ───────────────────────────────────────────────────────────────────────
class HUD {
public:
    void update(float dt);
    void render(Renderer& rend, int screenW, int screenH);

    void showObjective(const std::string& text, float duration = 4.0f);
    void showHint     (const std::string& text, float duration = 3.0f);
    void showAlert    (const std::string& text, float duration = 2.0f);

private:
    std::string m_objective, m_hint, m_alert;
    float m_objTimer = 0, m_hintTimer = 0, m_alertTimer = 0;

    void drawHealthBar(Renderer& rend, float w, float h, float hp);
    void drawItemCount(Renderer& rend, float w, float h);
};

// ── Main Menu ─────────────────────────────────────────────────────────────────
class MainMenu {
public:
    void update(float dt);
    void render(Renderer& rend, int w, int h);
    void onTouch(float x, float y);

    std::function<void()> onNewGame;
    std::function<void()> onContinue;
    std::function<void()> onSettings;
    std::function<void()> onQuit;

private:
    int  m_selected  = -1;
    float m_animTime = 0.0f;
};

// ── Pause Menu ────────────────────────────────────────────────────────────────
class PauseMenu {
public:
    void render(Renderer& rend, int w, int h);
    void onTouch(float x, float y);

    std::function<void()> onResume;
    std::function<void()> onMainMenu;
    std::function<void()> onQuit;
};

// ── Dialogue UI ───────────────────────────────────────────────────────────────
struct DialogueLine {
    std::string speaker;
    std::string text;
    float       duration = 4.0f;
};

class DialogueUI {
public:
    void playSequence(const std::vector<DialogueLine>& lines,
                      std::function<void()> onDone = nullptr);
    void update(float dt);
    void render(Renderer& rend, int w, int h);
    bool isPlaying() const { return m_playing; }
    void onTouch();   // advance on tap

private:
    std::vector<DialogueLine> m_lines;
    int   m_lineIdx  = 0;
    float m_timer    = 0.0f;
    bool  m_playing  = false;
    std::function<void()> m_onDone;
    float m_typeTimer= 0.0f;
    int   m_charReveal = 0;
    void advance();   // internal: move to next dialogue line
};

// ── Inventory UI ──────────────────────────────────────────────────────────────
class InventoryUI {
public:
    void toggle() { m_open = !m_open; }
    bool isOpen() const { return m_open; }
    void render(Renderer& rend, int w, int h);
    void onTouch(float x, float y, int& outSelected);
private:
    bool m_open = false;
    int  m_hoveredSlot = -1;
};

// ── Game-Over / Ending screen ─────────────────────────────────────────────────
class EndingScreen {
public:
    enum class Type { GAME_OVER, VICTORY };

    void show(Type t);
    void update(float dt);
    void render(Renderer& rend, int w, int h);
    bool isDone() const { return m_done; }
    void onTouch();

    std::function<void()> onRestart;
    std::function<void()> onMainMenu;

private:
    Type  m_type   = Type::GAME_OVER;
    bool  m_active = false;
    bool  m_done   = false;
    float m_timer  = 0.0f;
    int   m_phase  = 0;   // ending animation phase
};

} // namespace TheWarden
