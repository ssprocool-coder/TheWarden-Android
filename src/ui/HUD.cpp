#include "UI.h"
#include "InputManager.h"
#include "GameState.h"
#include "Logger.h"
#include "ResourceCache.h"
#include <cmath>
#include <algorithm>

namespace TheWarden {

// ── shared widgets ────────────────────────────────────────────────────────────
void drawUIPanel(Renderer& r, float x, float y, float w, float h, float alpha) {
    r.drawImageOr(ResourceCache::get().texture("ui/panel"), x, y, w, h, {1, 1, 1, alpha}, {0.05f, 0.05f, 0.07f, alpha});
}

void drawUIButton(Renderer& r, const UIButton& b, const vec4& tint, float textSize) {
    vec4 c = tint;
    if (!b.enabled) c = {c.x * 0.4f, c.y * 0.4f, c.z * 0.4f, c.w};
    r.drawImageOr(ResourceCache::get().texture("ui/button"), b.x, b.y, b.w, b.h,
                  {std::min(1.0f, c.x * 2.2f + 0.3f), std::min(1.0f, c.y * 2.2f + 0.3f), std::min(1.0f, c.z * 2.2f + 0.3f), 0.95f}, c);
    float tw = r.textWidth(b.label, textSize);
    r.drawText(b.label, b.x + (b.w - tw) * 0.5f, b.y + (b.h - textSize) * 0.5f, textSize,
               b.enabled ? vec4{1, 1, 1, 1} : vec4{0.6f, 0.6f, 0.6f, 1});
}

// ── Touch controls ────────────────────────────────────────────────────────────
void TouchControls::render(Renderer& rend, bool crouched) {
    auto& in = InputManager::get();
    const auto& L = in.layout();
    const bool haveIcons = ResourceCache::get().texture("ui/icons") != nullptr;

    // Movement stick: resting ring (or the floating base while touching) + knob
    vec2 c = in.joystickVisual();
    const float jr = L.joyRadius;
    const float ringA = in.joystickActive() ? 0.55f : 0.30f;
    if (haveIcons) rend.drawIcon(29, c.x - jr, c.y - jr, jr * 2.0f, {1, 1, 1, ringA});
    else { rend.drawCircle(c.x, c.y, jr, {1, 1, 1, 0.12f}); }
    vec2 js = in.getJoystick();
    const float kx = c.x + js.x * jr * 0.8f, ky = c.y + js.y * jr * 0.8f;
    if (haveIcons) rend.drawIcon(30, kx - jr * 0.38f, ky - jr * 0.38f, jr * 0.76f, {1, 1, 1, ringA + 0.15f});
    else rend.drawCircle(kx, ky, jr * 0.38f, {1, 1, 1, 0.3f});

    struct B { Button id; const char* label; int icon; };
    const B bs[] = {
        {Button::INTERACT, "USE", 24}, {Button::JUMP, "JUMP", -1}, {Button::SPRINT, "RUN", 26},
        {Button::CROUCH, "DUCK", 25},  {Button::INVENTORY, "BAG", 27}, {Button::PAUSE, "II", 28},
    };
    const Texture* btnTex = ResourceCache::get().texture("ui/button");
    for (const B& b : bs) {
        const auto& r = L.btn[(int)b.id];
        const bool down = in.isButtonPressed(b.id) || (b.id == Button::CROUCH && crouched);
        const float a = down ? 0.85f : 0.45f;
        rend.drawImageOr(btnTex, r.x, r.y, r.w, r.h, {1, 1, 1, a}, {1, 1, 1, down ? 0.30f : 0.14f});
        if (b.icon >= 0 && haveIcons) {
            const float s = r.h * 0.62f;
            rend.drawIcon(b.icon, r.x + (r.w - s) * 0.5f, r.y + (r.h - s) * 0.5f - 4, s, {1, 1, 1, 0.95f});
        } else if (b.icon < 0) {                        // JUMP: arrow drawn from rects (no atlas icon)
            const float cx = r.x + r.w * 0.5f, cy = r.y + r.h * 0.40f, s = r.w * 0.16f;
            rend.drawRect(cx - s * 0.35f, cy - s * 0.2f, s * 0.7f, s * 2.0f, {1, 1, 1, 0.95f});
            rend.drawRect(cx - s * 1.4f, cy - s * 0.6f, s * 2.8f, s * 0.7f, {1, 1, 1, 0.95f});
            rend.drawRect(cx - s * 0.9f, cy - s * 1.1f, s * 1.8f, s * 0.6f, {1, 1, 1, 0.95f});
        }
        if ((b.id != Button::PAUSE && b.id != Button::INVENTORY) || !haveIcons) {
            const float ts = 15.0f, tw = rend.textWidth(b.label, ts);
            rend.drawText(b.label, r.x + (r.w - tw) * 0.5f, r.y + r.h - ts - 6.0f, ts, {1, 1, 1, 0.9f});
        }
    }
}

// ── HUD ───────────────────────────────────────────────────────────────────────
void HUD::update(float dt) {
    m_time += dt;
    if (m_objTimer  > 0) m_objTimer  -= dt;
    if (m_hintTimer > 0) m_hintTimer -= dt;
    if (m_alertTimer> 0) m_alertTimer-= dt;
}

void HUD::showObjective(const std::string& text, float duration) { m_objective = text; m_objTimer = duration; }
void HUD::showHint(const std::string& text, float duration)      { m_hint = text;      m_hintTimer = duration; }
void HUD::showAlert(const std::string& text, float duration)     { m_alert = text;     m_alertTimer = duration; }

void HUD::drawHealthBar(Renderer& rend, float x, float y, float w, float hp) {
    const float h = 22;
    rend.drawRect(x - 3, y - 3, w + 6, h + 6, {0, 0, 0, 0.7f});
    const float pct = std::max(0.0f, std::min(1.0f, hp / 100.0f));
    vec4 col = pct > 0.5f ? vec4{0.15f, 0.75f, 0.15f, 0.9f} : pct > 0.25f ? vec4{0.85f, 0.65f, 0.1f, 0.9f} : vec4{0.85f, 0.1f, 0.1f, 0.9f};
    rend.drawRect(x, y, w * pct, h, col);
    rend.drawRect(x + w * pct, y, w * (1 - pct), h, {0.15f, 0.15f, 0.15f, 0.7f});
    rend.drawIcon(19, x - 34, y - 6, 32);
    rend.drawText("HP " + std::to_string((int)hp), x + 8, y + 4, 14.0f, {1, 1, 1, 0.95f});
}

void HUD::render(Renderer& rend, int, int) {
    rend.resetUICanvas();
    const float W = rend.uiWidth(), H = rend.uiHeight();
    auto& gs = GameState::get();

    drawHealthBar(rend, 56, 24, 250, m_status.health);

    // Stealth / noise indicator
    {
        const float x = 56, y = 62;
        const char* label = m_status.hidden ? "HIDDEN" : m_status.crouched ? "SNEAKING" : m_status.noise >= 2 ? "LOUD" : m_status.noise == 1 ? "WALKING" : "QUIET";
        rend.drawText(label, x, y, 14.0f, m_status.hidden ? vec4{0.4f, 0.8f, 1.0f, 1} : m_status.noise >= 2 ? vec4{1.0f, 0.4f, 0.3f, 1} : vec4{0.8f, 0.8f, 0.8f, 0.9f});
        const int lit = m_status.hidden ? 0 : m_status.crouched ? 1 : (m_status.noise == 0 ? 1 : m_status.noise == 1 ? 2 : 3);
        for (int i = 0; i < 3; ++i)
            rend.drawRect(x + 110 + i * 16, y + 2, 12, 12, i < lit ? vec4{1.0f, 0.75f - i * 0.2f, 0.2f, 0.95f} : vec4{0.25f, 0.25f, 0.25f, 0.7f});
    }

    // Counters (top centre)
    if (gs.currentChapter >= 5) {
        const float cw = 420, cx = W * 0.5f - cw * 0.5f;
        rend.drawRect(cx, 16, cw, 40, {0, 0, 0, 0.55f});
        rend.drawIcon(18, cx + 6, 20, 32);
        rend.drawText("Students " + std::to_string(gs.studentsRescued()) + "/10", cx + 44, 28, 16.0f, {0.95f, 0.95f, 0.55f, 1});
        rend.drawIcon(17, cx + 240, 20, 32);
        rend.drawText("Puzzles " + std::to_string(gs.puzzlesSolved()) + "/15", cx + 278, 28, 16.0f, {0.7f, 0.95f, 0.7f, 1});
    }

    // Objective banner
    if (m_objTimer > 0 && !m_objective.empty()) {
        const float a = std::min(1.0f, m_objTimer);
        const std::string t = "OBJECTIVE: " + m_objective;
        const float tw = std::min(W * 0.8f, rend.textWidth(t, 18.0f) + 70.0f);
        const float bx = W * 0.5f - tw * 0.5f;
        rend.drawRect(bx, 66, tw, 40, {0, 0, 0, 0.6f * a});
        rend.drawIcon(16, bx + 6, 70, 32, {1, 1, 1, a});
        rend.drawText(t, bx + 46, 78, 18.0f, {1.0f, 0.85f, 0.3f, a});
    }

    // Interaction hint (bottom centre, between stick and buttons)
    if (m_hintTimer > 0 && !m_hint.empty()) {
        const float a = std::min(1.0f, m_hintTimer * 4.0f);
        const float tw = rend.textWidth(m_hint, 20.0f) + 60.0f, bx = W * 0.5f - tw * 0.5f, by = H * 0.70f;
        rend.drawRect(bx, by, tw, 40, {0, 0, 0, 0.6f * a});
        rend.drawIcon(21, bx + 6, by + 4, 32, {1, 1, 1, a});
        rend.drawText(m_hint, bx + 46, by + 10, 20.0f, {0.7f, 0.95f, 0.7f, a});
    }

    // Alert
    if (m_alertTimer > 0 && !m_alert.empty()) {
        const float a = (m_alertTimer < 0.5f) ? m_alertTimer * 2.0f : 1.0f;
        const float tw = std::min(W * 0.8f, rend.textWidth(m_alert, 22.0f) + 80.0f), bx = W * 0.5f - tw * 0.5f;
        rend.drawRect(bx, H * 0.30f, tw, 50, {0.5f, 0.0f, 0.0f, 0.75f * a});
        rend.drawIcon(22, bx + 8, H * 0.30f + 6, 38, {1, 1, 1, a});
        rend.drawText(m_alert, bx + 56, H * 0.30f + 14, 22.0f, {1, 1, 1, a});
    }

    // Granny awareness warning
    if (m_status.grannyActive && m_status.grannyAlert > 0) {
        const float pulse = 0.6f + 0.4f * std::sin(m_time * (m_status.grannyAlert == 2 ? 10.0f : 4.0f));
        const bool chase = m_status.grannyAlert == 2;
        const char* msg = chase ? "SHE SEES YOU - RUN OR HIDE!" : "She is looking for you...";
        const float tw = rend.textWidth(msg, 22.0f);
        rend.drawText(msg, W * 0.5f - tw * 0.5f, H * 0.18f, 22.0f, chase ? vec4{1.0f, 0.2f, 0.2f, pulse} : vec4{1.0f, 0.8f, 0.3f, pulse});
        if (chase) { rend.drawRect(0, 0, 14, H, {0.8f, 0, 0, 0.25f * pulse}); rend.drawRect(W - 14, 0, 14, H, {0.8f, 0, 0, 0.25f * pulse}); }
    }

    // Crosshair
    rend.drawRect(W * 0.5f - 8, H * 0.5f - 1, 16, 2, {1, 1, 1, 0.65f});
    rend.drawRect(W * 0.5f - 1, H * 0.5f - 8, 2, 16, {1, 1, 1, 0.65f});
}

} // namespace TheWarden
