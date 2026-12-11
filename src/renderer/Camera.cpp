#include "Camera.h"
#include <cmath>

namespace TheWarden {

Camera::Camera() { update(); }

void Camera::applyLook(float dyaw, float dpitch) {
    m_yaw   += dyaw;
    m_pitch -= dpitch;
    m_pitch  = clamp(m_pitch, toRad(-85.0f), toRad(85.0f));
    update();
}

void Camera::update() {
    float cp = std::cos(m_pitch), sp = std::sin(m_pitch);
    float cy = std::cos(m_yaw),   sy = std::sin(m_yaw);
    m_forward = vec3{sy*cp, sp, cy*cp}.normalized();
    m_right   = m_forward.cross({0,1,0}).normalized();
    m_up      = m_right.cross(m_forward);
}

mat4 Camera::getView() const {
    vec3 eye = m_pos + m_shakeOffset;
    return mat4::lookAt(eye, eye + m_forward, {0,1,0});
}

mat4 Camera::getProjection(float aspect) const {
    return mat4::perspective(fovY, aspect, nearZ, farZ);
}

void Camera::addShake(float strength) {
    m_shakeAmount = std::min(m_shakeAmount + strength, 1.0f);
}

void Camera::updateShake(float dt) {
    if (m_shakeAmount <= 0.001f) { m_shakeOffset = {}; return; }
    m_shakeAmount = std::max(0.0f, m_shakeAmount - m_shakeDecay * dt);
    // Simple random shake via sin modulation
    static float t = 0; t += dt * 17.3f;
    float s = m_shakeAmount * 0.05f;
    m_shakeOffset = {std::sin(t*1.3f)*s, std::sin(t*2.1f)*s, 0};
}

} // namespace TheWarden
