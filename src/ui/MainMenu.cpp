#include "UI.h"
#include "GameState.h"
#include "AudioManager.h"
#include "Logger.h"
#include "ResourceCache.h"
#include <cmath>

namespace TheWarden {

// ── TouchControls ─────────────────────────────────────────────────────────────
void TouchControls::render(Renderer& rend, int screenW, int screenH) {
    float w = (float)screenW, h = (float)screenH;

    // Joystick outer ring
    float jcx = w * joystickBase.x;
    float jcy = h * joystickBase.y;
    float jr  = w * joystickRad;
    const Texture* icons = ResourceCache::get().texture("ui/icons");
    if (icons) rend.drawIcon(29, jcx - jr, jcy - jr, jr * 2.0f, {1,1,1,0.4f});
    else {
        rend.drawCircle(jcx, jcy, jr,      {1.0f,1.0f,1.0f,0.12f});
        rend.drawCircle(jcx, jcy, jr*0.9f, {0.0f,0.0f,0.0f,0.10f});
    }

    // Joystick knob
    float kx = jcx + m_knobOff.x * jr;
    float ky = jcy + m_knobOff.y * jr;
    if (icons) rend.drawIcon(30, kx - jr*0.38f, ky - jr*0.38f, jr*0.76f, {1,1,1,0.5f});
    else rend.drawCircle(kx, ky, jr*0.38f, {1.0f,1.0f,1.0f,0.30f});

    // Button labels
    struct Btn { float x; float y; float w; float h; const char* label; };
    Btn btns[] = {
        {w*0.72f, h*0.68f, w*0.12f, h*0.07f, "USE"},
        {w*0.72f, h*0.77f, w*0.12f, h*0.07f, "DUCK"},
        {w*0.84f, h*0.68f, w*0.12f, h*0.07f, "RUN"},
        {w*0.84f, h*0.77f, w*0.12f, h*0.07f, "BAG"},
        {w*0.84f, h*0.04f, w*0.12f, h*0.07f, "II"},
    };
    const Texture* button = ResourceCache::get().texture("ui/button");
    for (auto& b : btns) {
        rend.drawImageOr(button, b.x, b.y, b.w, b.h, {1,1,1,0.65f}, {1.0f,1.0f,1.0f,0.16f});
        rend.drawText(b.label, b.x + b.w*0.25f, b.y + b.h*0.28f, 15.0f, {1,1,1,0.9f});
    }
}

// ── MainMenu ──────────────────────────────────────────────────────────────────
void MainMenu::update(float dt) {
    m_animTime += dt;
}

void MainMenu::render(Renderer& rend, int w, int h) {
    float fw = (float)w, fh = (float)h;

    rend.drawImageOr(ResourceCache::get().texture("ui/menu_bg"),
                     0, 0, fw, fh, {1,1,1,1}, {0.02f,0.02f,0.03f,1.0f});

    // Title
    float pulse = 0.85f + 0.15f * std::sin(m_animTime * 1.8f);
    rend.drawImageOr(ResourceCache::get().texture("ui/panel"),
                     fw*0.10f, fh*0.12f, fw*0.80f, fh*0.12f,
                     {1,1,1,0.8f}, {0.1f,0.0f,0.0f,0.9f});
    rend.drawText("THE WARDEN", fw*0.22f, fh*0.145f, 36.0f, {pulse,0.1f,0.1f,1.0f});
    rend.drawText("A Horror Survival Game", fw*0.28f, fh*0.218f, 16.0f, {0.6f,0.5f,0.5f,0.9f});

    // Menu buttons
    struct Item { float y; const char* label; vec4 col; };
    Item items[] = {
        {fh*0.42f, "NEW GAME",  {0.7f,0.10f,0.10f,0.90f}},
        {fh*0.52f, "CONTINUE",  {0.20f,0.20f,0.25f,0.90f}},
        {fh*0.62f, "SETTINGS",  {0.18f,0.18f,0.22f,0.90f}},
        {fh*0.72f, "QUIT",      {0.12f,0.12f,0.14f,0.90f}},
    };
    const Texture* button = ResourceCache::get().texture("ui/button");
    for (auto& it : items) {
        const vec4 tint = {std::min(1.0f, it.col.x*2.2f+0.35f),
                           std::min(1.0f, it.col.y*2.2f+0.35f),
                           std::min(1.0f, it.col.z*2.2f+0.35f), 0.95f};
        rend.drawImageOr(button, fw*0.20f, it.y, fw*0.60f, fh*0.075f,
                         tint, it.col);
        rend.drawText(it.label, fw*0.35f, it.y + fh*0.022f, 22.0f, {1,1,1,1});
    }

    rend.drawText("Touch to select", fw*0.34f, fh*0.88f, 14.0f, {0.5f,0.5f,0.5f,0.7f});
}

void MainMenu::onTouch(float nx, float ny) {
    AudioManager::get().playSound(SoundID::SFX_UI_CLICK, 0.8f);
    // ny in 0-1 normalised
    if (ny >= 0.42f && ny <= 0.495f) { if (onNewGame)  onNewGame();  return; }
    if (ny >= 0.52f && ny <= 0.595f) { if (onContinue) onContinue(); return; }
    if (ny >= 0.72f && ny <= 0.795f) { if (onQuit)     onQuit();     return; }
}

// ── PauseMenu ─────────────────────────────────────────────────────────────────
void PauseMenu::render(Renderer& rend, int w, int h) {
    float fw = (float)w, fh = (float)h;
    rend.drawImageOr(ResourceCache::get().texture("ui/panel"),
                     fw*0.15f, fh*0.25f, fw*0.70f, fh*0.50f,
                     {1,1,1,0.95f}, {0.04f,0.04f,0.06f,0.94f});
    rend.drawText("PAUSED", fw*0.37f, fh*0.28f, 28.0f, {0.9f,0.9f,0.9f,1.0f});

    struct Btn { float y; const char* lbl; };
    Btn btns[] = {
        {fh*0.38f, "RESUME"},
        {fh*0.48f, "MAIN MENU"},
        {fh*0.58f, "QUIT"},
    };
    const Texture* button = ResourceCache::get().texture("ui/button");
    for (auto& b : btns) {
        rend.drawImageOr(button, fw*0.28f, b.y, fw*0.44f, fh*0.07f,
                         {1,1,1,0.92f}, {0.20f,0.20f,0.25f,0.92f});
        rend.drawText(b.lbl, fw*0.38f, b.y+fh*0.022f, 20.0f, {1,1,1,1});
    }
}

void PauseMenu::onTouch(float /*x*/, float y) {
    float h = 1.0f; // normalised — pass raw screen y and divide in caller if needed
    AudioManager::get().playSound(SoundID::SFX_UI_CLICK, 0.7f);
    (void)y; (void)h;
    if (onResume) onResume();
}

// ── InventoryUI ───────────────────────────────────────────────────────────────
void InventoryUI::render(Renderer& rend, int w, int h) {
    if (!m_open) return;
    float fw = (float)w, fh = (float)h;
    rend.drawImageOr(ResourceCache::get().texture("ui/panel"),
                     fw*0.05f, fh*0.10f, fw*0.90f, fh*0.75f,
                     {1,1,1,0.95f}, {0.05f,0.05f,0.07f,0.95f});
    rend.drawText("INVENTORY", fw*0.38f, fh*0.115f, 22.0f, {0.9f,0.8f,0.5f,1.0f});

    static const char* ITEM_NAMES[] = {
        "Cell Key","Storage Key","Garage Key","Office Key","Comm Key",
        "Gate Key","Fuse","Battery","Valve Handle","Keycard",
        "Flashlight","Note A","Note B","Note C","Circuit Wire"
    };

    auto& inv = GameState::get().inventory;
    const Texture* button = ResourceCache::get().texture("ui/button");
    int   col = 0, row = 0;
    for (int i = 0; i < ITEM_COUNT; ++i) {
        if (!inv.test(i)) continue;
        float ix = fw*0.08f + col * fw*0.30f;
        float iy = fh*0.18f + row * fh*0.09f;
        rend.drawImageOr(button, ix, iy, fw*0.26f, fh*0.075f,
                         {1,1,1,0.9f}, {0.18f,0.15f,0.12f,0.9f});
        rend.drawIcon(i, ix + 5.0f, iy + fh*0.008f, fh*0.055f);
        rend.drawText(i < ITEM_COUNT ? ITEM_NAMES[i] : "Item",
                      ix+8, iy+fh*0.022f, 14.0f, {0.9f,0.9f,0.8f,1.0f});
        if (++col >= 3) { col=0; ++row; }
    }
    if (!inv.any())
        rend.drawText("Empty — find items in the school.",
                      fw*0.18f, fh*0.45f, 16.0f, {0.5f,0.5f,0.5f,0.9f});

    rend.drawImageOr(button, fw*0.38f, fh*0.82f, fw*0.24f, fh*0.055f,
                     {1,0.6f,0.6f,0.95f}, {0.3f,0.1f,0.1f,0.9f});
    rend.drawText("CLOSE", fw*0.44f, fh*0.832f, 16.0f, {1,1,1,1});
}

void InventoryUI::onTouch(float /*x*/, float y, int& outSelected) {
    outSelected = -1;
    // Close button
    if (y > 0.82f) m_open = false;
}

// ── ObjectiveUI (simple overlay — logic in HUD) ───────────────────────────────
// Objective display is part of HUD::render — no separate class needed.

// ── EndingScreen ──────────────────────────────────────────────────────────────
void EndingScreen::show(Type t) {
    m_type   = t;
    m_active = true;
    m_done   = false;
    m_timer  = 0.0f;
    m_phase  = 0;
}

void EndingScreen::update(float dt) {
    if (!m_active) return;
    m_timer += dt;

    if (m_type == Type::VICTORY) {
        if (m_phase == 0 && m_timer > 3.0f) { m_phase = 1; m_timer = 0; }
        if (m_phase == 1 && m_timer > 3.0f) { m_phase = 2; m_timer = 0; }
        if (m_phase == 2 && m_timer > 3.0f) { m_phase = 3; m_timer = 0; }
        if (m_phase == 3 && m_timer > 4.0f) { m_phase = 4; m_timer = 0; }
        if (m_phase >= 4 && m_timer > 3.0f)   m_done = true;
    } else {
        if (m_timer > 5.0f) m_done = true;
    }
}

void EndingScreen::render(Renderer& rend, int w, int h) {
    if (!m_active) return;
    float fw = (float)w, fh = (float)h;

    rend.drawRect(0, 0, fw, fh, {0.0f,0.0f,0.0f,0.70f});

    if (m_type == Type::GAME_OVER) {
        rend.drawRect(fw*0.10f, fh*0.38f, fw*0.80f, fh*0.14f, {0.35f,0.0f,0.0f,0.95f});
        rend.drawText("GAME OVER", fw*0.24f, fh*0.405f, 38.0f, {1.0f,0.2f,0.2f,1.0f});
        rend.drawText("She found you...", fw*0.28f, fh*0.475f, 18.0f, {0.7f,0.5f,0.5f,1.0f});
        rend.drawRect(fw*0.25f, fh*0.62f, fw*0.50f, fh*0.07f, {0.20f,0.05f,0.05f,0.95f});
        rend.drawText("TAP TO RESTART", fw*0.30f, fh*0.637f, 20.0f, {1,1,1,1});
        return;
    }

    // Victory sequence
    if (m_phase == 0) {
        rend.drawText("The police have arrived.", fw*0.18f, fh*0.44f, 24.0f, {0.8f,0.8f,1.0f,1.0f});
    } else if (m_phase == 1) {
        rend.drawRect(0, 0, fw, fh, {0.0f,0.0f,0.05f,0.95f});
        rend.drawText("10 students rescued.", fw*0.20f, fh*0.40f, 28.0f, {0.3f,1.0f,0.5f,1.0f});
        rend.drawText("Your brother is safe.", fw*0.20f, fh*0.48f, 22.0f, {0.8f,1.0f,0.8f,1.0f});
    } else if (m_phase == 2) {
        rend.drawText("The Warden was arrested.", fw*0.15f, fh*0.44f, 26.0f, {1.0f,0.5f,0.2f,1.0f});
    } else if (m_phase == 3) {
        rend.drawRect(fw*0.05f, fh*0.30f, fw*0.90f, fh*0.40f, {0.0f,0.0f,0.0f,0.97f});
        rend.drawText("10 students rescued.", fw*0.18f, fh*0.34f, 22.0f, {0.3f,1.0f,0.4f,1.0f});
        rend.drawText("The Warden was arrested.", fw*0.16f, fh*0.42f, 22.0f, {1.0f,0.5f,0.2f,1.0f});
        rend.drawRect(fw*0.25f, fh*0.55f, fw*0.50f, fh*0.10f, {0.0f,0.0f,0.0f,1.0f});
        rend.drawText("THE   END", fw*0.28f, fh*0.568f, 38.0f, {1.0f,0.9f,0.5f,1.0f});
    } else {
        rend.drawRect(fw*0.25f, fh*0.72f, fw*0.50f, fh*0.07f, {0.10f,0.10f,0.15f,0.95f});
        rend.drawText("TAP TO CONTINUE", fw*0.28f, fh*0.737f, 18.0f, {0.7f,0.7f,0.7f,1.0f});
    }
}

void EndingScreen::onTouch() {
    if (m_type == Type::GAME_OVER) {
        m_done = true;
        if (onRestart) onRestart();
    } else if (m_phase >= 4) {
        m_done = true;
        if (onMainMenu) onMainMenu();
    }
}

} // namespace TheWarden
