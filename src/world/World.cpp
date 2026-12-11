#include "World.h"
#include "Renderer.h"
#include "Logger.h"
#include "GameState.h"
#include <cmath>

namespace TheWarden {


// ── Door ─────────────────────────────────────────────────────────────────────
void Door::update(float dt) {
    if (open) targetAngle = 90.0f;
    openAngle = lerp(openAngle, targetAngle, dt * 6.0f);
}

void Door::tryOpen(bool hasKey) {
    if (locked && !hasKey) return;
    locked = false;
    open   = true;
}

// ── Room ─────────────────────────────────────────────────────────────────────
void Room::update(float dt) {
    for (auto& light : lights) {
        if (light.flicker) {
            light.flickerTimer += dt * light.flickerSpeed;
            light.brightness = 0.6f + 0.4f * std::abs(std::sin(light.flickerTimer));
        }
    }
}

// ── World ─────────────────────────────────────────────────────────────────────
World::World()  = default;
World::~World() = default;

void World::build() {
    buildMainSchool();
    buildUndergroundBase();
    LOGI("World built: %zu rooms, %zu doors", rooms.size(), doors.size());
}

void World::buildMainSchool() {
    // Helper lambda
    auto makeRoom = [&](RoomType type, const char* name,
                        float x0,float z0, float x1,float z1,
                        const vec4& wall, const vec4& floor) {
        auto r = std::make_unique<Room>();
        r->type       = type;
        r->name       = name;
        r->bounds     = { {x0, 0, z0}, {x1, 4, z1} };
        r->wallColor  = wall;
        r->floorColor = floor;
        r->ceilColor  = {0.06f,0.06f,0.06f,1.0f};
        rooms.push_back(std::move(r));
        return rooms.back().get();
    };

    vec4 wGrey  = {0.15f,0.13f,0.11f,1.0f};
    vec4 fCon   = {0.10f,0.09f,0.08f,1.0f};
    vec4 wBrown = {0.18f,0.13f,0.09f,1.0f};

    // -- Entrance & Main Hall
    auto* entrance = makeRoom(RoomType::ENTRANCE,  "Entrance",   -5,  0, 10, 12, wGrey,  fCon);
    auto* hall     = makeRoom(RoomType::MAIN_HALL, "Main Hall",  -5, 12, 30, 35, wGrey,  fCon);

    // Lights in main hall (flicker)
    hall->lights.push_back({ {5,3.5f,20},  {1.0f,0.85f,0.6f}, 10.0f, true,  0.0f, 3.5f });
    hall->lights.push_back({ {20,3.5f,20}, {1.0f,0.85f,0.6f}, 10.0f, true,  1.2f, 4.0f });
    entrance->lights.push_back({ {2,3.5f,6},  {0.8f,0.7f,0.5f},  8.0f, false, 0.0f, 3.0f });

    // -- Classrooms (4)
    makeRoom(RoomType::CLASSROOM, "Classroom A",   30, 12, 50, 28, wBrown, {0.12f,0.10f,0.07f,1});
    makeRoom(RoomType::CLASSROOM, "Classroom B",   30, 28, 50, 44, wBrown, {0.12f,0.10f,0.07f,1});
    makeRoom(RoomType::CLASSROOM, "Classroom C",  -20, 12, -5, 28, wBrown, {0.12f,0.10f,0.07f,1});
    makeRoom(RoomType::CLASSROOM, "Classroom D",  -20, 28, -5, 44, wBrown, {0.12f,0.10f,0.07f,1});

    // -- Corridors
    makeRoom(RoomType::CORRIDOR, "North Corridor",  -5, 35, 30, 44, wGrey, fCon);
    makeRoom(RoomType::CORRIDOR, "South Corridor",  -5, -6,  30, 0, wGrey, fCon);

    // -- Offices
    makeRoom(RoomType::OFFICE, "Warden's Office",   30, 44, 50, 56, {0.20f,0.16f,0.12f,1}, fCon);
    makeRoom(RoomType::OFFICE, "Storage Office",   -20, 44, -5, 56, wGrey, fCon);

    // -- Storage / Bathrooms
    makeRoom(RoomType::STORAGE,  "Storage Room",   30, 56, 50, 64, wGrey, fCon);
    makeRoom(RoomType::BATHROOM, "Bathroom A",     -20, 0, -5, 12, {0.15f,0.17f,0.18f,1}, fCon);
    makeRoom(RoomType::STAIRCASE,"Staircase",       -5, 56,  5, 70, wGrey, fCon);

    // -- Garage / Outdoor
    makeRoom(RoomType::GARAGE,  "Garage",            5,-20, 25,  0, {0.12f,0.12f,0.12f,1}, fCon);
    makeRoom(RoomType::OUTDOOR, "School Grounds",  -30,-30, 60, -6, {0,0,0,1}, {0.08f,0.12f,0.05f,1});

    // -- Puzzle rooms (scattered around underground access)
    makeRoom(RoomType::PUZZLE_ROOM, "Generator Room", 5, 56, 25, 70, wGrey, fCon);
    makeRoom(RoomType::PUZZLE_ROOM, "Security Room", 20, 12, 30, 22, wGrey, fCon);
    makeRoom(RoomType::COMM_ROOM,   "Comm Room",     20, 22, 30, 35, wGrey, fCon);
    makeRoom(RoomType::GATE_AREA,   "Main Gate",    -10,-35, 20,-25, wGrey, fCon);

    // -- Add some doors
    Door d;
    d.pos = {2.5f, 0, 0};  d.label = "Entrance Door"; d.locked = false;
    doors.push_back(d);

    d.pos = {2.5f, 0, 12}; d.label = "Hall Door A";  d.locked = false;
    doors.push_back(d);

    d.pos = {30, 0, 20};   d.label = "Classroom A Door"; d.locked = false;
    doors.push_back(d);

    d.pos = {30, 0, 50};   d.label = "Warden Office";
    d.locked = true; d.keyItemId = (int)ItemID::ITEM_KEY_OFFICE;
    doors.push_back(d);

    d.pos = {0, 0, 57};    d.label = "Underground Access";
    d.locked = true; d.keyItemId = (int)ItemID::ITEM_KEY_CELL_BLOCK;
    doors.push_back(d);

    d.pos = {-10, 0,-25};  d.label = "Main Gate";
    d.locked = true; d.keyItemId = (int)ItemID::ITEM_KEY_MAIN_GATE;
    doors.push_back(d);
}

void World::buildUndergroundBase() {
    m_undergroundBoundaryZ = 70.0f; // anything z>70 = underground

    auto makeRoom = [&](RoomType type, const char* name,
                        float x0,float z0, float x1,float z1) {
        auto r = std::make_unique<Room>();
        r->type       = type;
        r->name       = name;
        r->bounds     = { {x0, -5, z0}, {x1, -1, z1} };
        r->wallColor  = {0.10f,0.10f,0.12f,1.0f};
        r->floorColor = {0.07f,0.07f,0.08f,1.0f};
        r->ceilColor  = {0.05f,0.05f,0.06f,1.0f};
        r->isUnderground = true;
        // Dim red emergency light
        r->lights.push_back({ {(x0+x1)*.5f,-2,(z0+z1)*.5f}, {0.8f,0.1f,0.1f}, 6.0f, false });
        rooms.push_back(std::move(r));
        return rooms.back().get();
    };

    makeRoom(RoomType::UNDERGROUND_BASE, "Underground Corridor",  -5, 70, 15, 100);
    makeRoom(RoomType::UNDERGROUND_BASE, "Cell Block A",          -5,100, 15, 120);
    makeRoom(RoomType::UNDERGROUND_BASE, "Cell Block B",          15, 70, 35, 100);

    // 10 cells
    for (int i = 0; i < 5; ++i) {
        std::string name = "Cell " + std::to_string(i+1);
        makeRoom(RoomType::CELL, name.c_str(), -5+i*4, 100, -1+i*4, 110);
    }
    for (int i = 0; i < 5; ++i) {
        std::string name = "Cell " + std::to_string(i+6);
        makeRoom(RoomType::CELL, name.c_str(), 15+i*4, 70, 19+i*4, 80);
    }

    makeRoom(RoomType::PUZZLE_ROOM, "Underground Puzzle Room", 15,100, 35,120);
}

// ── Update ────────────────────────────────────────────────────────────────────
void World::update(float dt) {
    for (auto& r : rooms) r->update(dt);
    for (auto& d : doors) d.update(dt);
}

// ── Render ────────────────────────────────────────────────────────────────────
void World::render(Renderer& rend) {
    for (auto& r : rooms) {
        auto& b = r->bounds;
        float cx = (b.min.x+b.max.x)*.5f;
        float cz = (b.min.z+b.max.z)*.5f;
        float w  = b.max.x - b.min.x;
        float d  = b.max.z - b.min.z;
        float h  = b.max.y - b.min.y;
        float cy = (b.min.y+b.max.y)*.5f;

        // Floor
        rend.drawPlane({cx, b.min.y, cz}, {w, d}, r->floorColor);
        // Ceiling
        rend.drawPlane({cx, b.max.y, cz}, {w, d}, r->ceilColor);

        float wt = 0.25f; // wall thickness
        // North wall
        rend.drawBox({cx, cy, b.max.z+wt*.5f}, {w+wt*2, h, wt}, r->wallColor);
        // South wall
        rend.drawBox({cx, cy, b.min.z-wt*.5f}, {w+wt*2, h, wt}, r->wallColor);
        // East wall
        rend.drawBox({b.max.x+wt*.5f, cy, cz}, {wt, h, d}, r->wallColor);
        // West wall
        rend.drawBox({b.min.x-wt*.5f, cy, cz}, {wt, h, d}, r->wallColor);

        // Props
        for (auto& p : r->props) {
            rend.drawBox(p.pos, p.scale, p.color);
        }
    }

    // Doors
    for (auto& d : doors) {
        vec4 dc = d.locked ? vec4{0.35f,0.22f,0.10f,1} : vec4{0.55f,0.38f,0.18f,1};
        rend.drawBox(d.pos + vec3{0,1.1f,0}, {1.0f, 2.2f, 0.12f}, dc);
    }
}

// ── Queries ───────────────────────────────────────────────────────────────────
Room* World::getRoomAt(const vec3& pos) {
    for (auto& r : rooms)
        if (r->bounds.contains(pos)) return r.get();
    return nullptr;
}

Door* World::getNearestDoor(const vec3& pos, float maxDist) {
    Door* best = nullptr;
    float bestD = maxDist * maxDist;
    for (auto& d : doors) {
        float dx = d.pos.x - pos.x, dz = d.pos.z - pos.z;
        float dist2 = dx*dx + dz*dz;
        if (dist2 < bestD) { bestD = dist2; best = &d; }
    }
    return best;
}

bool World::isUndergroundPos(const vec3& pos) const {
    return pos.z > m_undergroundBoundaryZ;
}

bool World::isSolid(const vec3& /*pos*/) const {
    return false; // simplified — walls handled by room layout
}

vec3 World::resolveCollision(const vec3& /*oldPos*/, const vec3& newPos, float /*radius*/) const {
    return newPos; // simplified
}

} // namespace TheWarden
