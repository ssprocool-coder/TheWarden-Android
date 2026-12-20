#include "UI.h"
#include "GameState.h"
#include "Logger.h"
#include "ResourceCache.h"

namespace TheWarden {

void HUD::update(float dt) {
    if (m_objTimer  > 0) m_objTimer  -= dt;
    if (m_hintTimer > 0) m_hintTimer -= dt;
    if (m_alertTimer> 0) m_alertTimer-= dt;
}

void HUD::showObjective(const std::string& text, float duration) {
    m_objective = text;
    m_objTimer  = duration;
}

void HUD::showHint(const std::string& text, float duration) {
    m_hint      = text;
    m_hintTimer = duration;
}

void HUD::showAlert(const std::string& text, float duration) {
    m_alert      = text;
    m_alertTimer = duration;
}

void HUD::render(Renderer& rend, int screenW, int screenH) {
    float w = (float)screenW, h = (float)screenH;
    auto& gs = GameState::get();
    const Texture* icons = ResourceCache::get().texture("ui/icons");

    // ── Health bar ────────────────────────────────────────────────────────────
    if (icons) rend.drawIcon(19, w*0.035f, h*0.89f, h*0.045f);
    drawHealthBar(rend, w, h, gs.playerHealth);

    // ── Rescue counter (top centre) ───────────────────────────────────────────
    if (gs.currentChapter >= 5) {
        std::string sc = "Students: " + std::to_string(gs.studentsRescued()) + "/10";
        rend.drawRect(w*0.38f, h*0.02f, w*0.24f, h*0.038f, {0.0f,0.0f,0.0f,0.55f});
        if (icons) rend.drawIcon(18, w*0.39f, h*0.018f, h*0.04f);
        rend.drawText(sc, w*0.40f, h*0.026f, 15.0f, {0.9f,0.9f,0.5f,1.0f});
    }

    // ── Puzzle counter ────────────────────────────────────────────────────────
    if (gs.currentChapter >= 5) {
        std::string pc = "Puzzles: " + std::to_string(gs.puzzlesSolved()) + "/15";
        rend.drawRect(w*0.38f, h*0.065f, w*0.24f, h*0.034f, {0.0f,0.0f,0.0f,0.50f});
        if (icons) rend.drawIcon(17, w*0.39f, h*0.062f, h*0.036f);
        rend.drawText(pc, w*0.40f, h*0.070f, 13.0f, {0.7f,0.9f,0.7f,1.0f});
    }

    // ── Objective banner ──────────────────────────────────────────────────────
    if (m_objTimer > 0 && !m_objective.empty()) {
        float alpha = (m_objTimer < 1.0f) ? m_objTimer : 1.0f;
        rend.drawRect(w*0.05f, h*0.12f, w*0.90f, h*0.045f, {0.0f,0.0f,0.0f,0.6f*alpha});
        if (icons) rend.drawIcon(16, w*0.055f, h*0.12f, h*0.045f, {1,1,1,alpha});
        rend.drawText("OBJECTIVE: " + m_objective,
                      w*0.07f, h*0.126f, 14.0f, {1.0f,0.85f,0.3f,alpha});
    }

    // ── Hint ──────────────────────────────────────────────────────────────────
    if (m_hintTimer > 0 && !m_hint.empty()) {
        float alpha = (m_hintTimer < 1.0f) ? m_hintTimer : 1.0f;
        rend.drawRect(w*0.05f, h*0.17f, w*0.90f, h*0.040f, {0.0f,0.0f,0.0f,0.55f*alpha});
        rend.drawText(m_hint, w*0.07f, h*0.176f, 13.0f, {0.7f,0.95f,0.7f,alpha});
    }

    // ── Alert ─────────────────────────────────────────────────────────────────
    if (m_alertTimer > 0 && !m_alert.empty()) {
        float alpha = (m_alertTimer < 0.5f) ? m_alertTimer*2.0f : 1.0f;
        rend.drawRect(w*0.15f, h*0.46f, w*0.70f, h*0.055f, {0.6f,0.0f,0.0f,0.75f*alpha});
        rend.drawText(m_alert, w*0.24f, h*0.468f, 18.0f, {1.0f,1.0f,1.0f,alpha});
    }

    // ── Crosshair ─────────────────────────────────────────────────────────────
    float cx = w*0.5f, cy = h*0.5f;
    rend.drawRect(cx-12, cy-1.5f,  24, 3, {1,1,1,0.7f});
    rend.drawRect(cx-1.5f, cy-12, 3,  24, {1,1,1,0.7f});
}

void HUD::drawHealthBar(Renderer& rend, float w, float h, float hp) {
    float bx = w*0.04f, by = h*0.935f;
    float bw = w*0.30f, bh = h*0.022f;
    rend.drawRect(bx-2, by-2, bw+4, bh+4, {0.0f,0.0f,0.0f,0.7f});
    float pct = hp / 100.0f;
    vec4 barCol = pct > 0.5f ? vec4{0.15f,0.75f,0.15f,0.9f}
                : pct > 0.25f ? vec4{0.85f,0.65f,0.10f,0.9f}
                              : vec4{0.85f,0.10f,0.10f,0.9f};
    rend.drawRect(bx, by, bw*pct, bh, barCol);
    rend.drawRect(bx+bw*pct, by, bw*(1.0f-pct), bh, {0.15f,0.15f,0.15f,0.7f});
    rend.drawText("HP " + std::to_string((int)hp), bx+4, by+2, 12.0f, {1,1,1,0.9f});
}

void HUD::drawItemCount(Renderer& rend, float w, float h) {
    // Show how many items in inventory
    int count = 0;
    auto& inv = GameState::get().inventory;
    for (int i = 0; i < ITEM_COUNT; ++i) if (inv.test(i)) ++count;
    std::string s = "Items: " + std::to_string(count);
    rend.drawText(s, w*0.04f, h*0.90f, 13.0f, {0.8f,0.8f,0.6f,0.9f});
}

} // namespace TheWarden
