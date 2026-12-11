#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Logger.h"

namespace TheWarden {


void CombinationPuzzle::init() {
    m_name   = "Number Lock";
    m_hint   = "Four numbers scratched on the walls: look near the water pipes.";
    m_secret = "4791";
    m_entered.clear();
    m_digitIdx = 0;
}

void CombinationPuzzle::update(float /*dt*/) {}

void CombinationPuzzle::render() {
    // Draw a simple lock panel UI
    // Background
    g_renderer.drawRect(200, 400, 680, 500, {0.08f,0.08f,0.10f,0.95f});
    // Title
    g_renderer.drawText("NUMBER LOCK", 340, 430, 22.0f, {1.0f,0.85f,0.3f,1.0f});
    // Hint
    g_renderer.drawText(m_hint, 220, 470, 14.0f, {0.8f,0.8f,0.8f,1.0f});

    // Display entered digits
    std::string display = m_entered + std::string(4 - (int)m_entered.size(), '_');
    g_renderer.drawText(display, 380, 560, 32.0f, {1.0f,1.0f,1.0f,1.0f});

    // Digit buttons 0-9 (two rows)
    for (int i = 0; i < 10; ++i) {
        float bx = 220.0f + (i % 5) * 110.0f;
        float by = 650.0f + (i / 5) * 90.0f;
        g_renderer.drawRect(bx, by, 90.0f, 70.0f, {0.25f,0.25f,0.30f,0.95f});
        g_renderer.drawText(std::to_string(i), bx+35, by+22, 22.0f, {1,1,1,1});
    }
    // Clear button
    g_renderer.drawRect(220, 840, 190, 60, {0.50f,0.15f,0.15f,0.95f});
    g_renderer.drawText("CLEAR", 270, 858, 18.0f, {1,1,1,1});
    // Enter button
    g_renderer.drawRect(470, 840, 190, 60, {0.15f,0.50f,0.15f,0.95f});
    g_renderer.drawText("ENTER", 520, 858, 18.0f, {1,1,1,1});
}

void CombinationPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    // Digit buttons: rows at y=650 and y=740
    for (int i = 0; i < 10; ++i) {
        float bx = 220.0f + (i % 5) * 110.0f;
        float by = 650.0f + (i / 5) * 90.0f;
        if (x >= bx && x <= bx+90 && y >= by && y <= by+70) {
            if ((int)m_entered.size() < 4) {
                m_entered += std::to_string(i);
                AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.6f);
            }
            return;
        }
    }
    // Clear
    if (x >= 220 && x <= 410 && y >= 840 && y <= 900) {
        m_entered.clear();
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
        return;
    }
    // Enter
    if (x >= 470 && x <= 660 && y >= 840 && y <= 900) {
        if (m_entered == m_secret) {
            m_solved = true;
            LOGI("CombinationPuzzle solved!");
            if (onSolve) onSolve();
        } else {
            m_entered.clear();
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            LOGI("CombinationPuzzle: wrong code");
        }
    }
}

} // namespace TheWarden
