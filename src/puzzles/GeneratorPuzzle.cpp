#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "GameState.h"
#include "Logger.h"

namespace TheWarden {


void GeneratorPuzzle::init() {
    m_name = "Generator";
    m_hint = "Add fuel, fix the cable, then start the generator.";
    m_fuelAdded   = false;
    m_cableFixed  = false;
    m_started     = false;
    m_startTimer  = 0.0f;
}

void GeneratorPuzzle::update(float dt) {
    if (m_started && !m_solved) {
        m_startTimer += dt;
        if (m_startTimer >= 2.5f) {
            m_solved = true;
            LOGI("GeneratorPuzzle solved!");
            AudioManager::get().playSound(SoundID::SFX_GENERATOR_START, 1.0f);
            if (onSolve) onSolve();
        }
    }
}

void GeneratorPuzzle::render() {
    g_renderer.drawRect(170, 370, 740, 580, {0.07f,0.06f,0.05f,0.96f});
    g_renderer.drawText("GENERATOR", 360, 398, 22.0f, {1.0f,0.7f,0.2f,1.0f});
    g_renderer.drawText(m_hint, 185, 438, 13.0f, {0.8f,0.7f,0.6f,1.0f});

    // Step 1: Fuel
    vec4 step1 = m_fuelAdded ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.4f,0.2f,0.1f,1.0f};
    g_renderer.drawRect(210, 490, 240, 90, step1);
    g_renderer.drawText("1. FUEL", 258, 506, 16.0f, {1,1,1,1});
    g_renderer.drawText(m_fuelAdded ? "DONE" : "EMPTY", 252, 538, 16.0f, {1,1,1,1});

    // Step 2: Cable
    vec4 step2 = m_cableFixed ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.5f,0.1f,0.1f,1.0f};
    g_renderer.drawRect(500, 490, 240, 90, step2);
    g_renderer.drawText("2. CABLE", 542, 506, 16.0f, {1,1,1,1});
    g_renderer.drawText(m_cableFixed ? "FIXED" : "BROKEN", 534, 538, 16.0f, {1,1,1,1});

    // Step 3: Start button
    bool canStart = m_fuelAdded && m_cableFixed && !m_started;
    vec4 startCol = canStart     ? vec4{0.1f,0.7f,0.1f,1.0f}
                  : m_started    ? vec4{0.1f,0.4f,0.8f,1.0f}
                                 : vec4{0.25f,0.25f,0.25f,1.0f};
    g_renderer.drawRect(320, 620, 200, 80, startCol);
    g_renderer.drawText(m_started ? "RUNNING..." : "START",
                        350, 647, 20.0f, {1,1,1,1});

    if (m_started) {
        // Progress bar
        float pct = m_startTimer / 2.5f;
        g_renderer.drawRect(210, 730, 620, 30, {0.2f,0.2f,0.2f,0.9f});
        g_renderer.drawRect(210, 730, 620*pct, 30, {0.2f,0.8f,0.2f,0.9f});
    }

    // Action buttons if steps not done
    if (!m_fuelAdded) {
        g_renderer.drawRect(210, 600, 240, 50, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("ADD FUEL", 250, 616, 15.0f, {1,1,1,1});
    }
    if (!m_cableFixed) {
        g_renderer.drawRect(500, 600, 240, 50, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("FIX CABLE", 536, 616, 15.0f, {1,1,1,1});
    }
}

void GeneratorPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    // Add fuel button
    if (!m_fuelAdded && x>=210 && x<=450 && y>=600 && y<=650) {
        if (GameState::get().inventory.test((size_t)ItemID::ITEM_BATTERY)) {
            GameState::get().inventory.reset((size_t)ItemID::ITEM_BATTERY);
            m_fuelAdded = true;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
            LOGI("Generator: fuel added");
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
        }
        return;
    }

    // Fix cable button
    if (!m_cableFixed && x>=500 && x<=740 && y>=600 && y<=650) {
        if (GameState::get().inventory.test((size_t)ItemID::ITEM_CIRCUIT_WIRE)) {
            GameState::get().inventory.reset((size_t)ItemID::ITEM_CIRCUIT_WIRE);
            m_cableFixed = true;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
            LOGI("Generator: cable fixed");
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
        }
        return;
    }

    // Start button
    if (!m_started && m_fuelAdded && m_cableFixed
        && x>=320 && x<=520 && y>=620 && y<=700) {
        m_started    = true;
        m_startTimer = 0.0f;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 1.0f);
        LOGI("Generator starting...");
    }
}

} // namespace TheWarden
