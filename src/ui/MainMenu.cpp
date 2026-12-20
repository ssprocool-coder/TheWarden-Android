#include "UI.h"
#include "GameState.h"
#include "AudioManager.h"
#include "ChapterManager.h"
#include "InteractionSystem.h"
#include "Settings.h"
#include "Logger.h"
#include "ResourceCache.h"
#include <cmath>
#include <algorithm>

namespace TheWarden {

static void click() { AudioManager::get().playSound(SoundID::SFX_UI_CLICK, 0.8f); }

// ── Settings ──────────────────────────────────────────────────────────────────
// rows: 0 music, 1 sfx, 2 look sensitivity, 3 invert Y, 4 graphics, 5 vibration
UIButton SettingsMenu::minus(int r) const { return {panelX() + 440, rowY(r), 52, 48, "-", true}; }
UIButton SettingsMenu::plus (int r) const { return {panelX() + 740 - 52, rowY(r), 52, 48, "+", true}; }
UIButton SettingsMenu::bar  (int r) const { return {panelX() + 500, rowY(r), 180, 48, "", true}; }
UIButton SettingsMenu::back () const      { return {m_uw * 0.5f - 130, m_uh * 0.5f + 226, 260, 56, "BACK", true}; }

void SettingsMenu::close() { m_open = false; Settings::get().save(); if (onClose) onClose(); }

void SettingsMenu::render(Renderer& rend) {
    if (!m_open) return;
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    auto& st = Settings::get();
    rend.drawRect(0, 0, m_uw, m_uh, {0, 0, 0, 0.78f});
    drawUIPanel(rend, panelX() - 10, m_uh * 0.5f - 290, 820, 620);
    const std::string title = "SETTINGS";
    rend.drawText(title, m_uw * 0.5f - rend.textWidth(title, 34) * 0.5f, m_uh * 0.5f - 262, 34, {0.95f, 0.85f, 0.6f, 1});

    auto label = [&](int r, const char* t) { rend.drawText(t, panelX() + 20, rowY(r) + 14, 20, {0.9f, 0.9f, 0.9f, 1}); };
    auto slider = [&](int r, float v01) {
        UIButton b = bar(r);
        rend.drawRect(b.x, b.y + 16, b.w, 16, {0.15f, 0.15f, 0.18f, 0.95f});
        rend.drawRect(b.x, b.y + 16, b.w * std::max(0.0f, std::min(1.0f, v01)), 16, {0.75f, 0.15f, 0.15f, 1});
        drawUIButton(rend, minus(r), {0.2f, 0.2f, 0.25f, 0.95f}, 28);
        drawUIButton(rend, plus(r),  {0.2f, 0.2f, 0.25f, 0.95f}, 28);
    };
    auto toggle = [&](int r, bool on) {
        UIButton b = {panelX() + 500, rowY(r), 240, 48, on ? "ON" : "OFF", true};
        drawUIButton(rend, b, on ? vec4{0.15f, 0.45f, 0.2f, 0.95f} : vec4{0.3f, 0.12f, 0.12f, 0.95f}, 24);
    };
    label(0, "MUSIC");        slider(0, st.musicVol);
    label(1, "SOUND FX");     slider(1, st.sfxVol);
    label(2, "LOOK SPEED");   slider(2, (st.lookSens - 0.4f) / 1.6f);
    label(3, "INVERT LOOK");  toggle(3, st.invertY);
    label(4, "GRAPHICS");     { UIButton b = {panelX() + 500, rowY(4), 240, 48, Settings::qualityName(st.quality), true};
                                drawUIButton(rend, b, {0.2f, 0.2f, 0.3f, 0.95f}, 24); }
    label(5, "VIBRATION");    toggle(5, st.vibration);
    rend.drawText("Graphics: LOW is fastest on older phones.", panelX() + 20, rowY(6) - 4, 14, {0.6f, 0.6f, 0.6f, 0.9f});
    drawUIButton(rend, back(), {0.35f, 0.1f, 0.1f, 0.95f}, 26);
}

bool SettingsMenu::onTouch(float ux, float uy) {
    if (!m_open) return false;
    auto& st = Settings::get();
    auto set01 = [&](int r, float& v, float lo, float hi, float step) {
        if (minus(r).hit(ux, uy)) { v = std::max(lo, v - step * (hi - lo)); return true; }
        if (plus(r).hit(ux, uy))  { v = std::min(hi, v + step * (hi - lo)); return true; }
        UIButton b = bar(r);
        if (b.hit(ux, uy)) { v = lo + (hi - lo) * std::max(0.0f, std::min(1.0f, (ux - b.x) / b.w)); return true; }
        return false;
    };
    bool changed = set01(0, st.musicVol, 0, 1, 0.1f) || set01(1, st.sfxVol, 0, 1, 0.1f) || set01(2, st.lookSens, 0.4f, 2.0f, 0.1f);
    UIButton inv = {panelX() + 500, rowY(3), 240, 48, "", true}, gfx = {panelX() + 500, rowY(4), 240, 48, "", true},
             vib = {panelX() + 500, rowY(5), 240, 48, "", true};
    if (inv.hit(ux, uy)) { st.invertY = !st.invertY; changed = true; }
    if (gfx.hit(ux, uy)) { st.quality = (st.quality + 1) % 3; changed = true; }
    if (vib.hit(ux, uy)) { st.vibration = !st.vibration; changed = true; }
    if (back().hit(ux, uy)) { click(); close(); return true; }
    if (changed) { st.apply(); click(); }
    return true;      // modal: swallow all touches
}

// ── MainMenu ──────────────────────────────────────────────────────────────────
void MainMenu::update(float dt) { m_animTime += dt; }

std::vector<UIButton> MainMenu::buttons() const {
    const float bw = 380, bh = 66, x = m_uw * 0.66f - bw * 0.5f, y0 = m_uh * 0.30f, gap = 82;
    return {
        {x, y0,           bw, bh, "NEW GAME", true},
        {x, y0 + gap,     bw, bh, "CONTINUE", SaveSystem::get().hasSave()},
        {x, y0 + gap * 2, bw, bh, "SETTINGS", true},
        {x, y0 + gap * 3, bw, bh, "QUIT",     true},
    };
}

void MainMenu::render(Renderer& rend, int, int) {
    rend.resetUICanvas();
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    const float W = m_uw, H = m_uh;

    // Backdrop: "cover" the screen with the menu image (keeps its aspect ratio)
    const Texture* bg = ResourceCache::get().texture("ui/menu_bg");
    if (bg && bg->ok() && bg->h > 0) {
        float s = std::max(W / bg->w, H / bg->h), iw = bg->w * s, ih = bg->h * s;
        rend.drawImage(bg, (W - iw) * 0.5f, (H - ih) * 0.5f, iw, ih, {1, 1, 1, 1});
    } else rend.drawRect(0, 0, W, H, {0.02f, 0.02f, 0.03f, 1});
    rend.drawRect(0, 0, W, H, {0, 0, 0, 0.35f});

    // Title block (left)
    const float pulse = 0.85f + 0.15f * std::sin(m_animTime * 1.8f);
    rend.drawRect(W * 0.06f, H * 0.28f, W * 0.40f, H * 0.34f, {0.08f, 0.0f, 0.0f, 0.72f});
    rend.drawText("THE", W * 0.09f, H * 0.32f, 34, {0.85f, 0.75f, 0.7f, 1});
    rend.drawText("WARDEN", W * 0.09f, H * 0.39f, 72, {pulse, 0.1f, 0.1f, 1});
    rend.drawText("A Horror Survival Game", W * 0.09f, H * 0.54f, 22, {0.7f, 0.6f, 0.6f, 0.95f});

    if (settings.isOpen()) { settings.render(rend); return; }

    auto bs = buttons();
    const vec4 cols[] = {{0.7f, 0.10f, 0.10f, 0.92f}, {0.20f, 0.20f, 0.28f, 0.92f}, {0.18f, 0.18f, 0.24f, 0.92f}, {0.12f, 0.12f, 0.15f, 0.92f}};
    for (size_t i = 0; i < bs.size(); ++i) drawUIButton(rend, bs[i], cols[i], 28);
    rend.drawText("v1.0  -  tap a button", W - 270, H - 34, 14, {0.5f, 0.5f, 0.5f, 0.7f});
}

void MainMenu::onTouch(float ux, float uy) {
    if (settings.isOpen()) { settings.onTouch(ux, uy); return; }
    auto bs = buttons();
    if (bs[0].hit(ux, uy)) { click(); if (onNewGame)  onNewGame();  return; }
    if (bs[1].hit(ux, uy)) { click(); if (onContinue) onContinue(); return; }
    if (bs[2].hit(ux, uy)) { click(); settings.open(); if (onSettings) onSettings(); return; }
    if (bs[3].hit(ux, uy)) { click(); if (onQuit)     onQuit();     return; }
}

// ── PauseMenu ─────────────────────────────────────────────────────────────────
std::vector<UIButton> PauseMenu::buttons() const {
    const float bw = 360, bh = 62, x = m_uw * 0.5f - bw * 0.5f, y0 = m_uh * 0.5f - 130, gap = 76;
    return {{x, y0, bw, bh, "RESUME", true}, {x, y0 + gap, bw, bh, "SETTINGS", true},
            {x, y0 + gap * 2, bw, bh, "MAIN MENU", true}, {x, y0 + gap * 3, bw, bh, "QUIT", true}};
}

void PauseMenu::render(Renderer& rend, int, int) {
    rend.resetUICanvas();
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    rend.drawRect(0, 0, m_uw, m_uh, {0, 0, 0, 0.55f});
    if (settings.isOpen()) { settings.render(rend); return; }
    drawUIPanel(rend, m_uw * 0.5f - 230, m_uh * 0.5f - 215, 460, 450);
    rend.drawText("PAUSED", m_uw * 0.5f - rend.textWidth("PAUSED", 36) * 0.5f, m_uh * 0.5f - 190, 36, {0.92f, 0.92f, 0.92f, 1});
    auto bs = buttons();
    for (auto& b : bs) drawUIButton(rend, b, {0.20f, 0.20f, 0.26f, 0.95f}, 26);
}

void PauseMenu::onTouch(float ux, float uy) {
    if (settings.isOpen()) { settings.onTouch(ux, uy); return; }
    auto bs = buttons();
    if (bs[0].hit(ux, uy)) { click(); if (onResume)   onResume();   }
    else if (bs[1].hit(ux, uy)) { click(); settings.open(); }
    else if (bs[2].hit(ux, uy)) { click(); if (onMainMenu) onMainMenu(); }
    else if (bs[3].hit(ux, uy)) { click(); if (onQuit)     onQuit();     }
}

// ── InventoryUI ───────────────────────────────────────────────────────────────
static const char* kItemDesc[ITEM_COUNT] = {
    "Opens the underground cell block door. Pulled from the old pipes.",
    "Opens the Storage Room. Left in the bathroom.",
    "Opens the Garage.",
    "Opens the Warden's Office.",
    "Opens the Communications Room.",
    "Opens the Main Gate. Released by the door mechanism.",
    "A glass fuse. Something in the underground needs power.",
    "A heavy battery. It will start the generator.",
    "A rusted valve handle. It fits a pipe somewhere.",
    "A security keycard. It works on the gate control.",
    "Your flashlight. Light the way - but she can see it too.",
    "Scratched note: the lock code is 4 - 7 - 9 - 1.",
    "Torn page: the safe dials read 3, 7, 2.",
    "Radio log: tune 88.5. Gate override code 1987.",
    "A length of copper wire for the generator panel.",
};

UIButton InventoryUI::slot(int i) const {
    const float x0 = m_uw * 0.5f - 560, y0 = m_uh * 0.5f - 230, sw = 118, sh = 112, gap = 10;
    const int col = i % 5, row = i / 5;
    return {x0 + col * (sw + gap), y0 + row * (sh + gap), sw, sh, "", true};
}
UIButton InventoryUI::useButton()   const { return {m_uw * 0.5f + 70, m_uh * 0.5f + 120, 220, 56, "USE", true}; }
UIButton InventoryUI::closeButton() const { return {m_uw * 0.5f + 310, m_uh * 0.5f + 120, 200, 56, "CLOSE", true}; }

void InventoryUI::render(Renderer& rend, int, int) {
    if (!m_open) return;
    rend.resetUICanvas();
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    rend.drawRect(0, 0, m_uw, m_uh, {0, 0, 0, 0.6f});
    drawUIPanel(rend, m_uw * 0.5f - 590, m_uh * 0.5f - 300, 1180, 560);
    rend.drawText("INVENTORY", m_uw * 0.5f - 560, m_uh * 0.5f - 280, 30, {0.95f, 0.85f, 0.55f, 1});

    auto& inv = GameState::get().inventory;
    for (int i = 0; i < ITEM_COUNT; ++i) {
        UIButton s = slot(i);
        const bool has = inv.test(i);
        const bool sel = (i == m_selected);
        rend.drawImageOr(ResourceCache::get().texture("ui/button"), s.x, s.y, s.w, s.h,
                         has ? vec4{1, 1, 1, sel ? 1.0f : 0.75f} : vec4{0.4f, 0.4f, 0.4f, 0.35f}, {0.15f, 0.13f, 0.12f, 0.9f});
        if (sel) { rend.drawRect(s.x, s.y, s.w, 3, {1, 0.8f, 0.3f, 1}); rend.drawRect(s.x, s.y + s.h - 3, s.w, 3, {1, 0.8f, 0.3f, 1});
                   rend.drawRect(s.x, s.y, 3, s.h, {1, 0.8f, 0.3f, 1}); rend.drawRect(s.x + s.w - 3, s.y, 3, s.h, {1, 0.8f, 0.3f, 1}); }
        if (has) {
            rend.drawIcon(i, s.x + (s.w - 56) * 0.5f, s.y + 8, 56);
            const char* n = InteractionSystem::itemName(i);
            float tw = rend.textWidth(n, 13);
            rend.drawText(n, s.x + (s.w - tw) * 0.5f, s.y + s.h - 26, 13, {0.9f, 0.9f, 0.8f, 1});
        } else rend.drawText("?", s.x + s.w * 0.5f - 6, s.y + s.h * 0.5f - 12, 24, {0.4f, 0.4f, 0.4f, 0.7f});
    }

    // detail panel
    const float dx = m_uw * 0.5f + 70, dy = m_uh * 0.5f - 230;
    if (m_selected >= 0 && inv.test(m_selected)) {
        rend.drawText(InteractionSystem::itemName(m_selected), dx, dy, 26, {1, 0.9f, 0.6f, 1});
        rend.drawTextWrapped(kItemDesc[m_selected], dx, dy + 44, 440, 18, {0.85f, 0.85f, 0.8f, 1});
        UIButton ub = useButton();
        const bool flash = m_selected == (int)ItemID::ITEM_FLASHLIGHT;
        const bool note  = m_selected >= (int)ItemID::ITEM_NOTE_A && m_selected <= (int)ItemID::ITEM_NOTE_C;
        if (flash || note) {
            ub.label = flash ? (GameState::get().flashlightOn ? "TURN OFF" : "TURN ON") : "READ";
            drawUIButton(rend, ub, {0.15f, 0.35f, 0.2f, 0.95f}, 24);
        } else {
            rend.drawText("Used automatically at the", dx, dy + 190, 16, {0.6f, 0.7f, 0.6f, 1});
            rend.drawText("matching door or puzzle.",  dx, dy + 212, 16, {0.6f, 0.7f, 0.6f, 1});
        }
    } else if (!inv.any()) {
        rend.drawText("Your pockets are empty.", dx, dy + 20, 22, {0.6f, 0.6f, 0.6f, 1});
        rend.drawText("Search the school for items.", dx, dy + 54, 18, {0.5f, 0.5f, 0.5f, 1});
    } else rend.drawText("Select an item.", dx, dy + 20, 20, {0.6f, 0.6f, 0.6f, 1});
    drawUIButton(rend, closeButton(), {0.35f, 0.1f, 0.1f, 0.95f}, 24);
}

void InventoryUI::onTouch(float ux, float uy) {
    if (closeButton().hit(ux, uy)) { click(); m_open = false; return; }
    auto& inv = GameState::get().inventory;
    for (int i = 0; i < ITEM_COUNT; ++i)
        if (slot(i).hit(ux, uy) && inv.test(i)) { click(); m_selected = i; return; }
    const bool flash = m_selected == (int)ItemID::ITEM_FLASHLIGHT;
    const bool note  = m_selected >= (int)ItemID::ITEM_NOTE_A && m_selected <= (int)ItemID::ITEM_NOTE_C;
    if (m_selected >= 0 && (flash || note) && useButton().hit(ux, uy)) {
        click();
        if (flash) GameState::get().flashlightOn = !GameState::get().flashlightOn;
        if (onUse) onUse(m_selected);
    }
}

// ── EndingScreen ──────────────────────────────────────────────────────────────
void EndingScreen::show(Type t) { m_type = t; m_active = true; m_done = false; m_timer = 0.0f; m_phase = 0; }

void EndingScreen::update(float dt) {
    if (!m_active) return;
    m_timer += dt;
    if (m_type == Type::VICTORY) {
        const float len[] = {3.5f, 3.5f, 3.5f, 4.0f, 4.0f};
        if (m_phase < 5 && m_timer > len[m_phase]) { ++m_phase; m_timer = 0; }
    }
}

void EndingScreen::render(Renderer& rend, int, int) {
    if (!m_active) return;
    rend.resetUICanvas();
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    const float W = m_uw, H = m_uh;
    auto center = [&](const std::string& t, float y, float sz, const vec4& c) { rend.drawText(t, W * 0.5f - rend.textWidth(t, sz) * 0.5f, y, sz, c); };

    rend.drawRect(0, 0, W, H, {0, 0, 0, 0.93f});
    if (m_type == Type::GAME_OVER) {
        rend.drawImage(ResourceCache::get().texture("ui/menu_bg"), 0, 0, W, H, {0.9f, 0.15f, 0.12f, 0.45f});
        rend.drawRect(0, H * 0.25f, W, 150, {0.30f, 0.0f, 0.0f, 0.9f});
        center("GAME OVER", H * 0.28f, 64, {1.0f, 0.2f, 0.2f, 1});
        center("She found you...", H * 0.28f + 90, 24, {0.8f, 0.6f, 0.6f, 1});
        UIButton a = {W * 0.5f - 300, H * 0.62f, 280, 62, SaveSystem::get().hasSave() ? "CONTINUE" : "TRY AGAIN", true};
        UIButton b = {W * 0.5f + 20, H * 0.62f, 280, 62, "MAIN MENU", true};
        drawUIButton(rend, a, {0.55f, 0.1f, 0.1f, 0.95f}, 26);
        drawUIButton(rend, b, {0.2f, 0.2f, 0.26f, 0.95f}, 26);
        return;
    }
    switch (m_phase) {
    case 0: center("Sirens in the distance...", H * 0.45f, 32, {0.8f, 0.8f, 1.0f, 1}); break;
    case 1: center("The police have arrived.", H * 0.40f, 34, {0.85f, 0.85f, 1.0f, 1});
            center("The gates are open.", H * 0.40f + 56, 24, {0.7f, 0.7f, 0.9f, 1}); break;
    case 2: center("10 students rescued.", H * 0.40f, 40, {0.3f, 1.0f, 0.5f, 1});
            center("Your brother is safe.", H * 0.40f + 62, 28, {0.8f, 1.0f, 0.8f, 1}); break;
    case 3: center("The Warden was arrested.", H * 0.40f, 36, {1.0f, 0.55f, 0.2f, 1});
            center("The school was finally closed for good.", H * 0.40f + 58, 22, {0.8f, 0.7f, 0.6f, 1}); break;
    case 4: center("THE END", H * 0.38f, 80, {1.0f, 0.9f, 0.5f, 1});
            { int mins = (int)(playTime / 60.0f), secs = (int)playTime % 60;
              center("Time: " + std::to_string(mins) + "m " + std::to_string(secs) + "s", H * 0.38f + 110, 22, {0.7f, 0.7f, 0.7f, 1}); } break;
    default: {
            center("THE END", H * 0.30f, 64, {1.0f, 0.9f, 0.5f, 1});
            UIButton b = {W * 0.5f - 160, H * 0.62f, 320, 62, "MAIN MENU", true};
            drawUIButton(rend, b, {0.2f, 0.2f, 0.26f, 0.95f}, 26);
    } }
}

void EndingScreen::onTouch(float ux, float uy) {
    if (m_type == Type::GAME_OVER) {
        UIButton a = {m_uw * 0.5f - 300, m_uh * 0.62f, 280, 62, "", true}, b = {m_uw * 0.5f + 20, m_uh * 0.62f, 280, 62, "", true};
        if (a.hit(ux, uy)) { click(); m_done = true; if (onRestart) onRestart(); }
        else if (b.hit(ux, uy)) { click(); m_done = true; if (onMainMenu) onMainMenu(); }
    } else if (m_phase >= 5) {
        UIButton b = {m_uw * 0.5f - 160, m_uh * 0.62f, 320, 62, "", true};
        if (b.hit(ux, uy)) { click(); m_done = true; if (onMainMenu) onMainMenu(); }
    } else if (m_phase >= 0) { ++m_phase; m_timer = 0; }       // tap to skip ahead
}

} // namespace TheWarden
