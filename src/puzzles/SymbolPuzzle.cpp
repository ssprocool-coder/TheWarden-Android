#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Logger.h"

namespace TheWarden {


// Symbols: 0=Circle, 1=Triangle, 2=Cross, 3=Square
static const char* SYMBOL_NAMES[] = {"O","^","X","[]"};
static const vec4  SYMBOL_COLS[]  = {
    {0.3f,0.6f,1.0f,1.0f},
    {0.3f,1.0f,0.3f,1.0f},
    {1.0f,0.3f,0.3f,1.0f},
    {1.0f,0.9f,0.2f,1.0f},
};

void SymbolPuzzle::init() {
    m_name     = "Symbol Panel";
    m_hint     = "Match the 4 symbols to the order shown on the chalkboard.";
    m_solution = {2, 0, 3, 1};  // Cross, Circle, Square, Triangle
    m_current  = {0, 0, 0, 0};
    m_selected = -1;
}

void SymbolPuzzle::update(float /*dt*/) {}

void SymbolPuzzle::render() {
    g_renderer.drawRect(160, 380, 760, 560, {0.07f,0.07f,0.09f,0.96f});
    g_renderer.drawText("SYMBOL PANEL", 330, 405, 22.0f, {0.8f,0.6f,1.0f,1.0f});
    g_renderer.drawText("Chalkboard order: Cross  Circle  Square  Triangle",
                        175, 445, 13.0f, {0.75f,0.75f,0.8f,1.0f});

    // 4 symbol slots
    for (int i = 0; i < 4; ++i) {
        float sx = 210.0f + i * 170.0f;
        float sy = 510.0f;
        bool  sel = (m_selected == i);
        g_renderer.drawRect(sx, sy, 130, 130,
                            sel ? vec4{0.3f,0.3f,0.5f,1.0f}
                                : vec4{0.15f,0.15f,0.18f,1.0f});
        int sym = m_current[i];
        g_renderer.drawText(SYMBOL_NAMES[sym], sx+45, sy+45, 36.0f, SYMBOL_COLS[sym]);

        // Up/Down arrows
        g_renderer.drawRect(sx+40, sy+650, 50, 40, {0.25f,0.25f,0.3f,0.9f});
        g_renderer.drawText("v", sx+58, sy+658, 18.0f, {1,1,1,1});
        g_renderer.drawRect(sx+40, sy-50, 50, 40, {0.25f,0.25f,0.3f,0.9f});
        g_renderer.drawText("^", sx+58, sy-42, 18.0f, {1,1,1,1});
    }

    // Confirm button
    g_renderer.drawRect(390, 860, 220, 60, {0.2f,0.5f,0.2f,0.95f});
    g_renderer.drawText("CONFIRM", 430, 878, 18.0f, {1,1,1,1});
}

void SymbolPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    for (int i = 0; i < 4; ++i) {
        float sx = 210.0f + i * 170.0f;

        // Down arrow
        if (x>=sx+40 && x<=sx+90 && y>=sx+650 && y<=sx+690) {
            // Use y directly for all slots
        }
        // Slot selection
        if (x >= sx && x <= sx+130 && y >= 510 && y <= 640) {
            m_selected = i;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
        // Arrow up (above slot)
        if (x>=sx+40 && x<=sx+90 && y>=460 && y<=500) {
            m_current[i] = (m_current[i] + 1) % 4;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
        // Arrow down (below slot)
        if (x>=sx+40 && x<=sx+90 && y>=645 && y<=685) {
            m_current[i] = (m_current[i] + 3) % 4;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
    }

    // Confirm
    if (x>=390 && x<=610 && y>=860 && y<=920) {
        bool correct = (m_current == m_solution);
        if (correct) {
            m_solved = true;
            LOGI("SymbolPuzzle solved!");
            if (onSolve) onSolve();
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            // Reset
            m_current = {0,0,0,0};
            LOGI("SymbolPuzzle: wrong order");
        }
    }
}

} // namespace TheWarden
