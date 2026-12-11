#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Logger.h"

namespace TheWarden {


void CircuitPuzzle::init() {
    m_name = "Electrical Circuit";
    m_hint = "Connect the wires from left nodes to right nodes to restore power.";
    // 4 wires: each connects fromNode -> toNode
    // Solution: wire i connects left-i to right-i
    m_wires = {
        {false, 0, 2},   // wire 0: left-0 must go to right-2
        {false, 1, 0},   // wire 1: left-1 must go to right-0
        {false, 2, 3},   // wire 2
        {false, 3, 1},   // wire 3
    };
}

void CircuitPuzzle::update(float /*dt*/) {
    if (!m_solved && circuitComplete()) {
        m_solved = true;
        LOGI("CircuitPuzzle solved!");
        if (onSolve) onSolve();
    }
}

bool CircuitPuzzle::circuitComplete() const {
    for (auto& w : m_wires)
        if (!w.connected) return false;
    return true;
}

void CircuitPuzzle::render() {
    g_renderer.drawRect(150, 350, 780, 600, {0.06f,0.08f,0.06f,0.96f});
    g_renderer.drawText("CIRCUIT BOARD", 330, 375, 22.0f, {0.3f,1.0f,0.3f,1.0f});
    g_renderer.drawText(m_hint, 165, 415, 13.0f, {0.7f,0.9f,0.7f,1.0f});

    // Draw 4 left nodes and 4 right nodes with lines
    for (int i = 0; i < 4; ++i) {
        float ly = 480.0f + i * 90.0f;
        // Left node
        g_renderer.drawCircle(230.0f, ly, 22.0f, {0.2f,0.8f,0.2f,1.0f});
        g_renderer.drawText("L" + std::to_string(i), 218, ly-10, 16.0f, {1,1,1,1});
        // Right node
        g_renderer.drawCircle(850.0f, ly, 22.0f, {0.8f,0.2f,0.2f,1.0f});
        g_renderer.drawText("R" + std::to_string(i), 838, ly-10, 16.0f, {1,1,1,1});
    }

    // Draw connected wires
    for (int i = 0; i < (int)m_wires.size(); ++i) {
        if (m_wires[i].connected) {
            float ly = 480.0f + m_wires[i].fromNode * 90.0f;
            float ry = 480.0f + m_wires[i].toNode  * 90.0f;
            // Draw a simple box representing the wire path
            float miny = std::min(ly,ry), maxy = std::max(ly,ry);
            vec4 wCol = {0.2f,0.9f,0.2f,0.9f};
            g_renderer.drawRect(252, ly-4, 598, 8, wCol);
            g_renderer.drawRect(842, miny, 8, maxy-miny+8, wCol);
        }
    }

    // Tap buttons to connect each wire
    for (int i = 0; i < (int)m_wires.size(); ++i) {
        float by = 480.0f + i * 90.0f - 22.0f;
        vec4 col = m_wires[i].connected ? vec4{0.1f,0.6f,0.1f,0.9f}
                                        : vec4{0.3f,0.3f,0.35f,0.9f};
        g_renderer.drawRect(500, by, 80, 44, col);
        g_renderer.drawText(m_wires[i].connected ? "ON" : "TAP",
                            516, by+13, 16.0f, {1,1,1,1});
    }
}

void CircuitPuzzle::onInteract(int x, int y) {
    if (m_solved) return;
    for (int i = 0; i < (int)m_wires.size(); ++i) {
        float by = 480.0f + i * 90.0f - 22.0f;
        if (x >= 500 && x <= 580 && y >= by && y <= by+44) {
            m_wires[i].connected = !m_wires[i].connected;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.7f);
            return;
        }
    }
}

} // namespace TheWarden
