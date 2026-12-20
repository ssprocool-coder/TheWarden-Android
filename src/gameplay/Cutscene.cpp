#include "Cutscene.h"
#include "Logger.h"
#include <cmath>
#include <algorithm>

namespace TheWarden {

static float smooth(float t) { t = std::max(0.0f, std::min(1.0f, t)); return t * t * (3.0f - 2.0f * t); }
static float lerpAngle(float a, float b, float t) {
    float d = std::fmod(b - a + PI, 2.0f * PI);
    if (d < 0) d += 2.0f * PI;
    return a + (d - PI) * t;
}

float CutsceneSystem::total() const {
    float t = 0.0f;
    for (const auto& k : m_c.keys) t += k.dur;
    return t;
}

void CutsceneSystem::play(const Cutscene& c, std::function<void()> onDone) {
    m_c = c; m_t = 0.0f; m_active = !c.keys.empty(); m_onDone = std::move(onDone);
    if (m_active) applyCamera();
    LOGI("Cutscene start (%.1fs, %zu keys)", total(), c.keys.size());
    if (!m_active && m_onDone) { auto cb = std::move(m_onDone); m_onDone = nullptr; cb(); }
}

void CutsceneSystem::applyCamera() {
    const auto& k = m_c.keys;
    if (k.empty()) return;
    float t = m_t, acc = 0.0f;
    size_t i = 0;
    for (; i + 1 < k.size(); ++i) { if (t < acc + k[i].dur) break; acc += k[i].dur; }
    vec3 p = k[i].pos; float yaw = k[i].yaw, pitch = k[i].pitch;
    if (i + 1 < k.size()) {
        const float u = smooth((t - acc) / std::max(0.001f, k[i].dur));
        p = k[i].pos * (1 - u) + k[i + 1].pos * u;
        yaw = lerpAngle(k[i].yaw, k[i + 1].yaw, u);
        pitch = k[i].pitch + (k[i + 1].pitch - k[i].pitch) * u;
    }
    m_cam.setPosition(p); m_cam.setYaw(yaw); m_cam.setPitch(pitch); m_cam.update();
}

void CutsceneSystem::update(float dt, bool hold) {
    if (!m_active) return;
    m_t += dt;
    const float T = total();
    if (m_t > T) m_t = T;                                   // camera holds on the last key
    applyCamera();
    if (m_t >= T && !hold) {
        m_active = false;
        auto cb = std::move(m_onDone); m_onDone = nullptr;
        if (cb) cb();
    }
}

void CutsceneSystem::skip() {
    if (!m_active) return;
    m_active = false;
    auto cb = std::move(m_onDone); m_onDone = nullptr;
    if (cb) cb();
}

bool CutsceneSystem::hitSkip(float ux, float uy) const {
    return m_active && ux >= m_uw * 0.5f - 85 && ux <= m_uw * 0.5f + 85 && uy >= 20 && uy <= 68;
}

void CutsceneSystem::render(Renderer& rend) {
    if (!m_active) return;
    rend.resetUICanvas();
    m_uw = rend.uiWidth(); m_uh = rend.uiHeight();
    const float T = total();
    if (m_c.letterbox) {
        const float bar = m_uh * 0.11f * smooth(m_t / 0.6f);
        rend.drawRect(0, 0, m_uw, bar, {0, 0, 0, 1});
        rend.drawRect(0, m_uh - bar, m_uw, bar, {0, 0, 0, 1});
    }
    float fade = 0.0f;
    if (m_c.fadeIn  > 0 && m_t < m_c.fadeIn)        fade = 1.0f - m_t / m_c.fadeIn;
    if (m_c.fadeOut > 0 && m_t > T - m_c.fadeOut)   fade = std::max(fade, (m_t - (T - m_c.fadeOut)) / m_c.fadeOut);
    if (fade > 0.001f) rend.drawRect(0, 0, m_uw, m_uh, {0, 0, 0, std::min(1.0f, fade)});
    rend.drawRect(m_uw * 0.5f - 85, 20, 170, 48, {0.12f, 0.12f, 0.16f, 0.85f});
    rend.drawText("SKIP >>", m_uw * 0.5f - rend.textWidth("SKIP >>", 20.0f) * 0.5f, 34, 20.0f, {0.9f, 0.9f, 0.9f, 1});
}

} // namespace TheWarden
