#pragma once
#include "Math.h"
#include <vector>
#include <string>
#include <functional>

namespace TheWarden {

enum class GrannyState {
    PATROL,
    INVESTIGATE,
    ALERT,
    CHASE,
    SEARCH,
    RETURN_PATROL,
    STUNNED
};

struct PatrolNode {
    vec3  pos;
    float waitTime = 1.0f;
};

class Granny {
public:
    Granny();

    void init(const vec3& startPos, std::vector<PatrolNode> patrolPath);
    void update(float dt, const vec3& playerPos, bool playerVisible,
                float noiseLevel, bool playerHiding);

    void render();  // draws Granny geometry

    vec3        getPosition() const { return m_pos; }
    GrannyState getState()    const { return m_state; }
    bool        isChasingPlayer() const { return m_state == GrannyState::CHASE; }
    float       getDistToPlayer() const { return m_distToPlayer; }

    // Called when player makes a sound
    void hearSound(const vec3& soundPos, float intensity);

    // The underground base boundary — Granny never crosses this Z
    void setBaseBoundaryZ(float z) { m_baseBoundaryZ = z; }

    // Callback: player was caught
    std::function<void()> onPlayerCaught;

    // World hooks (set by the engine; all optional)
    std::function<vec3(const vec3&, const vec3&)>        resolveMove;   // wall collision
    std::function<bool(const vec3&, const vec3&)>        lineOfSight;   // true = clear
    std::function<bool(const vec3&, const vec3&, std::vector<vec3>&)> findPath;  // via doorways
    std::function<void(const vec3&)>                     onMoved;       // e.g. open doors

    bool isActive = true;

    // Stealth inputs (set each frame by the engine) and read-outs for the HUD
    void  setPlayerStealth(bool crouched, bool flashlightOn) { m_pCrouch = crouched; m_pLight = flashlightOn; }
    float getAwareness() const { return m_awareness; }       // 0..1 detection meter
    void  forceReleaseHide() { m_hideBusted = false; }

    // Debug
    std::string getStateStr() const;

private:
    void updatePatrol      (float dt);
    void updateInvestigate (float dt);
    void updateChase       (float dt, const vec3& playerPos);
    void updateSearch      (float dt);
    void moveTowards(const vec3& target, float speed, float dt);
    bool canSeePlayer(const vec3& playerPos) const;
    bool withinBaseBoundary(const vec3& pos) const;

    vec3        m_pos;
    vec3        m_facing  = {0,0,1};
    float       m_yaw     = 0.0f;
    GrannyState m_state   = GrannyState::PATROL;

    std::vector<PatrolNode> m_patrolPath;
    int   m_patrolIndex  = 0;
    float m_waitTimer    = 0.0f;

    vec3  m_investigateTarget;
    float m_investigateTimer = 0.0f;

    vec3  m_lastKnownPlayer;
    float m_searchTimer = 0.0f;
    float m_stunTimer   = 0.0f;

    float m_distToPlayer   = 999.0f;
    float m_catchRange     = 1.2f;
    float m_hearRange      = 12.0f;
    float m_sightRange     = 10.0f;
    float m_sightFOV       = 80.0f;  // degrees

    float m_patrolSpeed    = 1.8f;
    float m_chaseSpeed     = 4.5f;
    float m_investigSpeed  = 2.5f;

    float m_baseBoundaryZ  = 1.0e9f;

    // perception / investigation state
    bool  m_pCrouch = false, m_pLight = false;
    float m_awareness = 0.0f, m_alertTimer = 0.0f, m_lostTimer = 0.0f;
    bool  m_prevHiding = false, m_hideBusted = false;
    float m_bustTimer = 0.0f, m_scanT = 0.0f, m_stuckTimer = 0.0f;
    bool  m_unstick = false;
    float effectiveSight() const { return m_sightRange * (m_pCrouch ? 0.6f : 1.0f) * (m_pLight ? 1.25f : 1.0f); }
    void  faceTowards(const vec3& p);

    std::vector<vec3> m_path;
    vec3  m_pathGoal;
    bool  m_pathValid = false;

    // Bat swing animation timer
    float m_batSwingTimer  = 0.0f;

    // Presentation (render/audio only; no gameplay effect)
    void renderProcedural();
    vec3  m_lastRenderPos;
    bool  m_haveRenderPos = false;
    float m_walkPhase   = 0.0f;
    float m_stepAccum   = 0.0f;
    float m_swing       = 0.0f;
};

} // namespace TheWarden
