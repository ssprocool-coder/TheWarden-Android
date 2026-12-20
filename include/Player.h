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
    bool  isCrouching() const { return m_state == PlayerState::CROUCHING; }
    bool  isAirborne()  const { return m_airborne; }
    bool  isRunning()   const { return m_state == PlayerState::RUNNING; }
    float currentNoise() const;          // 0..1 how loud the player is right now (stealth)
    void  setCrouch(bool c) { m_crouchOn = c; }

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
    std::function<void()>            onJump;
    std::function<void(float)>       onLand;      // impact speed

    // Set by the engine: world collision and floor height (stairs).
    std::function<vec3(const vec3&, const vec3&)> resolveMove;
    std::function<float(const vec3&)>             groundHeight;
    float radius = 0.35f;

    float eyeHeight = 1.65f;
    float crouchHeight = 0.9f;

private:
    void applyMovement(float dt);
    void applyGravity (float dt);
    void updateCamera ();
    void emitFootstep (float dt);

    // jumping / crouch toggle / head bob
    bool   m_airborne = false;
    float  m_jumpY = 0.0f, m_jumpVel = 0.0f;
    bool   m_crouchOn = false, m_prevCrouchBtn = false, m_prevJumpBtn = false;
    float  m_bobPhase = 0.0f, m_bobAmt = 0.0f;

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
