#include "Player.h"
#include "InputManager.h"
#include "Logger.h"
#include "AudioManager.h"
#include <cmath>

namespace TheWarden {

Player::Player() {}

void Player::init(const vec3& startPos) {
    m_pos   = startPos;
    m_vel   = {};
    m_health= 100.0f;
    m_state = PlayerState::IDLE;
    m_currentHeight = eyeHeight;
    saveCheckpoint();
    LOGI("Player init at %.1f,%.1f,%.1f", startPos.x, startPos.y, startPos.z);
}

void Player::update(float dt) {
    if (m_state == PlayerState::DEAD) return;
    if (m_state == PlayerState::UNCONSCIOUS) {
        // brief faint — do nothing for a moment (handled by chapter manager)
        return;
    }

    auto& input = InputManager::get();
    vec2 js = input.getJoystick();
    vec2 sw = input.getCameraSwipe();

    // Camera look from swipe
    float lookSensitivity = 0.003f;
    m_camera.applyLook(sw.x * lookSensitivity, sw.y * lookSensitivity);

    // Sprint / crouch
    bool wantSprint  = input.isButtonPressed(Button::SPRINT);
    bool wantCrouch  = input.isButtonPressed(Button::CROUCH);

    if (wantCrouch) {
        m_state = PlayerState::CROUCHING;
        m_currentHeight = lerp(m_currentHeight, crouchHeight, dt * 8.0f);
    } else {
        if (js.length() > 0.05f) {
            m_state = wantSprint ? PlayerState::RUNNING : PlayerState::WALKING;
        } else {
            m_state = PlayerState::IDLE;
        }
        m_currentHeight = lerp(m_currentHeight, eyeHeight, dt * 8.0f);
    }

    applyMovement(dt);
    emitFootstep(dt);
    updateCamera();
    m_camera.updateShake(dt);
}

void Player::applyMovement(float dt) {
    auto& input = InputManager::get();
    vec2  js    = input.getJoystick();

    float speed = WALK_SPEED;
    if (m_state == PlayerState::RUNNING)   speed = RUN_SPEED;
    if (m_state == PlayerState::CROUCHING) speed = CROUCH_SPEED;

    vec3 fwd = m_camera.getForward();
    fwd.y    = 0; fwd = fwd.normalized();
    vec3 rgt = m_camera.getRight();
    rgt.y    = 0; rgt = rgt.normalized();

    vec3 move = (fwd * (-js.y) + rgt * js.x) * speed * dt;
    m_pos     = m_pos + move;
}

void Player::updateCamera() {
    m_camera.setPosition({m_pos.x, m_pos.y + m_currentHeight, m_pos.z});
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
    const bool wasHiding = m_state == PlayerState::HIDING;
    m_state = h ? PlayerState::HIDING : PlayerState::IDLE;
    if (h && !wasHiding) AudioManager::get().playSound(SoundID::SFX_LOCKER, 0.8f);
}

bool Player::hasItem(ItemID id) const {
    return GameState::get().inventory.test((size_t)id);
}

bool Player::pickUpItem(ItemID id) {
    auto& inv = GameState::get().inventory;
    if (inv.test((size_t)id)) return false;
    inv.set((size_t)id);
    AudioManager::get().playSound(SoundID::SFX_PICKUP, 0.8f);
    LOGI("Picked up item %d", (int)id);
    return true;
}

bool Player::useItem(ItemID id) {
    auto& inv = GameState::get().inventory;
    if (!inv.test((size_t)id)) return false;
    inv.reset((size_t)id);
    return true;
}

bool Player::isMoving() const {
    return m_state == PlayerState::WALKING || m_state == PlayerState::RUNNING;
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
