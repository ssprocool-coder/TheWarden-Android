#include "Granny.h"
#include "AudioManager.h"
#include "ResourceCache.h"
#include "Renderer.h"
#include "Renderer.h"
#include "Logger.h"
#include "Settings.h"
#include <cmath>
#include <algorithm>

namespace TheWarden {


Granny::Granny() {}

void Granny::init(const vec3& startPos, std::vector<PatrolNode> patrol) {
    m_pos       = startPos;
    m_patrolPath= std::move(patrol);
    m_state     = GrannyState::PATROL;
    m_patrolIndex = 0; m_waitTimer = 0; m_path.clear(); m_pathValid = false;
    LOGI("Granny initialised at %.1f,%.1f,%.1f", startPos.x,startPos.y,startPos.z);
}

// ── Helpers ───────────────────────────────────────────────────────────────────
bool Granny::withinBaseBoundary(const vec3& pos) const {
    return pos.z > m_baseBoundaryZ;   // the underground base (z beyond the boundary) is off limits
}

bool Granny::canSeePlayer(const vec3& playerPos) const {
    vec3 diff = playerPos - m_pos;
    float d   = diff.length();
    if (d > effectiveSight()) return false;

    // Field of view check
    if (lineOfSight && !lineOfSight(m_pos + vec3{0,1.5f,0}, playerPos + vec3{0,1.5f,0})) return false;
    vec3 dn   = diff.normalized();
    float dot = dn.dot(m_facing);
    float cosHalf = std::cos(toRad(m_sightFOV * 0.5f));
    return dot >= cosHalf;
}

void Granny::faceTowards(const vec3& p) {
    vec3 d = p - m_pos; d.y = 0;
    if (d.length() < 0.01f) return;
    m_facing = d.normalized();
    m_yaw = std::atan2(m_facing.x, m_facing.z);
}

void Granny::moveTowards(const vec3& target, float speed, float dt) {
    // Route through doorways when the target is in another room.
    vec3 goal = target;
    if (findPath) {
        if (!m_pathValid || (m_pathGoal - target).length() > 1.5f || m_path.empty()) {
            m_pathValid = findPath(m_pos, target, m_path);
            m_pathGoal  = target;
            if (!m_pathValid) m_path.clear();
        }
        while (!m_path.empty() && (m_path.front() - m_pos).length() < 0.45f) m_path.erase(m_path.begin());
        if (!m_path.empty()) goal = m_path.front();
    }

    vec3 diff = goal - m_pos;
    diff.y    = 0;
    float d   = diff.length();
    if (d < 0.1f) return;

    vec3 dir  = diff.normalized();
    vec3 nextPos = m_pos + dir * speed * dt;
    if (withinBaseBoundary(nextPos)) return;       // never enter the underground base
    if (resolveMove) nextPos = resolveMove(m_pos, nextPos);
    if ((nextPos - m_pos).length() < speed * dt * 0.25f) {       // blocked (furniture / corner)
        m_pathValid = false;
        m_stuckTimer += dt;
        if (m_stuckTimer > 1.2f) { m_stuckTimer = 0.0f; m_unstick = true; }
        return;
    }
    m_stuckTimer = 0.0f;

    m_pos    = nextPos;
    m_facing = dir;
    m_yaw    = std::atan2(dir.x, dir.z);
    if (onMoved) onMoved(m_pos);
}

void Granny::hearSound(const vec3& soundPos, float intensity) {
    if (!isActive) return;
    float dist = (soundPos - m_pos).length();
    float range = m_hearRange * intensity;
    // sound through walls is muffled
    if (lineOfSight && !lineOfSight(m_pos + vec3{0,1.5f,0}, soundPos + vec3{0,1.5f,0})) range *= 0.5f;
    if (dist > range) return;

    if (m_state == GrannyState::INVESTIGATE && intensity > 0.4f) {      // louder noise: re-target
        m_investigateTarget = soundPos;
        m_investigateTimer  = std::max(m_investigateTimer, 4.0f);
    } else if (m_state == GrannyState::PATROL || m_state == GrannyState::RETURN_PATROL) {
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

    // Audio cues on state changes (presentation only)
    struct StateWatch {
        Granny& g; GrannyState prev; float swing;
        ~StateWatch() {
            auto& au = AudioManager::get();
            float v = clamp(1.0f - g.m_distToPlayer / 22.0f, 0.0f, 1.0f);
            if (g.m_state == GrannyState::CHASE && prev != GrannyState::CHASE) au.playSound(SoundID::SFX_GRANNY_ALERT, 0.4f + 0.6f * v);
            else if (g.m_state == GrannyState::ALERT && prev != GrannyState::ALERT) au.playSound(SoundID::SFX_GRANNY_ALERT, 0.3f + 0.5f * v);
            if (g.m_batSwingTimer > swing + 0.2f) au.playSound(SoundID::SFX_GRANNY_BAT_SWING, 0.9f);
        }
    } watch{*this, m_state, m_batSwingTimer};

    // Bat swing timer
    if (m_batSwingTimer > 0) m_batSwingTimer -= dt;

    // Hiding: if she watched the player duck into a hiding place she goes straight there
    // and drags them out; otherwise hiding works.
    const bool startedHiding = playerHiding && !m_prevHiding;
    m_prevHiding = playerHiding;
    if (startedHiding && m_distToPlayer < 14.0f &&
        (m_state == GrannyState::CHASE || m_state == GrannyState::ALERT || m_awareness > 0.4f) &&
        (!lineOfSight || lineOfSight(m_pos + vec3{0,1.5f,0}, playerPos + vec3{0,1.5f,0}))) {
        m_hideBusted = true; m_bustTimer = 0.0f;
        m_lastKnownPlayer = playerPos;
        m_state = GrannyState::SEARCH; m_searchTimer = 14.0f;
        LOGI("Granny saw the player hide");
    }
    if (!playerHiding) m_hideBusted = false;

    // Catch check
    if (m_state == GrannyState::CHASE && m_distToPlayer < m_catchRange && !playerHiding) {
        m_batSwingTimer = 0.5f;
        if (onPlayerCaught) onPlayerCaught();
        m_state = GrannyState::STUNNED;      // recover from the swing before chasing again
        m_stunTimer = 2.5f; m_awareness = 0.0f;
        LOGI("Granny caught player!");
        return;
    }

    // Stun
    if (m_state == GrannyState::STUNNED) {
        m_stunTimer -= dt;
        if (m_stunTimer <= 0) m_state = GrannyState::PATROL;
        return;
    }

    // Hear player noise
    if (noiseLevel > 0.1f && m_state != GrannyState::CHASE && m_state != GrannyState::ALERT)
        hearSound(playerPos, noiseLevel);

    // Sight: a detection meter instead of instant spotting.  Closer = faster; crouching shrinks
    // the sight range, the flashlight enlarges it.
    const bool seen = playerVisible && !playerHiding && canSeePlayer(playerPos);
    if (seen) {
        float closeness = 1.0f - m_distToPlayer / effectiveSight();
        m_awareness += dt * (1.1f + 3.2f * closeness);
        m_lastKnownPlayer = playerPos;
        m_lostTimer = 0.0f;
    } else {
        m_awareness = std::max(0.0f, m_awareness - dt * 0.35f);
        if (m_state == GrannyState::CHASE) m_lostTimer += dt;
    }
    if (m_state != GrannyState::CHASE && m_state != GrannyState::ALERT) {
        if (m_awareness >= 1.0f) {
            m_state = GrannyState::ALERT; m_alertTimer = 0.7f;
            LOGI("Granny spotted player!");
        } else if (m_awareness > 0.35f && (m_state == GrannyState::PATROL || m_state == GrannyState::RETURN_PATROL)) {
            m_state = GrannyState::INVESTIGATE;                 // "did I see something?"
            m_investigateTarget = m_lastKnownPlayer; m_investigateTimer = 4.0f;
        }
    }
    if (m_state == GrannyState::ALERT) {                        // a short roar before the chase
        faceTowards(m_lastKnownPlayer);
        m_alertTimer -= dt;
        if (m_alertTimer <= 0) { m_state = GrannyState::CHASE; m_lostTimer = 0.0f; }
        return;
    }
    if (m_state == GrannyState::CHASE && m_lostTimer > 1.5f) {  // lost sight: go to where they were last seen
        m_state = GrannyState::SEARCH; m_searchTimer = 9.0f; m_awareness = 0.5f;
    }

    switch (m_state) {
    case GrannyState::PATROL:      updatePatrol    (dt);            break;
    case GrannyState::INVESTIGATE: updateInvestigate(dt);           break;
    case GrannyState::CHASE:       updateChase(dt, playerPos);      break;
    case GrannyState::ALERT:       break;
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
    if (m_unstick) { m_unstick = false; d = 0.0f; m_waitTimer = 0.0f; }   // node blocked: skip it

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
    if (m_unstick) { m_unstick = false; d = 0.0f; m_investigateTimer = 0.0f; }
    if (d < 1.0f) {
        m_investigateTimer -= dt;
        m_scanT += dt;                                       // look left and right
        const float base = m_yaw + std::sin(m_scanT * 1.6f) * 0.03f;
        m_yaw = base; m_facing = {std::sin(m_yaw), 0, std::cos(m_yaw)};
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
    // She follows what she can SEE; after losing sight she heads for the last known position.
    if (m_lostTimer <= 0.0f) m_lastKnownPlayer = playerPos;
    moveTowards(m_lastKnownPlayer, m_chaseSpeed, dt);

    if (m_distToPlayer > m_sightRange * 1.5f) {
        m_state       = GrannyState::SEARCH;
        m_searchTimer = 8.0f;
    }
}

void Granny::updateSearch(float dt) {
    if (m_unstick) { m_unstick = false; m_searchTimer = std::min(m_searchTimer, 2.0f); }
    moveTowards(m_lastKnownPlayer, m_hideBusted ? m_chaseSpeed * 0.7f : m_investigSpeed, dt);
    if (m_hideBusted && (m_lastKnownPlayer - m_pos).length() < 1.8f) {     // reached the hiding place
        faceTowards(m_lastKnownPlayer);
        m_bustTimer += dt;
        if (m_bustTimer > 1.3f) {                                         // opens it and hits the player
            m_hideBusted = false; m_batSwingTimer = 0.5f;
            if (onPlayerCaught) onPlayerCaught();
            m_state = GrannyState::STUNNED; m_stunTimer = 2.5f;
            return;
        }
    }
    m_searchTimer -= dt;
    if (m_searchTimer <= 0) {
        m_state = GrannyState::RETURN_PATROL;
        LOGD("Granny giving up search");
    }
}

// ── Render ────────────────────────────────────────────────────────────────────
// Models from assets/models (granny_body/arm/leg/bat + textures/characters).  If any model is
// missing the original box figure is drawn instead.
void Granny::render() {
    if (!g_renderer.sphereVisible(m_pos + vec3{0, 1.0f, 0}, 1.4f)) return;       // off-screen
    if (Settings::get().blobShadows()) g_renderer.drawBlobShadow(m_pos, 0.5f, 0.42f);
    auto& rc = ResourceCache::get();
    const Mesh* body = rc.mesh("granny_body"); const Mesh* arm = rc.mesh("granny_arm");
    const Mesh* leg  = rc.mesh("granny_leg");  const Mesh* bat = rc.mesh("bat");
    if (!body || !arm || !leg || !bat) { renderProcedural(); return; }

    // walk cycle from actual movement
    float moved = m_haveRenderPos ? (m_pos - m_lastRenderPos).length() : 0.0f;
    m_lastRenderPos = m_pos; m_haveRenderPos = true;
    if (moved > 3.0f) moved = 0.0f;                          // teleport (respawn)
    const bool walking = moved > 0.002f;
    if (walking) {
        m_walkPhase += moved * 4.2f;
        m_stepAccum += moved;
        if (m_stepAccum > 0.95f) {
            m_stepAccum = 0.0f;
            float v = clamp(1.0f - m_distToPlayer / 20.0f, 0.0f, 1.0f);
            if (v > 0.05f) AudioManager::get().playSound(SoundID::SFX_GRANNY_WALK, v);
        }
    }
    m_swing += ((walking ? std::sin(m_walkPhase) * 0.6f : 0.0f) - m_swing) * 0.3f;

    const Texture* tex = rc.texture("textures/characters");
    g_renderer.setMaterial(tex, Renderer::MapMode::MESH, 1.0f, 1.4f);
    const vec4 white = {1, 1, 1, 1};
    mat4 R = mat4::translate(m_pos.x, m_pos.y, m_pos.z) * mat4::rotateY(m_yaw);
    float bob = walking ? std::fabs(std::sin(m_walkPhase)) * 0.03f : 0.0f;
    mat4 B = R * mat4::translate(0, bob, 0);
    g_renderer.drawMesh(*body, B, white);
    g_renderer.drawMesh(*leg, B * mat4::translate(-0.1f, 0.62f, 0) * mat4::rotateX(m_swing), white);
    g_renderer.drawMesh(*leg, B * mat4::translate( 0.1f, 0.62f, 0) * mat4::rotateX(-m_swing), white);
    g_renderer.drawMesh(*arm, B * mat4::translate(-0.2f, 1.2f, 0.06f) * mat4::rotateX(-m_swing), white);
    // right arm holds the bat: raised while hunting, big swing on the hit
    float raise = (m_state == GrannyState::CHASE || m_state == GrannyState::ALERT) ? -1.1f : -0.25f;
    if (m_batSwingTimer > 0) raise = -2.6f + (0.5f - m_batSwingTimer) * 4.0f;
    mat4 A = B * mat4::translate(0.2f, 1.2f, 0.06f) * mat4::rotateX(raise + m_swing * 0.3f);
    g_renderer.drawMesh(*arm, A, white);
    g_renderer.drawMesh(*bat, A * mat4::translate(0, -0.52f, 0.02f) * mat4::rotateX(PI * 0.5f + 0.2f), white);
    g_renderer.clearMaterial();

    // faintly glowing eyes while hunting (readable in the dark)
    if (m_state == GrannyState::CHASE || m_state == GrannyState::ALERT) {
        float s = std::sin(m_yaw), c = std::cos(m_yaw);
        for (float ex : {-0.045f, 0.045f}) {
            vec3 p = {m_pos.x + ex * c + 0.25f * s, m_pos.y + 1.52f + bob, m_pos.z - ex * s + 0.25f * c};
            g_renderer.setEmissive(3.0f);
            g_renderer.drawSphere(p, 0.014f, {1.0f, 0.1f, 0.05f, 1.0f});
            g_renderer.clearMaterial();
        }
    }
}

void Granny::renderProcedural() {
    vec4 bodyColor  = {0.25f, 0.22f, 0.20f, 1.0f};
    vec4 headColor  = {0.72f, 0.58f, 0.48f, 1.0f};
    vec4 batColor   = {0.45f, 0.28f, 0.10f, 1.0f};
    float baseY = m_pos.y;
    g_renderer.drawBox({m_pos.x, baseY + 0.9f, m_pos.z}, {0.45f, 0.7f, 0.3f}, bodyColor);
    g_renderer.drawBox({m_pos.x, baseY + 1.55f, m_pos.z}, {0.3f, 0.3f, 0.3f}, headColor);
    g_renderer.drawBox({m_pos.x-0.12f, baseY+0.35f, m_pos.z}, {0.18f, 0.7f, 0.18f}, bodyColor);
    g_renderer.drawBox({m_pos.x+0.12f, baseY+0.35f, m_pos.z}, {0.18f, 0.7f, 0.18f}, bodyColor);
    g_renderer.drawBox({m_pos.x-0.32f, baseY+0.9f, m_pos.z}, {0.15f, 0.6f, 0.15f}, bodyColor);
    float batSwing = m_batSwingTimer > 0 ? -0.5f : 0.0f;
    g_renderer.drawBox({m_pos.x+0.32f, baseY + 0.9f + batSwing, m_pos.z}, {0.15f, 0.6f, 0.15f}, bodyColor);
    g_renderer.drawBox({m_pos.x+0.4f, baseY + 0.5f + batSwing, m_pos.z}, {0.08f, 0.75f, 0.08f}, batColor);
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
