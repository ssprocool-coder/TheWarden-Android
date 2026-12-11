#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Player.h"
#include "Logger.h"

namespace TheWarden {


void FusePuzzle::init() {
    m_name = "Fuse Box";
    m_hint = "Find the spare fuse in the storage room, then flip the main switch.";
    m_fuseInserted = false;
    m_switchFlipped = false;
}

void FusePuzzle::update(float /*dt*/) {}

void FusePuzzle::render() {
    g_renderer.drawRect(200, 420, 680, 480, {0.08f,0.07f,0.05f,0.96f});
    g_renderer.drawText("FUSE BOX", 370, 448, 22.0f, {1.0f,0.8f,0.2f,1.0f});
    g_renderer.drawText(m_hint, 215, 490, 13.0f, {0.8f,0.8f,0.7f,1.0f});

    // Fuse slot
    vec4 fuseCol = m_fuseInserted ? vec4{0.2f,0.9f,0.2f,1.0f}
                                  : vec4{0.6f,0.1f,0.1f,1.0f};
    g_renderer.drawRect(310, 560, 180, 90, fuseCol);
    g_renderer.drawText(m_fuseInserted ? "FUSE OK" : "NO FUSE",
                        330, 594, 16.0f, {1,1,1,1});

    // Insert fuse button (visible only if player has fuse item)
    if (!m_fuseInserted) {
        g_renderer.drawRect(310, 668, 180, 55, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("INSERT FUSE", 318, 685, 15.0f, {1,1,1,1});
    }

    // Switch
    vec4 swCol = m_switchFlipped ? vec4{0.9f,0.5f,0.1f,1.0f}
                                 : vec4{0.3f,0.3f,0.3f,1.0f};
    g_renderer.drawRect(560, 560, 120, 90, swCol);
    g_renderer.drawText(m_switchFlipped ? "ON" : "OFF",
                        598, 594, 20.0f, {1,1,1,1});
    g_renderer.drawRect(560, 668, 120, 55, {0.25f,0.25f,0.30f,0.9f});
    g_renderer.drawText("FLIP", 590, 685, 16.0f, {1,1,1,1});
}

void FusePuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    // Insert fuse button
    if (!m_fuseInserted && x>=310 && x<=490 && y>=668 && y<=723) {
        // Check player has fuse item
        if (GameState::get().inventory.test((size_t)ItemID::ITEM_FUSE)) {
            GameState::get().inventory.reset((size_t)ItemID::ITEM_FUSE);
            m_fuseInserted = true;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
            LOGI("FusePuzzle: fuse inserted");
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
            LOGW("FusePuzzle: no fuse in inventory");
        }
        return;
    }

    // Flip switch
    if (x>=560 && x<=680 && y>=668 && y<=723) {
        if (!m_fuseInserted) {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
            return;
        }
        m_switchFlipped = true;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 1.0f);
        m_solved = true;
        LOGI("FusePuzzle solved!");
        if (onSolve) onSolve();
    }
}

} // namespace TheWarden
