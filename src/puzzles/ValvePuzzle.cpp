#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "GameState.h"
#include "Logger.h"

namespace TheWarden {


// ── ValvePuzzle ───────────────────────────────────────────────────────────────
void ValvePuzzle::init() {
    m_name = "Valve System";
    m_hint = "Attach the valve handle and rotate it to the marked position (270°).";
    m_valveAngle   = 0.0f;
    m_targetAngle  = 270.0f;
    m_valveHandleInserted = false;
}

void ValvePuzzle::update(float /*dt*/) {}

void ValvePuzzle::render() {
    g_renderer.drawRect(200, 400, 680, 500, {0.07f,0.06f,0.08f,0.96f});
    g_renderer.drawText("VALVE SYSTEM", 340, 428, 22.0f, {0.6f,0.9f,1.0f,1.0f});
    g_renderer.drawText(m_hint, 215, 468, 13.0f, {0.75f,0.75f,0.8f,1.0f});

    // Valve circle
    vec4 valveCol = m_valveHandleInserted
                  ? vec4{0.4f,0.7f,0.9f,1.0f}
                  : vec4{0.30f,0.30f,0.35f,1.0f};
    g_renderer.drawCircle(540, 650, 90.0f, valveCol);
    g_renderer.drawText(std::to_string((int)m_valveAngle) + (char)0xB0,
                        504, 637, 20.0f, {1,1,1,1});

    if (!m_valveHandleInserted) {
        g_renderer.drawRect(340, 760, 200, 55, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("ATTACH HANDLE", 348, 778, 15.0f, {1,1,1,1});
    } else {
        g_renderer.drawRect(250, 760, 130, 55, {0.3f,0.25f,0.4f,0.9f});
        g_renderer.drawText("< LEFT", 266, 778, 16.0f, {1,1,1,1});
        g_renderer.drawRect(700, 760, 130, 55, {0.3f,0.25f,0.4f,0.9f});
        g_renderer.drawText("RIGHT >", 710, 778, 16.0f, {1,1,1,1});
    }
}

void ValvePuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    if (!m_valveHandleInserted) {
        if (x>=340 && x<=540 && y>=760 && y<=815) {
            if (GameState::get().inventory.test((size_t)ItemID::ITEM_VALVE_HANDLE)) {
                GameState::get().inventory.reset((size_t)ItemID::ITEM_VALVE_HANDLE);
                m_valveHandleInserted = true;
                AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
            } else {
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
            }
        }
        return;
    }

    // Left button
    if (x>=250 && x<=380 && y>=760 && y<=815) {
        m_valveAngle = std::fmod(m_valveAngle - 30.0f + 360.0f, 360.0f);
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
    }
    // Right button
    if (x>=700 && x<=830 && y>=760 && y<=815) {
        m_valveAngle = std::fmod(m_valveAngle + 30.0f, 360.0f);
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
    }

    if (std::fabs(m_valveAngle - m_targetAngle) < 15.0f) {
        m_solved = true;
        LOGI("ValvePuzzle solved!");
        if (onSolve) onSolve();
    }
}

// ── ClassroomPuzzle ───────────────────────────────────────────────────────────
void ClassroomPuzzle::init() {
    m_name = "Classroom Clues";
    m_hint = "Find 3 hidden notes in the classroom, then enter the answer word.";
    m_cluesFound   = 0;
    m_totalClues   = 3;
    m_answerEntered= false;
    m_answer       = "HELP";
    m_input.clear();
}

void ClassroomPuzzle::update(float /*dt*/) {}

void ClassroomPuzzle::render() {
    g_renderer.drawRect(160, 360, 760, 580, {0.08f,0.07f,0.06f,0.96f});
    g_renderer.drawText("CLASSROOM CLUES", 300, 388, 22.0f, {1.0f,0.9f,0.5f,1.0f});

    std::string clueStr = "Clues found: " + std::to_string(m_cluesFound) + "/" + std::to_string(m_totalClues);
    g_renderer.drawText(clueStr, 340, 432, 16.0f, {0.9f,0.9f,0.7f,1.0f});
    g_renderer.drawText(m_hint, 175, 468, 13.0f, {0.75f,0.75f,0.7f,1.0f});

    if (m_cluesFound < m_totalClues) {
        g_renderer.drawText("Search the classroom to find all notes.", 230, 530, 15.0f, {0.8f,0.6f,0.4f,1.0f});
        // Simulate clue buttons
        for (int i = 0; i < m_totalClues; ++i) {
            float by = 580.0f + i*80.0f;
            bool found = (i < m_cluesFound);
            vec4 col = found ? vec4{0.1f,0.5f,0.1f,0.9f} : vec4{0.3f,0.25f,0.2f,0.9f};
            g_renderer.drawRect(300, by, 240, 60, col);
            g_renderer.drawText(found ? "Note Found!" : ("Search Spot " + std::to_string(i+1)),
                                310, by+18, 15.0f, {1,1,1,1});
        }
    } else {
        g_renderer.drawText("All notes say: H-E-L-P", 270, 540, 16.0f, {1.0f,0.8f,0.3f,1.0f});
        g_renderer.drawText("Enter the word:", 310, 590, 16.0f, {0.9f,0.9f,0.9f,1.0f});

        std::string disp = m_input + "_";
        g_renderer.drawRect(270, 620, 300, 60, {0.15f,0.15f,0.18f,1.0f});
        g_renderer.drawText(disp, 290, 638, 22.0f, {1,1,1,1});

        // Letter buttons H, E, L, P
        const char* letters[] = {"H","E","L","P","CLR"};
        for (int i = 0; i < 5; ++i) {
            g_renderer.drawRect(175.0f + i*115.0f, 710, 100, 60,
                                {0.25f,0.25f,0.30f,0.9f});
            g_renderer.drawText(letters[i], 205.0f + i*115.0f, 728, 18.0f, {1,1,1,1});
        }

        // Submit
        g_renderer.drawRect(340, 800, 200, 60, {0.2f,0.5f,0.2f,0.9f});
        g_renderer.drawText("SUBMIT", 385, 818, 18.0f, {1,1,1,1});
    }
}

void ClassroomPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    if (m_cluesFound < m_totalClues) {
        for (int i = 0; i < m_totalClues; ++i) {
            float by = 580.0f + i*80.0f;
            if (i >= m_cluesFound && x>=300 && x<=540 && y>=by && y<=by+60) {
                ++m_cluesFound;
                AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
                LOGI("ClassroomPuzzle: clue %d found", m_cluesFound);
                return;
            }
        }
        return;
    }

