#pragma once
#include "Math.h"

namespace TheWarden {

class Camera {
public:
    Camera();

    void setPosition(const vec3& pos) { m_pos = pos; }
    void setYaw  (float y) { m_yaw   = y; }
    void setPitch(float p) { m_pitch = p; }
    float getYaw()   const { return m_yaw; }
    float getPitch() const { return m_pitch; }

    void applyLook(float dyaw, float dpitch);
    void update();

    mat4 getView()       const;
    mat4 getProjection(float aspect) const;

    vec3 getPosition()   const { return m_pos; }
    vec3 getForward()    const { return m_forward; }
    vec3 getRight()      const { return m_right; }

    float fovY  = toRad(70.0f);
    float nearZ = 0.05f;
    float farZ  = 150.0f;

    // Camera shake
    void addShake(float strength);
    void updateShake(float dt);

private:
    vec3  m_pos;
    float m_yaw   = 0.0f;
    float m_pitch = 0.0f;
    vec3  m_forward;
    vec3  m_right;
    vec3  m_up;

    float m_shakeAmount   = 0.0f;
    float m_shakeDecay    = 3.0f;
    vec3  m_shakeOffset;
};

} // namespace TheWarden
