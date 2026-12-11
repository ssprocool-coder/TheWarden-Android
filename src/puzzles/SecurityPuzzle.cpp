#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Logger.h"

namespace TheWarden {


void SecurityPuzzle::init() {
    m_name = "Security Panel";
    m_hint = "Flip the correct switches. Blueprint on the wall shows the pattern.";
    m_switches = {false,false,false,false,false,false};
    m_target   = {true, false,true, true, false,true };
}

void SecurityPuzzle::update(float /*dt*/) {}

void SecurityPuzzle::render() {
    g_renderer.drawRect(180, 360, 720, 560, {0.06f,0.07f,0.08f,0.96f});
    g_renderer.drawText("SECURITY PANEL", 320, 388, 22.0f, {0.4f,0.8f,1.0f,1.0f});
    g_renderer.drawText("Pattern (from blueprint): ON OFF ON ON OFF ON",
                        195, 428, 13.0f, {0.75f,0.8f,0.75f,1.0f});

    for (int i = 0; i < 6; ++i) {
        float sx = 210.0f + (i%3) * 220.0f;
        float sy = 490.0f + (i/3) * 180.0f;
        bool  on = m_switches[i];
        g_renderer.drawRect(sx, sy, 160, 100,
                            on ? vec4{0.1f,0.7f,0.1f,1.0f}
                               : vec4{0.25f,0.10f,0.10f,1.0f});
        g_renderer.drawText(std::string("SW") + (char)('1'+i),
                            sx+55, sy+14, 16.0f, {0.9f,0.9f,0.9f,1});
        g_renderer.drawText(on ? "ON" : "OFF", sx+58, sy+52, 20.0f, {1,1,1,1});
    }

    // Confirm button
    g_renderer.drawRect(390, 870, 220, 60, {0.2f,0.5f,0.2f,0.95f});
    g_renderer.drawText("CONFIRM", 430, 888, 18.0f, {1,1,1,1});
}

void SecurityPuzzle::onInteract(int x, int y) {
    if (m_solved) return;

    for (int i = 0; i < 6; ++i) {
        float sx = 210.0f + (i%3)*220.0f;
        float sy = 490.0f + (i/3)*180.0f;
        if (x>=sx && x<=sx+160 && y>=sy && y<=sy+100) {
            m_switches[i] = !m_switches[i];
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.7f);
            return;
        }
    }

    // Confirm
    if (x>=390 && x<=610 && y>=870 && y<=930) {
        if (m_switches == m_target) {
            m_solved = true;
            LOGI("SecurityPuzzle solved!");
            if (onSolve) onSolve();
        } else {
            AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.8f);
            m_switches.assign(6, false);
            LOGI("SecurityPuzzle: wrong pattern");
        }
    }
}

} // namespace TheWarden