    // Letter buttons
    const char* letters[] = {"H","E","L","P","CLR"};
    for (int i = 0; i < 5; ++i) {
        float bx = 175.0f + i*115.0f;
        if (x>=bx && x<=bx+100 && y>=710 && y<=770) {
            if (i == 4) { // CLR
                if (!m_input.empty()) m_input.pop_back();
            } else if ((int)m_input.size() < 4) {
                m_input += letters[i];
            }
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
    }

    // Submit
    if (x>=340 && x<=540 && y>=800 && y<=860) {
        if (m_input == m_answer) {
            m_solved = true;
            LOGI("ClassroomPuzzle solved!");
            if (onSolve) onSolve();
        } else {
            m_input.clear();
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
        }
    }
}

// ── SafePuzzle ────────────────────────────────────────────────────────────────
void SafePuzzle::init() {
    m_name  = "Safe";
    m_hint  = "Three-digit combination. Numbers are hidden in the office.";
    m_dials = {0,0,0};
    m_combo = {3,7,2};
    m_selDial = 0;
}

void SafePuzzle::update(float /*dt*/) {}

void SafePuzzle::render() {
    g_renderer.drawRect(220, 420, 640, 480, {0.09f,0.08f,0.07f,0.96f});
    g_renderer.drawText("COMBINATION SAFE", 310, 448, 20.0f, {0.8f,0.7f,0.5f,1.0f});
    g_renderer.drawText(m_hint, 235, 486, 13.0f, {0.7f,0.7f,0.65f,1.0f});
    g_renderer.drawText("Hint: Office wall says 3 _ _ , _ 7 _ , _ _ 2",
                        225, 516, 13.0f, {0.7f,0.8f,0.7f,1.0f});

    for (int i = 0; i < 3; ++i) {
        float dx = 290.0f + i*160.0f;
        bool  sel = (m_selDial == i);
        g_renderer.drawRect(dx, 560, 120, 120,
                            sel ? vec4{0.3f,0.4f,0.5f,1.0f}
                                : vec4{0.18f,0.18f,0.20f,1.0f});
        g_renderer.drawText(std::to_string(m_dials[i]), dx+45, 600, 32.0f, {1,1,1,1});

        // Up
        g_renderer.drawRect(dx+30, 700, 60, 45, {0.25f,0.25f,0.3f,0.9f});
        g_renderer.drawText("^", dx+47, 712, 18.0f, {1,1,1,1});
        // Down
        g_renderer.drawRect(dx+30, 504, 60, 45, {0.25f,0.25f,0.3f,0.9f});
        g_renderer.drawText("v", dx+47, 516, 18.0f, {1,1,1,1});
    }

    g_renderer.drawRect(380, 775, 200, 60, {0.2f,0.5f,0.2f,0.95f});
    g_renderer.drawText("UNLOCK", 420, 793, 18.0f, {1,1,1,1});
}

void SafePuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    for (int i = 0; i < 3; ++i) {
        float dx = 290.0f + i*160.0f;
        // Select dial (tap slot)
        if (x>=dx && x<=dx+120 && y>=560 && y<=680) {
            m_selDial = i;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.4f);
            return;
        }
        // Up arrow
        if (x>=dx+30 && x<=dx+90 && y>=700 && y<=745) {
            m_dials[i] = (m_dials[i]+1) % 10;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
        // Down arrow
        if (x>=dx+30 && x<=dx+90 && y>=504 && y<=549) {
            m_dials[i] = (m_dials[i]+9) % 10;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
            return;
        }
    }

    // Unlock
    if (x>=380 && x<=580 && y>=775 && y<=835) {
        if (m_dials == m_combo) {
            m_solved = true;
            LOGI("SafePuzzle solved!");
            if (onSolve) onSolve();
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            m_dials = {0,0,0};
        }
    }
}

} // namespace TheWarden
