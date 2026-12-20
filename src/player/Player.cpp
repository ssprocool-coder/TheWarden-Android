#include "Player.h"
#include "InputManager.h"
#include "Logger.h"
#include "Settings.h"
#include <cmath>

namespace TheWarden {

Player::Player() {}

void Player::init(const vec3& startPos) {
    m_pos   = startPos;
    m_vel   = {};
    m_health= 100.0f;
    m_state = PlayerState::IDLE;
    m_currentHeight = eyeHeight;
    m_airborne = false; m_jumpY = 0; m_jumpVel = 0; m_crouchOn = false; m_bobAmt = 0;
    saveCheckpoint();
    LOGI("Player init at %.1f,%.1f,%.1f", startPos.x, startPos.y, startPos.z);
}

void Player::update(float dt) {
    if (m_state == PlayerState::DEAD) return;
    if (m_state == PlayerState::UNCONSCIOUS) return;   // brief faint, handled by the chapter manager

    auto& input = InputManager::get();
    vec2 js = input.getJoystick();
    vec2 sw = input.getCameraSwipe();      // UI units, already multiplied by the user's sensitivity

    // Camera look: horizontal swipe turns left/right, vertical swipe looks up/down.
    const float kLook = 0.0045f;           // radians per UI unit
    m_camera.applyLook(sw.x * kLook, sw.y * kLook * (Settings::get().invertY ? -1.0f : 1.0f));

    // Hiding: stay put (look around only), no movement or state changes.
    if (m_state == PlayerState::HIDING) {
        updateCamera();
        m_camera.updateShake(dt);
        return;
    }

    // Buttons: DUCK toggles, JUMP triggers on press, RUN is held.
    const bool crouchBtn = input.isButtonPressed(Button::CROUCH);
    const bool jumpBtn   = input.isButtonPressed(Button::JUMP);
    if (crouchBtn && !m_prevCrouchBtn && !m_airborne) m_crouchOn = !m_crouchOn;
    if (jumpBtn && !m_prevJumpBtn && !m_airborne) {
        if (m_crouchOn) m_crouchOn = false;                 // first press stands up
        else { m_airborne = true; m_jumpVel = 3.6f; if (onJump) onJump(); }
    }
    m_prevCrouchBtn = crouchBtn; m_prevJumpBtn = jumpBtn;

    const bool wantSprint = input.isButtonPressed(Button::SPRINT);
    const bool moving     = js.length() > 0.05f;

    if (m_crouchOn) {
        m_state = PlayerState::CROUCHING;
        m_currentHeight = lerp(m_currentHeight, crouchHeight, dt * 8.0f);
    } else {
        m_state = moving ? (wantSprint ? PlayerState::RUNNING : PlayerState::WALKING) : PlayerState::IDLE;
        m_currentHeight = lerp(m_currentHeight, eyeHeight, dt * 8.0f);
    }

    // Vertical motion (jump arc).  Ground height (stairs) is added in applyMovement.
    if (m_airborne) {
        m_jumpVel -= 11.0f * dt;
        m_jumpY   += m_jumpVel * dt;
        if (m_jumpY <= 0.0f) {
            float impact = -m_jumpVel;
            m_jumpY = 0.0f; m_jumpVel = 0.0f; m_airborne = false;
            if (onLand) onLand(impact);
            if (onFootstep) onFootstep(m_pos, 1.0f);       // landing is loud
        }
    }

    applyMovement(dt);
    emitFootstep(dt);

    // Head bob while walking/running on the ground
    const bool bobbing = !m_airborne && (m_state == PlayerState::WALKING || m_state == PlayerState::RUNNING);
    const float targetAmt = bobbing ? (m_state == PlayerState::RUNNING ? 1.0f : 0.6f) : 0.0f;
    m_bobAmt = lerp(m_bobAmt, targetAmt, dt * 6.0f);
    m_bobPhase += dt * (m_state == PlayerState::RUNNING ? 12.0f : 8.0f) * (bobbing ? 1.0f : 0.0f);

    updateCamera();
    m_camera.updateShake(dt);
}

void Player::applyMovement(float dt) {
    auto& input = InputManager::get();
    vec2  js    = input.getJoystick();

    float speed = WALK_SPEED;
    if (m_state == PlayerState::RUNNING)   speed = RUN_SPEED;
    if (m_state == PlayerState::CROUCHING) speed = CROUCH_SPEED;
    if (m_airborne) speed *= 0.85f;        // a little less control in the air

    vec3 fwd = m_camera.getForward();
    fwd.y    = 0; fwd = fwd.normalized();
    vec3 rgt = m_camera.getRight();
    rgt.y    = 0; rgt = rgt.normalized();

    // joystick up = forward, left/right = strafe
    vec3 move = (fwd * (-js.y) + rgt * js.x) * speed * dt;
    vec3 np = m_pos + move;
    if (resolveMove) np = resolveMove(m_pos, np);
    const float ground = groundHeight ? groundHeight(np) : 0.0f;
    np.y = ground + m_jumpY;
    m_pos = np;
}

void Player::updateCamera() {
    const float bob = std::sin(m_bobPhase) * 0.035f * m_bobAmt;
    m_camera.setPosition({m_pos.x, m_pos.y + m_currentHeight + bob, m_pos.z});
}

void Player::emitFootstep(float dt) {
    if (m_state != PlayerState::WALKING && m_state != PlayerState::RUNNING) {
        m_footstepTimer = 0; return;
    }
    float interval = (m_state == PlayerState::RUNNING) ? 0.3f : 0.5f;
    m_footstepTimer += dt;
    if (m_footstepTimer >= interval) {
        m_footstepTimer = 0;
        float noiseLvl  = (m_state == PlayerState::RUNNING) ? 1.0f : 0.5f;
        if (onFootstep) onFootstep(m_pos, noiseLvl);
    }
}

void Player::takeDamage(float dmg) {
    m_health -= dmg;
    m_camera.addShake(0.8f);
    if (m_health <= 0.0f) { m_health = 0; m_state = PlayerState::DEAD; }
    LOGI("Player health: %.0f", m_health);
}

void Player::heal(float amount) {
    m_health = std::min(100.0f, m_health + amount);
}

void Player::setHiding(bool h) {
    m_state = h ? PlayerState::HIDING : PlayerState::IDLE;
}

bool Player::hasItem(ItemID id) const {
    return GameState::get().inventory.test((size_t)id);
}

bool Player::pickUpItem(ItemID id) {
    auto& inv = GameState::get().inventory;
    if (inv.test((size_t)id)) return false;
    inv.set((size_t)id);
    LOGI("Picked up item %d", (int)id);
    return true;
}

bool Player::useItem(ItemID id) {
    auto& inv = GameState::get().inventory;
    if (!inv.test((size_t)id)) return false;
    inv.reset((size_t)id);
    return true;
}

float Player::currentNoise() const {
    if (m_state == PlayerState::HIDING || m_state == PlayerState::IDLE) return 0.0f;
    if (m_airborne) return 0.0f;                                   // landing makes its own noise
    const bool moving = InputManager::get().getJoystick().length() > 0.05f;
    if (!moving) return 0.0f;
    if (m_state == PlayerState::CROUCHING) return 0.15f;            // sneaking is nearly silent
    return m_state == PlayerState::RUNNING ? 1.0f : 0.5f;
}

bool Player::isMoving() const {
    return !m_airborne && (m_state == PlayerState::WALKING || m_state == PlayerState::RUNNING);
}

bool Player::getInteractionTarget(vec3& /*outPos*/, std::string& outHint) const {
    outHint = "Press [Interact]";
    return true; // simplified — world checks distance
}

void Player::saveCheckpoint() {
    m_checkPos    = m_pos;
    m_checkHealth = m_health;
    ++m_checkpointId;
    GameState::get().checkpointId = m_checkpointId;
    LOGI("Checkpoint saved #%d", m_checkpointId);
}

void Player::loadCheckpoint() {
    m_pos    = m_checkPos;
    m_health = m_checkHealth > 10.0f ? m_checkHealth : 50.0f;
    m_state  = PlayerState::IDLE;
    LOGI("Checkpoint loaded #%d", m_checkpointId);
}

} // namespace TheWarden
