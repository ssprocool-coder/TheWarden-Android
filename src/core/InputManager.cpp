#include "InputManager.h"
#include "Math.h"
#include <cmath>

namespace TheWarden {

InputManager& InputManager::get() {
    static InputManager inst;
    return inst;
}

void InputManager::setScreenSize(int w, int h) {
    m_width = w;
    m_height = h;
}

TouchPoint* InputManager::findTouch(int id) {
    for (auto& t : m_touches) {
        if (t.id == id) {
            return &t;
        }
    }
    return nullptr;
}

void InputManager::releaseTouch(int id) {
    for (auto& t : m_touches) {
        if (t.id == id) {
            t.active = false;
            t.id = -1;
        }
    }
}

static bool inRegion(float nx, float ny,
                     float rx, float ry,
                     float rw, float rh) {
    return nx >= rx &&
           nx <= rx + rw &&
           ny >= ry &&
           ny <= ry + rh;
}

void InputManager::onTouchDown(int id, float px, float py) {
    float nx = px / m_width;
    float ny = py / m_height;

    TouchPoint* slot = nullptr;

    for (auto& t : m_touches) {
        if (!t.active) {
            slot = &t;
            break;
        }
    }

    if (!slot) {
        return;
    }

    slot->id = id;
    slot->x = px;
    slot->y = py;
    slot->startX = px;
    slot->startY = py;
    slot->active = true;

    if (nx < 0.40f && m_joystickTouchId < 0) {
        m_joystickTouchId = id;
        m_joystickBase = {px, py};
        m_joystick = {};
        return;
    }

    for (auto& br : m_btnRegions) {
        if (inRegion(nx, ny, br.x, br.y, br.w, br.h)) {
            m_btnState[(int)br.id] = true;
            return;
        }
    }

    if (nx >= 0.40f && m_cameraTouchId < 0) {
        m_cameraTouchId = id;
        m_cameraPrev = {px, py};
        m_cameraSwipe = {};
    }
}

void InputManager::onTouchMove(int id, float px, float py) {
    TouchPoint* tp = findTouch(id);

    if (tp) {
        tp->x = px;
        tp->y = py;
    }

    if (id == m_joystickTouchId) {
        float dx = px - m_joystickBase.x;
        float dy = py - m_joystickBase.y;

        float len = std::sqrt(dx * dx + dy * dy);

        float maxPx = joystickRadius * m_width;

        if (maxPx > 0.0f) {
            if (len > maxPx) {
                dx *= maxPx / len;
                dy *= maxPx / len;
            }

            m_joystick = {
                dx / maxPx,
                dy / maxPx
            };
        } else {
            m_joystick = {};
        }

        return;
    }

    if (id == m_cameraTouchId) {
        m_cameraSwipe = {
            px - m_cameraPrev.x,
            py - m_cameraPrev.y
        };

        m_cameraPrev = {px, py};
        return;
    }
}

void InputManager::onTouchUp(int id, float px, float py) {
    if (id == m_joystickTouchId) {
        m_joystickTouchId = -1;
        m_joystick = {};
    }

    if (id == m_cameraTouchId) {
        m_cameraTouchId = -1;
        m_cameraSwipe = {};
    }

    float nx = px / m_width;
    float ny = py / m_height;

    for (auto& br : m_btnRegions) {
        if (inRegion(nx, ny, br.x, br.y, br.w, br.h)) {
            m_btnState[(int)br.id] = false;
        }
    }

    releaseTouch(id);
}

void InputManager::update(float /*dt*/) {
    m_btnPrev = m_btnState;
    m_cameraSwipe = {};
}

bool InputManager::isButtonPressed(Button b) const {
    return m_btnState[(int)b];
}

bool InputManager::isButtonJustPressed(Button b) const {
    return m_btnState[(int)b] && !m_btnPrev[(int)b];
}

} // namespace TheWarden
