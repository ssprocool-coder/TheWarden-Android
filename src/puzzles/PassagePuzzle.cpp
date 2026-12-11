#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "GameState.h"
#include "Logger.h"
#include <cmath>
#include <cstring>

namespace TheWarden {


// ── PassagePuzzle ─────────────────────────────────────────────────────────────
void PassagePuzzle::init() {
    m_name = "Hidden Passage";
    m_hint = "Pull the lever behind the bookcase. Then align the wall symbols.";
    m_leverPulled    = false;
    m_symbolsAligned = false;
}
void PassagePuzzle::update(float /*dt*/) {}
void PassagePuzzle::render() {
    g_renderer.drawRect(180, 400, 720, 480, {0.07f,0.06f,0.07f,0.96f});
    g_renderer.drawText("HIDDEN PASSAGE", 320, 428, 22.0f, {0.8f,0.5f,1.0f,1.0f});
    g_renderer.drawText(m_hint, 195, 468, 13.0f, {0.75f,0.7f,0.8f,1.0f});

    // Step 1 – Lever
    vec4 levCol = m_leverPulled ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.35f,0.2f,0.2f,1.0f};
    g_renderer.drawRect(240, 540, 200, 90, levCol);
    g_renderer.drawText(m_leverPulled ? "LEVER: DONE" : "PULL LEVER", 252, 574, 15.0f, {1,1,1,1});

    // Step 2 – Symbols
    vec4 symCol = m_symbolsAligned ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.2f,0.2f,0.35f,1.0f};
    g_renderer.drawRect(500, 540, 240, 90, symCol);
    g_renderer.drawText(m_symbolsAligned ? "SYMBOLS: OK" : "ALIGN SYMBOLS", 508, 574, 14.0f, {1,1,1,1});

    if (m_leverPulled && !m_symbolsAligned) {
        g_renderer.drawRect(500, 650, 240, 55, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("ALIGN", 580, 666, 16.0f, {1,1,1,1});
    }
}
void PassagePuzzle::onInteract(int x, int y) {
    if (m_solved) return;
    if (!m_leverPulled && x>=240 && x<=440 && y>=540 && y<=630) {
        m_leverPulled = true;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.9f);
        return;
    }
    if (m_leverPulled && !m_symbolsAligned && x>=500 && x<=740 && y>=650 && y<=705) {
        m_symbolsAligned = true;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 1.0f);
        m_solved = true;
        LOGI("PassagePuzzle solved!");
        if (onSolve) onSolve();
    }
}

// ── CommPuzzle ────────────────────────────────────────────────────────────────
void CommPuzzle::init() {
    m_name = "Communication System";
    m_hint = "Fix antenna, power on, tune to frequency 88.5.";
    m_antennaFixed   = false;
    m_powerOn        = false;
    m_frequencySet   = false;
    m_freq           = 80.0f;
    m_targetFreq     = 88.5f;
}
void CommPuzzle::update(float /*dt*/) {}
void CommPuzzle::render() {
    g_renderer.drawRect(160, 360, 760, 580, {0.05f,0.07f,0.05f,0.96f});
    g_renderer.drawText("RADIO COMM SYSTEM", 295, 388, 20.0f, {0.3f,1.0f,0.5f,1.0f});
    g_renderer.drawText(m_hint, 175, 428, 13.0f, {0.7f,0.8f,0.7f,1.0f});

    // Antenna
    vec4 antCol = m_antennaFixed ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.5f,0.1f,0.1f,1.0f};
    g_renderer.drawRect(200, 480, 200, 80, antCol);
    g_renderer.drawText(m_antennaFixed ? "ANTENNA OK" : "ANTENNA: BROKEN", 205, 508, 13.0f, {1,1,1,1});
    if (!m_antennaFixed) {
        g_renderer.drawRect(200, 576, 200, 50, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("FIX", 278, 592, 16.0f, {1,1,1,1});
    }

    // Power
    vec4 pwrCol = m_powerOn ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.25f,0.25f,0.3f,1.0f};
    g_renderer.drawRect(450, 480, 160, 80, pwrCol);
    g_renderer.drawText(m_powerOn ? "POWER: ON" : "POWER: OFF", 458, 508, 13.0f, {1,1,1,1});
    if (m_antennaFixed) {
        g_renderer.drawRect(450, 576, 160, 50, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("TOGGLE", 462, 592, 14.0f, {1,1,1,1});
    }

    // Frequency dial
    if (m_powerOn) {
        g_renderer.drawText("Frequency: " + std::to_string((int)m_freq) + "." +
                            std::to_string((int)(std::fabs(m_freq - (int)m_freq)*10.0f)) + " MHz",
                            250, 660, 18.0f, {0.4f,1.0f,0.4f,1.0f});
        g_renderer.drawRect(200, 695, 130, 55, {0.3f,0.25f,0.3f,0.9f});
        g_renderer.drawText("TUNE -", 218, 712, 15.0f, {1,1,1,1});
        g_renderer.drawRect(660, 695, 130, 55, {0.3f,0.25f,0.3f,0.9f});
        g_renderer.drawText("TUNE +", 676, 712, 15.0f, {1,1,1,1});
        g_renderer.drawRect(380, 770, 200, 55, {0.2f,0.5f,0.2f,0.9f});
        g_renderer.drawText("TRANSMIT", 405, 787, 16.0f, {1,1,1,1});
    }
}
void CommPuzzle::onInteract(int x, int y) {
    if (m_solved) return;
    // Fix antenna
    if (!m_antennaFixed && x>=200 && x<=400 && y>=576 && y<=626) {
        m_antennaFixed = true;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.8f);
        return;
    }
    // Toggle power
    if (m_antennaFixed && x>=450 && x<=610 && y>=576 && y<=626) {
        m_powerOn = !m_powerOn;
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.9f);
        return;
    }
    if (!m_powerOn) return;
    // Tune -
    if (x>=200 && x<=330 && y>=695 && y<=750) {
        m_freq = std::max(80.0f, m_freq - 0.5f);
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.4f);
        return;
    }
    // Tune +
    if (x>=660 && x<=790 && y>=695 && y<=750) {
        m_freq = std::min(110.0f, m_freq + 0.5f);
        AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.4f);
        return;
    }
    // Transmit
    if (x>=380 && x<=580 && y>=770 && y<=825) {
        if (std::fabs(m_freq - m_targetFreq) < 0.3f) {
            m_frequencySet = true;
            m_solved = true;
            LOGI("CommPuzzle solved! Police called.");
            if (onSolve) onSolve();
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.7f);
        }
    }
}

