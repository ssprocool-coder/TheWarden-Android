#include "UI.h"
#include "Logger.h"
#include <algorithm>

namespace TheWarden {

void DialogueUI::playSequence(const std::vector<DialogueLine>& lines,
                               std::function<void()> onDone) {
    m_lines   = lines;
    m_lineIdx = 0;
    m_timer   = lines.empty() ? 0.0f : lines[0].duration;
    m_onDone  = onDone;
    m_playing = !lines.empty();
    m_typeTimer  = 0.0f;
    m_charReveal = 0;
    LOGI("Dialogue: %zu lines", lines.size());
}

void DialogueUI::update(float dt) {
    if (!m_playing) return;

    // Typewriter effect
    m_typeTimer += dt * 30.0f; // 30 chars/sec
    if (m_lineIdx < (int)m_lines.size()) {
        m_charReveal = (int)m_typeTimer;
        int maxChars = (int)m_lines[m_lineIdx].text.size();
        if (m_charReveal > maxChars) m_charReveal = maxChars;
    }

    m_timer -= dt;
    if (m_timer <= 0.0f) advance();
}

void DialogueUI::onTouch() {
    // Tap to skip to end of current line, or advance
    if (!m_playing) return;
    if (m_lineIdx < (int)m_lines.size()) {
        int maxChars = (int)m_lines[m_lineIdx].text.size();
        if (m_charReveal < maxChars) {
            m_charReveal = maxChars; // reveal all
            m_typeTimer  = (float)maxChars;   // (update() derives the reveal from this)
        } else {
            advance();
        }
    }
}

void DialogueUI::advance() {
    ++m_lineIdx;
    if (m_lineIdx >= (int)m_lines.size()) {
        m_playing = false;
        // Move the callback out first: it usually starts the next sequence, which
        // overwrites m_onDone while it is still executing.
        auto cb = std::move(m_onDone);
        m_onDone = nullptr;
        if (cb) cb();
        return;
    }
    m_timer      = m_lines[m_lineIdx].duration;
    m_typeTimer  = 0.0f;
    m_charReveal = 0;
}

void DialogueUI::skipAll() {
    if (!m_playing) return;
    m_lineIdx = (int)m_lines.size() - 1;     // jump to the last line, then finish it
    m_timer = 0.0f;
    advance();
}

// Cached so touches can be hit-tested against the same rectangle that was drawn.
static float s_dlgW = 1280, s_dlgH = 720;

bool DialogueUI::hitSkip(float ux, float uy) const {
    return m_lines.size() > 1 && ux >= s_dlgW - 190 && ux <= s_dlgW - 20 && uy >= s_dlgH - 182 && uy <= s_dlgH - 134;
}

void DialogueUI::render(Renderer& rend, int, int) {
    if (!m_playing || m_lineIdx >= (int)m_lines.size()) return;
    rend.resetUICanvas();
    const float W = rend.uiWidth(), H = rend.uiHeight();
    s_dlgW = W; s_dlgH = H;
    const float ph = 190;

    rend.drawRect(0, H - ph, W, ph, {0.0f, 0.0f, 0.0f, 0.80f});
    rend.drawRect(0, H - ph, W, 3, {0.55f, 0.12f, 0.12f, 0.9f});

    const auto& line = m_lines[m_lineIdx];
    const float sw = std::max(200.0f, rend.textWidth(line.speaker, 24.0f) + 50.0f);
    rend.drawRect(W * 0.04f, H - ph - 16, sw, 38, {0.55f, 0.12f, 0.12f, 0.95f});
    rend.drawText(line.speaker, W * 0.04f + 20, H - ph - 8, 24.0f, {1, 1, 1, 1});

    std::string revealed = line.text.substr(0, std::min(m_charReveal, (int)line.text.size()));
    rend.drawTextWrapped(revealed, W * 0.05f, H - ph + 34, W * 0.90f - (m_lines.size() > 1 ? 200.0f : 0.0f), 24.0f, {0.95f, 0.95f, 0.90f, 1});

    if (m_charReveal >= (int)line.text.size())
        rend.drawText("Tap to continue", W - 250, H - 34, 16.0f, {0.7f, 0.7f, 0.7f, 0.9f});

    if (m_lines.size() > 1) {            // SKIP button (whole sequence)
        rend.drawRect(W - 190, H - 182, 170, 48, {0.20f, 0.12f, 0.12f, 0.95f});
        rend.drawText("SKIP >>", W - 190 + (170 - rend.textWidth("SKIP >>", 20.0f)) * 0.5f, H - 182 + 14, 20.0f, {0.9f, 0.9f, 0.9f, 1});
    }
}

} // namespace TheWarden
