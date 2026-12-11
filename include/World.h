#pragma once
#include "Math.h"
#include "Mesh.h"
#include <vector>
#include <string>
#include <memory>

namespace TheWarden {

enum class RoomType {
    ENTRANCE, MAIN_HALL, CLASSROOM, CORRIDOR,
    OFFICE, STORAGE, BATHROOM, STAIRCASE,
    GARAGE, OUTDOOR, UNDERGROUND_BASE,
    CELL, PUZZLE_ROOM, COMM_ROOM, GATE_AREA
};

struct AABB {
    vec3 min, max;
    bool contains(const vec3& p) const {
        return p.x>=min.x && p.x<=max.x &&
               p.y>=min.y && p.y<=max.y &&
               p.z>=min.z && p.z<=max.z;
    }
    bool overlaps(const AABB& o) const {
        return min.x<=o.max.x && max.x>=o.min.x &&
               min.y<=o.max.y && max.y>=o.min.y &&
               min.z<=o.max.z && max.z>=o.min.z;
    }
};

struct Door {
    vec3   pos;
    float  yaw       = 0.0f;
    bool   open      = false;
    bool   locked    = false;
    int    keyItemId = -1;  // ItemID required to unlock
    float  openAngle = 0.0f;
    float  targetAngle = 0.0f;
    std::string label;

    void update(float dt);
    void tryOpen(bool hasKey);
};

struct Prop {
    std::string meshType; // "box", "sphere" etc
    vec3  pos;
    vec3  scale = {1,1,1};
    vec4  color = {0.5f,0.5f,0.5f,1.0f};
    bool  castsShadow = true;
};

struct Room {
    RoomType type;
    std::string name;
    AABB     bounds;
    vec4     wallColor  = {0.15f,0.12f,0.10f,1.0f};
    vec4     floorColor = {0.10f,0.10f,0.08f,1.0f};
    vec4     ceilColor  = {0.08f,0.08f,0.08f,1.0f};
    std::vector<Prop>  props;
    std::vector<Door*> doors;
    bool  isUnderground = false;

    struct Light {
        vec3  pos;
        vec3  color    = {1.0f,0.9f,0.7f};
        float range    = 8.0f;
        bool  flicker  = false;
        float flickerTimer = 0.0f;
        float flickerSpeed = 4.0f;
        float brightness   = 1.0f;
    };
    std::vector<Light> lights;

    void update(float dt);
};

class World {
public:
    World();
    ~World();

    void build();  // construct all rooms procedurally
    void update(float dt);
    void render(class Renderer& rend);

    Room*  getRoomAt(const vec3& pos);
    Door*  getNearestDoor(const vec3& pos, float maxDist = 2.0f);
    bool   isUndergroundPos(const vec3& pos) const;

    // Collision
    bool    isSolid(const vec3& pos) const;
    vec3    resolveCollision(const vec3& oldPos, const vec3& newPos, float radius) const;

    // Granny safe-zone boundary
    float   getUndergroundBoundaryZ() const { return m_undergroundBoundaryZ; }

    std::vector<std::unique_ptr<Room>> rooms;
    std::vector<Door>                  doors;
    std::vector<Prop>                  globalProps;

private:
    void buildMainSchool();
    void buildUndergroundBase();
    void addFurniture(Room& room);

    float m_undergroundBoundaryZ = -50.0f;
};

} // namespace TheWarden