// ── DoorMechPuzzle ────────────────────────────────────────────────────────────
void DoorMechPuzzle::init() {
    m_name   = "Door Mechanism";
    m_hint   = "Rotate the four gear symbols to match the diagram above the door.";
    m_gears  = {0,0,0,0};
    m_target = {2,1,3,0};
}
void DoorMechPuzzle::update(float /*dt*/) {}
void DoorMechPuzzle::render() {
    g_renderer.drawRect(180, 380, 720, 520, {0.07f,0.07f,0.06f,0.96f});
    g_renderer.drawText("DOOR MECHANISM", 320, 408, 22.0f, {0.9f,0.7f,0.3f,1.0f});
    g_renderer.drawText("Target: Gear positions shown on wall diagram above door.",
                        195, 448, 13.0f, {0.75f,0.75f,0.7f,1.0f});
    g_renderer.drawText("Diagram: [2][1][3][0]", 310, 478, 14.0f, {1.0f,0.85f,0.4f,1.0f});

    const char* gearLabels[] = {"|","/","-","\\"};
    for (int i = 0; i < 4; ++i) {
        float gx = 220.0f + i*170.0f;
        float gy = 530.0f;
        g_renderer.drawCircle(gx+55, gy+55, 52.0f, {0.4f,0.35f,0.2f,1.0f});
        g_renderer.drawText(gearLabels[m_gears[i]], gx+42, gy+38, 30.0f, {1,1,0.6f,1});

        g_renderer.drawRect(gx+15, gy+120, 80, 44, {0.3f,0.3f,0.35f,0.9f});
        g_renderer.drawText("TURN", gx+28, gy+136, 15.0f, {1,1,1,1});
    }

    g_renderer.drawRect(390, 780, 200, 60, {0.2f,0.5f,0.2f,0.95f});
    g_renderer.drawText("CONFIRM", 430, 798, 18.0f, {1,1,1,1});
}
void DoorMechPuzzle::onInteract(int x, int y) {
    if (m_solved) return;
    for (int i = 0; i < 4; ++i) {
        float gx = 220.0f + i*170.0f;
        if (x>=gx+15 && x<=gx+95 && y>=650 && y<=694) {
            m_gears[i] = (m_gears[i]+1) % 4;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.6f);
            return;
        }
    }
    if (x>=390 && x<=590 && y>=780 && y<=840) {
        if (m_gears == m_target) {
            m_solved = true;
            LOGI("DoorMechPuzzle solved!");
            if (onSolve) onSolve();
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            m_gears = {0,0,0,0};
        }
    }
}

