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

    bool isActive = true;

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

    float m_baseBoundaryZ  = -999.0f;

    // Bat swing animation timer
    float m_batSwingTimer  = 0.0f;
};

} // namespace TheWarden
