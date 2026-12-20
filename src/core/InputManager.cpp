#include "InputManager.h"
#include "Math.h"
#include <cmath>

namespace TheWarden {

InputManager& InputManager::get() {
    static InputManager inst;
    static bool init = false;
    if (!init) { init = true; for (int& t : inst.m_btnTouch) t = -1; inst.buildLayout(); }
    return inst;
}

void InputManager::setScreenSize(int w, int h) {
    m_width = w; m_height = h;
    buildLayout();
}

// Landscape-first layout in UI units (1 unit = min(W,H)/720 px).  The same rectangles are
// used for hit-testing here and for drawing in TouchControls::render, so they cannot drift.
void InputManager::buildLayout() {
    m_unit = std::max(1.0f, (float)std::min(m_width, m_height) / 720.0f);
    const float dw = m_width / m_unit, dh = m_height / m_unit;
    m_layout.dw = dw; m_layout.dh = dh;
    auto rc = [&](Button b, float cx, float cy, float sz) {
        m_layout.btn[(int)b] = { cx - sz*0.5f, cy - sz*0.5f, sz, sz };
    };
    rc(Button::INTERACT,  dw - 110, dh - 130, 112);
    rc(Button::JUMP,      dw - 250, dh -  80,  92);
    rc(Button::SPRINT,    dw - 250, dh - 190,  84);
    rc(Button::CROUCH,    dw - 110, dh - 250,  84);
    rc(Button::INVENTORY, dw - 130, 56, 72);
    rc(Button::PAUSE,     dw -  50, 56, 72);
    m_layout.joyCenter = { 150.0f, dh - 150.0f };
    m_layout.joyRadius = 80.0f;
    m_layout.lookMinX  = dw * 0.42f;
}

TouchPoint* InputManager::findTouch(int id) {
    for (auto& t : m_touches) if (t.active && t.id == id) return &t;
    return nullptr;
}

void InputManager::releaseTouch(int id) {
    for (auto& t : m_touches) if (t.id == id) { t.active = false; t.id = -1; }
}

void InputManager::releaseAll() {
    for (auto& t : m_touches) { t.active = false; t.id = -1; }
    for (int i = 0; i < (int)Button::COUNT; ++i) { m_btnState[i] = false; m_btnLatch[i] = false; m_btnTouch[i] = -1; }
    m_joystickTouchId = -1; m_joystickActive = false; m_joystick = {};
    m_cameraTouchId = -1;   m_cameraSwipe = {};
}

void InputManager::onTouchDown(int id, float px, float py) {
    const float ux = px / m_unit, uy = py / m_unit;

    TouchPoint* slot = nullptr;
    for (auto& t : m_touches) if (!t.active) { slot = &t; break; }
    if (!slot) return;
    slot->id = id; slot->x = px; slot->y = py; slot->startX = px; slot->startY = py; slot->active = true;

    // 1) on-screen buttons win over everything else
    for (int b = 0; b < (int)Button::COUNT; ++b) {
        const URect& r = m_layout.btn[b];
        if (ux >= r.x && ux <= r.x + r.w && uy >= r.y && uy <= r.y + r.h && m_btnTouch[b] < 0) {
            m_btnState[b] = true; m_btnLatch[b] = true; m_btnTouch[b] = id;
            return;
        }
    }
    // 2) left part of the screen: floating movement stick
    if (ux < m_layout.lookMinX && m_joystickTouchId < 0) {
        m_joystickTouchId = id; m_joystickActive = true;
        m_joystickBase = {px, py};
        m_joystickBaseUI = {ux, uy};
        m_joystick = {};
        return;
    }
    // 3) everything else: camera look
    if (ux >= m_layout.lookMinX && m_cameraTouchId < 0) {
        m_cameraTouchId = id;
        m_cameraPrev = {px, py};
    }
}

void InputManager::onTouchMove(int id, float px, float py) {
    if (TouchPoint* tp = findTouch(id)) { tp->x = px; tp->y = py; }

    if (id == m_joystickTouchId) {
        float dx = px - m_joystickBase.x, dy = py - m_joystickBase.y;
        const float maxPx = m_layout.joyRadius * m_unit;
        float len = std::sqrt(dx*dx + dy*dy);
        if (len > maxPx) {       // drag the base along so the stick never "runs out"
            float k = (len - maxPx) / len;
            m_joystickBase.x += dx * k; m_joystickBase.y += dy * k;
            m_joystickBaseUI = {m_joystickBase.x / m_unit, m_joystickBase.y / m_unit};
            dx = px - m_joystickBase.x; dy = py - m_joystickBase.y; len = maxPx;
        }
        float mag = len / maxPx;                       // 0..1
        const float dead = 0.12f;
        if (mag < dead) { m_joystick = {}; return; }
        float scaled = (mag - dead) / (1.0f - dead);   // remove dead zone, keep 0..1 range
        m_joystick = { dx / len * scaled, dy / len * scaled };
        return;
    }
    if (id == m_cameraTouchId) {
        // accumulate: several MOVE events can arrive between two frames
        m_cameraSwipe = m_cameraSwipe + vec2{(px - m_cameraPrev.x) / m_unit, (py - m_cameraPrev.y) / m_unit} * lookSensitivity;
        m_cameraPrev = {px, py};
    }
}

void InputManager::onTouchUp(int id, float /*px*/, float /*py*/) {
    if (id == m_joystickTouchId) { m_joystickTouchId = -1; m_joystickActive = false; m_joystick = {}; }
    if (id == m_cameraTouchId)   { m_cameraTouchId = -1; }
    for (int b = 0; b < (int)Button::COUNT; ++b)
        if (m_btnTouch[b] == id) { m_btnTouch[b] = -1; m_btnState[b] = false; }
    releaseTouch(id);
}

void InputManager::update(float) {}

// Previously this reset happened at the START of the update, i.e. before the player
// read the swipe, so camera rotation never worked.
void InputManager::endFrame() {
    m_btnPrev = m_btnState;
    m_btnLatch = m_btnState;              // a tap shorter than one frame is still seen once
    m_cameraSwipe = {};
}

bool InputManager::isButtonPressed(Button b) const { return m_btnState[(int)b] || m_btnLatch[(int)b]; }
bool InputManager::isButtonJustPressed(Button b) const { return (m_btnState[(int)b] || m_btnLatch[(int)b]) && !m_btnPrev[(int)b]; }

} // namespace TheWarden