// ── GateMechPuzzle ────────────────────────────────────────────────────────────
void GateMechPuzzle::init() {
    m_name = "Main Gate Control";
    m_hint = "Insert keycard, enter code 1987, then pull the release lever.";
    m_keycardInserted = false;
    m_codeEntered     = false;
    m_leverPulled     = false;
    m_gateCode        = "1987";
    m_inputCode.clear();
}
void GateMechPuzzle::update(float /*dt*/) {}
void GateMechPuzzle::render() {
    g_renderer.drawRect(160, 350, 760, 620, {0.06f,0.06f,0.07f,0.96f});
    g_renderer.drawText("MAIN GATE CONTROL", 290, 378, 20.0f, {1.0f,0.3f,0.3f,1.0f});
    g_renderer.drawText(m_hint, 175, 418, 13.0f, {0.8f,0.8f,0.8f,1.0f});

    // Step 1 keycard
    vec4 kc = m_keycardInserted ? vec4{0.1f,0.6f,0.1f,1.0f} : vec4{0.4f,0.1f,0.1f,1.0f};
    g_renderer.drawRect(200, 470, 200, 80, kc);
    g_renderer.drawText(m_keycardInserted ? "CARD: OK" : "INSERT CARD", 208, 498, 14.0f, {1,1,1,1});
    if (!m_keycardInserted) {
        g_renderer.drawRect(200, 566, 200, 50, {0.3f,0.3f,0.4f,0.9f});
        g_renderer.drawText("INSERT", 262, 582, 16.0f, {1,1,1,1});
    }

    // Step 2 code
    if (m_keycardInserted && !m_codeEntered) {
        std::string disp = m_inputCode + std::string(4-(int)m_inputCode.size(),'_');
        g_renderer.drawRect(450, 470, 260, 80, {0.15f,0.15f,0.18f,1.0f});
        g_renderer.drawText(disp, 480, 498, 26.0f, {1,1,1,1});

        for (int i = 0; i < 10; ++i) {
            float bx = 175.0f + (i%5)*115.0f;
            float by = 640.0f + (i/5)*75.0f;
            g_renderer.drawRect(bx, by, 100, 60, {0.25f,0.25f,0.3f,0.9f});
            g_renderer.drawText(std::to_string(i), bx+40, by+18, 18.0f, {1,1,1,1});
        }
        g_renderer.drawRect(200, 800, 140, 55, {0.5f,0.15f,0.15f,0.9f});
        g_renderer.drawText("CLR", 250, 816, 16.0f, {1,1,1,1});
        g_renderer.drawRect(600, 800, 140, 55, {0.2f,0.5f,0.2f,0.9f});
        g_renderer.drawText("OK", 655, 816, 16.0f, {1,1,1,1});
    }

    // Step 3 lever
    if (m_codeEntered && !m_leverPulled) {
        g_renderer.drawRect(370, 650, 220, 90, {0.3f,0.2f,0.35f,0.95f});
        g_renderer.drawText("PULL LEVER", 390, 683, 16.0f, {1,1,1,1});
    }
}
void GateMechPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    if (!m_keycardInserted) {
        if (x>=200 && x<=400 && y>=566 && y<=616) {
            if (GameState::get().inventory.test((size_t)ItemID::ITEM_KEYCARD)) {
                GameState::get().inventory.reset((size_t)ItemID::ITEM_KEYCARD);
                m_keycardInserted = true;
                AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.9f);
            } else {
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.6f);
            }
        }
        return;
    }

    if (!m_codeEntered) {
        // Digit buttons
        for (int i = 0; i < 10; ++i) {
            float bx = 175.0f + (i%5)*115.0f;
            float by = 640.0f + (i/5)*75.0f;
            if (x>=bx && x<=bx+100 && y>=by && y<=by+60) {
                if ((int)m_inputCode.size() < 4) {
                    m_inputCode += std::to_string(i);
                    AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.5f);
                }
                return;
            }
        }
        if (x>=200 && x<=340 && y>=800 && y<=855) { m_inputCode.clear(); return; }
        if (x>=600 && x<=740 && y>=800 && y<=855) {
            if (m_inputCode == m_gateCode) {
                m_codeEntered = true;
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_SUCCESS, 0.8f);
            } else {
                m_inputCode.clear();
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            }
        }
        return;
    }

    if (!m_leverPulled && x>=370 && x<=590 && y>=650 && y<=740) {
        m_leverPulled = true;
        m_solved      = true;
        GameState::get().gateOpen = true;
        AudioManager::get().playSound(SoundID::SFX_POLICE_SIREN, 1.0f);
        LOGI("GateMechPuzzle solved! Gate opening!");
        if (onSolve) onSolve();
    }
}

} // namespace TheWarden
