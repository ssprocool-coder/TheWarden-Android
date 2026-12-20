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
    bool   alongX    = true;   // door sits in a wall that runs along X (wall at constant z)
    bool   opening   = false;  // permanent doorway: no leaf, never blocks
    int    cellIndex = -1;     // >=0: cell door, opened when that student is rescued
    float  openAngle = 0.0f;
    float  targetAngle = 0.0f;
    std::string label;

    void update(float dt);
    void tryOpen(bool hasKey);
};

// A decoration. meshType "box" = coloured box centred on pos (scale = size).  Any other
// value names a model in assets/models (e.g. "desk_set"): drawn at scale 1 with its
// origin on the floor at pos, rotated by yaw, textured with `tex` (assets/textures/*).
// If the model/texture is missing, a box of `scale` (bounding size) is drawn instead.
struct Prop {
    std::string meshType;
    vec3  pos;
    vec3  scale = {1,1,1};
    vec4  color = {0.5f,0.5f,0.5f,1.0f};
    bool  castsShadow = true;
    float yaw = 0.0f;
    std::string tex;
    float uvScale = 1.0f;     // not used by models (they carry UVs); kept for boxes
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
    // surface textures (assets/textures/<name>); empty / missing = flat room colours
    std::string texWall, texFloor, texCeil;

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

struct Wall { AABB box; vec4 color; };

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
    bool    isSolid(const vec3& pos) const;                         // inside a wall / closed door
    vec3    resolveCollision(const vec3& oldPos, const vec3& newPos, float radius) const;
    float   groundY(const vec3& pos) const;                         // floor height (stairs ramp down)
    bool    segmentClear(const vec3& a, const vec3& b) const;       // line of sight (walls + closed doors)
    bool    findPath(const vec3& from, const vec3& to, std::vector<vec3>& out) const;  // via doorways
    void    openDoorsNear(const vec3& p, float radius);             // NPC opens unlocked doors
    int     roomIndexAt(const vec3& p) const;

    // Fill rooms with furniture/props (models). `reserved` = points that must stay clear
    // (pickups, stations, lockers, students). Purely decorative: no collision.
    void    populateProps(const std::vector<vec3>& reserved);

    // Granny safe-zone boundary
    float   getUndergroundBoundaryZ() const { return m_undergroundBoundaryZ; }

    std::vector<std::unique_ptr<Room>> rooms;
    std::vector<Door>                  doors;
    std::vector<Prop>                  globalProps;
    std::vector<Wall>                  walls;
    std::vector<AABB>                  colliders;   // furniture footprints (solid below their top)

private:
    void buildDoors();
    void buildWalls();
    void buildGraph();
    bool blockedAt(float x, float z, float y, float r) const;
    AABB doorBox(const Door& d) const;
    std::vector<std::pair<int,int>> m_wallRange;   // per room: [first,last) into walls
    std::vector<std::pair<int,int>> m_doorRooms;   // per door: rooms on either side (-1 = none)

    void buildMainSchool();
    void buildUndergroundBase();
    void assignMaterials();
    void addFurniture(Room& room, const std::vector<vec3>& reserved);
    void drawProp(class Renderer& rend, const Prop& p) const;

    float m_undergroundBoundaryZ = -50.0f;
};

} // namespace TheWarden
