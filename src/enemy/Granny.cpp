#include "Granny.h"
#include "Renderer.h"
#include "Logger.h"
#include <cmath>
#include <algorithm>

namespace TheWarden {


Granny::Granny() {}

void Granny::init(const vec3& startPos, std::vector<PatrolNode> patrol) {
    m_pos       = startPos;
    m_patrolPath= std::move(patrol);
    m_state     = GrannyState::PATROL;
    LOGI("Granny initialised at %.1f,%.1f,%.1f", startPos.x,startPos.y,startPos.z);
}

// ── Helpers ───────────────────────────────────────────────────────────────────
bool Granny::withinBaseBoundary(const vec3& pos) const {
    return pos.z < m_baseBoundaryZ;
}

bool Granny::canSeePlayer(const vec3& playerPos) const {
    vec3 diff = playerPos - m_pos;
    float d   = diff.length();
    if (d > m_sightRange) return false;

    // Field of view check
    vec3 dn   = diff.normalized();
    float dot = dn.dot(m_facing);
    float cosHalf = std::cos(toRad(m_sightFOV * 0.5f));
    return dot >= cosHalf;
}

void Granny::moveTowards(const vec3& target, float speed, float dt) {
    vec3 diff = target - m_pos;
    diff.y    = 0;
    float d   = diff.length();
    if (d < 0.1f) return;

    vec3 dir  = diff.normalized();

    // Block if trying to cross boundary
    vec3 nextPos = m_pos + dir * speed * dt;
    if (withinBaseBoundary(nextPos)) return;

    m_pos    = nextPos;
    m_facing = dir;
    m_yaw    = std::atan2(dir.x, dir.z);
}

void Granny::hearSound(const vec3& soundPos, float intensity) {
    if (!isActive) return;
    float dist = (soundPos - m_pos).length();
    if (dist > m_hearRange * intensity) return;

    if (m_state == GrannyState::PATROL || m_state == GrannyState::RETURN_PATROL) {
        m_state = GrannyState::INVESTIGATE;
        m_investigateTarget = soundPos;
        m_investigateTimer  = 5.0f;
        LOGD("Granny heard sound at %.1f,%.1f,%.1f", soundPos.x,soundPos.y,soundPos.z);
    }
}

// ── Main update ───────────────────────────────────────────────────────────────
void Granny::update(float dt, const vec3& playerPos, bool playerVisible,
                    float noiseLevel, bool playerHiding) {
    if (!isActive) return;

    m_distToPlayer = (playerPos - m_pos).length();

    // Bat swing timer
    if (m_batSwingTimer > 0) m_batSwingTimer -= dt;

    // Catch check
    if (m_state == GrannyState::CHASE && m_distToPlayer < m_catchRange) {
        if (!playerHiding) {
            m_batSwingTimer = 0.5f;
            if (onPlayerCaught) onPlayerCaught();
            m_state = GrannyState::RETURN_PATROL;
            LOGI("Granny caught player!");
            return;
        }
    }

    // Stun
    if (m_state == GrannyState::STUNNED) {
        m_stunTimer -= dt;
        if (m_stunTimer <= 0) m_state = GrannyState::PATROL;
        return;
    }

    // Hear player noise
    if (noiseLevel > 0.1f && m_state != GrannyState::CHASE) {
        hearSound(playerPos, noiseLevel);
    }

    // Sight detection
    if (playerVisible && canSeePlayer(playerPos) && !playerHiding) {
        if (m_state != GrannyState::CHASE) {
            m_state = GrannyState::ALERT;
            LOGI("Granny spotted player!");
        }
        m_lastKnownPlayer = playerPos;
        m_state = GrannyState::CHASE;
    }

    switch (m_state) {
    case GrannyState::PATROL:      updatePatrol    (dt);            break;
    case GrannyState::INVESTIGATE: updateInvestigate(dt);           break;
    case GrannyState::ALERT:
    case GrannyState::CHASE:       updateChase(dt, playerPos);      break;
    case GrannyState::SEARCH:      updateSearch    (dt);            break;
    case GrannyState::RETURN_PATROL:
        updatePatrol(dt);
        break;
    default: break;
    }
}

void Granny::updatePatrol(float dt) {
    if (m_patrolPath.empty()) return;

    auto& node = m_patrolPath[m_patrolIndex];
    float d    = (node.pos - m_pos).length();

    if (d < 0.5f) {
        m_waitTimer -= dt;
        if (m_waitTimer <= 0) {
            m_patrolIndex = (m_patrolIndex + 1) % (int)m_patrolPath.size();
            m_waitTimer   = m_patrolPath[m_patrolIndex].waitTime;
        }
    } else {
        moveTowards(node.pos, m_patrolSpeed, dt);
    }
}

void Granny::updateInvestigate(float dt) {
    float d = (m_investigateTarget - m_pos).length();
    if (d < 1.0f) {
        m_investigateTimer -= dt;
        if (m_investigateTimer <= 0) {
            m_state = GrannyState::RETURN_PATROL;
        }
    } else {
        moveTowards(m_investigateTarget, m_investigSpeed, dt);
    }
}

void Granny::updateChase(float dt, const vec3& playerPos) {
    // Don't cross boundary
    if (withinBaseBoundary(playerPos)) {
        m_state = GrannyState::SEARCH;
        m_searchTimer = 8.0f;
        return;
    }
    m_lastKnownPlayer = playerPos;
    moveTowards(playerPos, m_chaseSpeed, dt);

    if (m_distToPlayer > m_sightRange * 1.5f) {
        m_state       = GrannyState::SEARCH;
        m_searchTimer = 8.0f;
    }
}

void Granny::updateSearch(float dt) {
    moveTowards(m_lastKnownPlayer, m_investigSpeed, dt);
    m_searchTimer -= dt;
    if (m_searchTimer <= 0) {
        m_state = GrannyState::RETURN_PATROL;
        LOGD("Granny giving up search");
    }
}

// ── Render — draw Granny as a simple humanoid ─────────────────────────────────
void Granny::render() {
    vec4 bodyColor  = {0.25f, 0.22f, 0.20f, 1.0f};
    vec4 headColor  = {0.72f, 0.58f, 0.48f, 1.0f};
    vec4 batColor   = {0.45f, 0.28f, 0.10f, 1.0f};

    float baseY = m_pos.y;
    const mat4 facing = mat4::translate(m_pos.x, baseY, m_pos.z) * mat4::rotateY(m_yaw);
    g_renderer.setMaterial("textures/characters");

    if (!g_renderer.drawModel("granny_body", facing, {1, 1, 1, 1})) {
        g_renderer.clearMaterial();
        g_renderer.drawBox({m_pos.x, baseY + 0.9f, m_pos.z}, {0.45f, 0.7f, 0.3f}, bodyColor);
        g_renderer.drawBox({m_pos.x, baseY + 1.55f, m_pos.z}, {0.3f, 0.3f, 0.3f}, headColor);
        g_renderer.setMaterial("textures/characters");
    }

    const mat4 leftLeg = facing * mat4::translate(-0.12f, 0.65f, 0.0f) *
                         mat4::scale(1.6f, 1.3f, 1.6f);
    const mat4 rightLeg = facing * mat4::translate(0.12f, 0.65f, 0.0f) *
                          mat4::scale(1.6f, 1.3f, 1.6f);
    if (!g_renderer.drawModel("granny_leg", leftLeg, {1, 1, 1, 1}))
        g_renderer.drawBox({m_pos.x-0.12f, baseY+0.35f, m_pos.z}, {0.18f, 0.7f, 0.18f}, bodyColor);
    if (!g_renderer.drawModel("granny_leg", rightLeg, {1, 1, 1, 1}))
        g_renderer.drawBox({m_pos.x+0.12f, baseY+0.35f, m_pos.z}, {0.18f, 0.7f, 0.18f}, bodyColor);

    float batSwing = m_batSwingTimer > 0 ? -0.5f : 0.0f;
    vec3 armR = {m_pos.x+0.32f, baseY + 0.9f + batSwing, m_pos.z};
    const mat4 armLeft = facing * mat4::translate(-0.32f, 1.25f, 0.0f) *
                         mat4::scale(1.5f, 1.5f, 1.5f);
    const mat4 armRight = facing * mat4::translate(0.32f, 1.25f + batSwing, 0.0f) *
                          mat4::scale(1.5f, 1.5f, 1.5f);
    if (!g_renderer.drawModel("granny_arm", armLeft, {1, 1, 1, 1}))
        g_renderer.drawBox({m_pos.x-0.32f, baseY+0.9f, m_pos.z}, {0.15f, 0.6f, 0.15f}, bodyColor);
    if (!g_renderer.drawModel("granny_arm", armRight, {1, 1, 1, 1}))
        g_renderer.drawBox(armR, {0.15f, 0.6f, 0.15f}, bodyColor);

    vec3 batPos = {m_pos.x+0.4f, baseY + 0.5f + batSwing, m_pos.z};
    g_renderer.clearMaterial();
    g_renderer.setMaterial("textures/wood_dark");
    const mat4 batTransform = facing * mat4::translate(0.4f, 0.55f + batSwing, 0.05f) *
                              mat4::rotateY(1.5707963f) *
                              mat4::scale(1.0f, 1.0f, 1.0f);
    if (!g_renderer.drawModel("bat", batTransform, {1, 1, 1, 1}))
        g_renderer.drawBox(batPos, {0.08f, 0.75f, 0.08f}, batColor);
    g_renderer.clearMaterial();
}

std::string Granny::getStateStr() const {
    switch(m_state) {
    case GrannyState::PATROL:       return "PATROL";
    case GrannyState::INVESTIGATE:  return "INVESTIGATE";
    case GrannyState::ALERT:        return "ALERT";
    case GrannyState::CHASE:        return "CHASE";
    case GrannyState::SEARCH:       return "SEARCH";
    case GrannyState::RETURN_PATROL:return "RETURN";
    case GrannyState::STUNNED:      return "STUNNED";
    }
    return "UNKNOWN";
}

} // namespace TheWarden
