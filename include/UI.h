#pragma once
#include "Math.h"
#include "Renderer.h"
#include "GameState.h"
#include <string>
#include <vector>
#include <functional>

namespace TheWarden {

// All screens are laid out in UI units (see Renderer::resetUICanvas): the screen is 720 units tall
// in landscape and (W/H*720) wide.  Each screen builds its button rectangles from the same layout
// function for drawing and for hit-testing, and receives touches already converted to UI units.

struct UIButton {
    float x = 0, y = 0, w = 0, h = 0;
    std::string label;
    bool  enabled = true;
    bool  hit(float px, float py) const { return enabled && px >= x && px <= x + w && py >= y && py <= y + h; }
};
void drawUIButton(Renderer& r, const UIButton& b, const vec4& tint, float textSize = 26.0f);
void drawUIPanel (Renderer& r, float x, float y, float w, float h, float alpha = 0.95f);

// ── Touch controls (movement stick + action buttons) ─────────────────────────
class TouchControls {
public:
    void render(Renderer& rend, bool crouched);
};

// ── HUD ──────────────────────────────────────────────────────────────────────
struct HudStatus {
    int  noise = 0;            // 0 quiet, 1 walking, 2 running/jumping
    bool hidden = false;
    bool crouched = false;
    bool grannyActive = false;
    int  grannyAlert = 0;      // 0 none, 1 investigating/searching, 2 chasing
    float grannyDist = 99.0f;
    float health = 100.0f;
};

class HUD {
public:
    void update(float dt);
    void render(Renderer& rend, int screenW, int screenH);

    void showObjective(const std::string& text, float duration = 6.0f);
    void showHint     (const std::string& text, float duration = 3.0f);
    void showAlert    (const std::string& text, float duration = 2.0f);
    void setStatus(const HudStatus& s) { m_status = s; }

private:
    std::string m_objective, m_hint, m_alert;
    float m_objTimer = 0, m_hintTimer = 0, m_alertTimer = 0;
    HudStatus m_status;
    float m_time = 0;
    void drawHealthBar(Renderer& rend, float x, float y, float w, float hp);
};

// ── Settings ─────────────────────────────────────────────────────────────────
class SettingsMenu {
public:
    void open()  { m_open = true; }
    void close();
    bool isOpen() const { return m_open; }
    void render(Renderer& rend);
    bool onTouch(float ux, float uy);          // true if consumed
    std::function<void()> onClose;
private:
    bool  m_open = false;
    float m_uw = 1280, m_uh = 720;
    struct Row { float y; };
    UIButton minus(int row) const, plus(int row) const, bar(int row) const, back() const;
    float rowY(int row) const { return m_uh * 0.5f - 200.0f + row * 62.0f; }
    float panelX() const { return m_uw * 0.5f - 400.0f; }
};

// ── Main Menu ────────────────────────────────────────────────────────────────
class MainMenu {
public:
    void update(float dt);
    void render(Renderer& rend, int w, int h);
    void onTouch(float ux, float uy);           // UI units

    std::function<void()> onNewGame;
    std::function<void()> onContinue;
    std::function<void()> onSettings;
    std::function<void()> onQuit;
    SettingsMenu settings;
private:
    float m_animTime = 0.0f;
    float m_uw = 1280, m_uh = 720;
    std::vector<UIButton> buttons() const;
};

// ── Pause Menu ───────────────────────────────────────────────────────────────
class PauseMenu {
public:
    void render(Renderer& rend, int w, int h);
    void onTouch(float ux, float uy);           // UI units
    std::function<void()> onResume;
    std::function<void()> onMainMenu;
    std::function<void()> onQuit;
    SettingsMenu settings;
private:
    float m_uw = 1280, m_uh = 720;
    std::vector<UIButton> buttons() const;
};

// ── Dialogue UI ──────────────────────────────────────────────────────────────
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
    bool hitSkip(float ux, float uy) const;   // SKIP button (UI units)
    void skipAll();   // skip the whole sequence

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

// ── Inventory UI ─────────────────────────────────────────────────────────────
class InventoryUI {
public:
    void toggle() { m_open = !m_open; m_selected = -1; }
    void close()  { m_open = false; }
    bool isOpen() const { return m_open; }
    void render(Renderer& rend, int w, int h);
    void onTouch(float ux, float uy);           // UI units
    std::function<void(int item)> onUse;        // USE / READ / TOGGLE pressed for an item
private:
    bool  m_open = false;
    int   m_selected = -1;
    float m_uw = 1280, m_uh = 720;
    UIButton slot(int i) const;
    UIButton useButton() const, closeButton() const;
};

// ── Game-Over / Ending screen ────────────────────────────────────────────────
class EndingScreen {
public:
    enum class Type { GAME_OVER, VICTORY };
    void show(Type t);
    void update(float dt);
    void render(Renderer& rend, int w, int h);
    bool isDone() const { return m_done; }
    void onTouch(float ux, float uy);           // UI units
    std::function<void()> onRestart;            // CONTINUE / retry
    std::function<void()> onMainMenu;
    float playTime = 0.0f;                      // shown on the victory screen
private:
    Type  m_type   = Type::GAME_OVER;
    bool  m_active = false;
    bool  m_done   = false;
    float m_timer  = 0.0f;
    int   m_phase  = 0;
    float m_uw = 1280, m_uh = 720;
};

} // namespace TheWarden
