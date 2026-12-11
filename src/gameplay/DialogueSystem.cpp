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
        } else {
            advance();
        }
    }
}

void DialogueUI::advance() {
    ++m_lineIdx;
    if (m_lineIdx >= (int)m_lines.size()) {
        m_playing = false;
        if (m_onDone) m_onDone();
        return;
    }
    m_timer      = m_lines[m_lineIdx].duration;
    m_typeTimer  = 0.0f;
    m_charReveal = 0;
}

void DialogueUI::render(Renderer& rend, int w, int h) {
    if (!m_playing || m_lineIdx >= (int)m_lines.size()) return;
    float fw = (float)w, fh = (float)h;

    // Background panel
    rend.drawRect(0, fh * 0.72f, fw, fh * 0.28f, {0.0f,0.0f,0.0f,0.78f});

    // Speaker name bar
    rend.drawRect(fw*0.04f, fh*0.74f, fw*0.40f, 0.036f*fh, {0.55f,0.12f,0.12f,0.95f});

    // Speaker name text
    const auto& line = m_lines[m_lineIdx];
    rend.drawText(line.speaker, fw*0.06f, fh*0.745f, 18.0f, {1.0f,1.0f,1.0f,1.0f});

    // Dialogue text (revealed chars)
    std::string revealed = line.text.substr(0, std::min(m_charReveal,(int)line.text.size()));
    rend.drawText(revealed, fw*0.05f, fh*0.79f, 16.0f, {0.95f,0.95f,0.90f,1.0f});

    // "Tap to continue" hint
    if (m_charReveal >= (int)line.text.size()) {
        rend.drawText("Tap to continue", fw*0.70f, fh*0.96f, 13.0f, {0.7f,0.7f,0.7f,0.8f});
    }
}

} // namespace TheWarden
