#pragma once
#include "Math.h"
#include "Camera.h"
#include "GameState.h"
#include <functional>

namespace TheWarden {

enum class PlayerState {
    IDLE, WALKING, RUNNING, CROUCHING, HIDING, UNCONSCIOUS, DEAD
};

class Player {
public:
    Player();

    void init(const vec3& startPos);
    void update(float dt);

    Camera*     getCamera()   { return &m_camera; }
    const vec3& getPosition() const { return m_pos; }
    PlayerState getState()    const { return m_state; }

    float getHealth()  const { return m_health; }
    bool  isDead()     const { return m_health <= 0.0f; }
    bool  isMoving() const;
    bool  isHiding()   const { return m_state == PlayerState::HIDING; }

    void  takeDamage(float dmg);
    void  heal(float amount);
    void  setPosition(const vec3& p) { m_pos = p; }
    void  setHiding(bool h);

    // Interaction raycast
    bool  getInteractionTarget(vec3& outPos, std::string& outHint) const;

    // Inventory
    bool  hasItem(ItemID id) const;
    bool  pickUpItem(ItemID id);
    bool  useItem(ItemID id);

    // Checkpoint
    void  saveCheckpoint();
    void  loadCheckpoint();

    // Footstep callback (for Granny AI hearing)
    std::function<void(vec3, float)> onFootstep;

    float eyeHeight = 1.65f;
    float crouchHeight = 0.9f;

private:
    void applyMovement(float dt);
    void applyGravity (float dt);
    void updateCamera ();
    void emitFootstep (float dt);

    Camera m_camera;
    vec3   m_pos;
    vec3   m_vel;
    float  m_health = 100.0f;

    PlayerState m_state = PlayerState::IDLE;
    float  m_currentHeight = 1.65f;

    float  m_footstepTimer = 0.0f;
    float  m_footstepInterval = 0.5f;

    // Checkpoint data
    vec3   m_checkPos;
    float  m_checkHealth = 100.0f;
    int    m_checkpointId = 0;

    static constexpr float WALK_SPEED   = 3.0f;
    static constexpr float RUN_SPEED    = 6.0f;
    static constexpr float CROUCH_SPEED = 1.5f;
    static constexpr float INTERACT_DIST= 2.2f;
};

} // namespace TheWarden
