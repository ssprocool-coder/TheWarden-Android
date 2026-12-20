#include "World.h"
#include "GameState.h"   // ItemID (door key ids)
#include "Renderer.h"
#include "ResourceCache.h"
#include "Logger.h"
#include <cmath>
#include <algorithm>
#include "Settings.h"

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
    // build() may run more than once per process (Activity re-created after
    // being destroyed while the process stayed alive) -- never accumulate.
    rooms.clear();
    doors.clear();
    globalProps.clear();
    buildMainSchool();
    buildUndergroundBase();
    buildDoors();
    buildWalls();
    buildGraph();
    assignMaterials();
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
    makeRoom(RoomType::GARAGE,  "Garage",           30, -6, 45,  0, {0.12f,0.12f,0.12f,1}, fCon);
    // Back Corridor links North Corridor, Storage Office, Warden's Office, Staircase and
    // Generator Room (the original layout had no passage to the back of the school).
    makeRoom(RoomType::CORRIDOR, "Back Corridor",   -5, 44, 30, 56, wGrey, fCon);
    makeRoom(RoomType::OUTDOOR, "School Grounds",  -30,-30, 60, -6, {0,0,0,1}, {0.08f,0.12f,0.05f,1});

    // -- Puzzle rooms (scattered around underground access)
    makeRoom(RoomType::PUZZLE_ROOM, "Generator Room", 5, 56, 25, 70, wGrey, fCon);
    makeRoom(RoomType::PUZZLE_ROOM, "Security Room", 20, 12, 30, 22, wGrey, fCon);
    makeRoom(RoomType::COMM_ROOM,   "Comm Room",     20, 22, 30, 35, wGrey, fCon);
    makeRoom(RoomType::GATE_AREA,   "Main Gate",    -10,-36, 20,-30, wGrey, fCon);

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

// ── Doors ─────────────────────────────────────────────────────────────────────
// Every door sits exactly on a room boundary line; buildWalls() cuts a gap in
// the walls there.  The original code had 6 doors and sealed rooms.
void World::buildDoors() {
    auto add = [&](const char* label, float x, float y, float z, bool alongX,
                   bool locked = false, int key = -1, bool opening = false, int cell = -1) {
        Door d; d.pos = {x, y, z}; d.label = label; d.alongX = alongX;
        d.locked = locked; d.keyItemId = key; d.opening = opening; d.cellIndex = cell;
        doors.push_back(d);
    };
    const int K_CELL = (int)ItemID::ITEM_KEY_CELL_BLOCK, K_STOR = (int)ItemID::ITEM_KEY_STORAGE,
              K_GAR  = (int)ItemID::ITEM_KEY_GARAGE,     K_OFF  = (int)ItemID::ITEM_KEY_OFFICE,
              K_COMM = (int)ItemID::ITEM_KEY_COMM,       K_GATE = (int)ItemID::ITEM_KEY_MAIN_GATE;
    // original six doors
    add("Entrance Door",     2.5f, 0,  0, true);
    add("Hall Door A",       2.5f, 0, 12, true);
    add("Classroom A Door",  30,   0, 20, false);
    add("Warden Office",     30,   0, 50, false, true, K_OFF);
    add("Underground Access", 0,   0, 56, true,  true, K_CELL);
    add("Main Gate",          5,   0,-30, true,  true, K_GATE);
    // added so that every room is reachable
    add("Yard Door",         12, 0, -6, true);
    add("Garage Door",       30, 0, -3, false, true, K_GAR);
    add("Hall North Door",   12, 0, 35, true);
    add("Security Room Door",20, 0, 17, false);
    add("Comm Room Door",    20, 0, 28, false, true, K_COMM);
    add("Comm Room East",    30, 0, 31, false);
    add("Classroom Link",    40, 0, 28, true);
    add("Hall West Door",    -5, 0, 20, false);
    add("Classroom Link W", -12, 0, 28, true);
    add("Bathroom Door",    -12, 0, 12, true);
    add("Bathroom East",     -5, 0,  6, false);
    add("Classroom D Door",  -5, 0, 40, false);
    add("Back Corridor Door",12, 0, 44, true);
    add("Storage Office Door",-5,0, 50, false);
    add("Storage Office N", -12, 0, 44, true);
    add("Warden Office S",   40, 0, 44, true);
    add("Storage Room Door", 40, 0, 56, true,  true, K_STOR);
    add("Generator Room Door",15,0, 56, true);
    // underground (permanent doorways + cell doors)
    add("Stairs",            0, -5,  70, true,  false, -1, true);
    add("Block B Passage",  15, -5,  90, false, false, -1, true);
    add("Puzzle Room Passage",25,-5, 100, true, false, -1, true);
    add("Block A Passage",  15, -5, 115, false, false, -1, true);
    // cells: student index = cell number - 2 (cell 1 is the player's, unlocked)
    for (int i = 0; i < 5; ++i) {
        std::string l = "Cell " + std::to_string(i + 1);
        Door d; d.pos = {-3.0f + 4*i, -5, 110}; d.label = l; d.alongX = true;
        if (i == 0) d.open = true; else { d.locked = true; d.cellIndex = i - 1; }
        doors.push_back(d);
    }
    for (int i = 0; i < 5; ++i) {
        std::string l = "Cell " + std::to_string(i + 6);
        Door d; d.pos = {17.0f + 4*i, -5, 80}; d.label = l; d.alongX = true;
        d.locked = true; d.cellIndex = 4 + i;
        doors.push_back(d);
    }
}

// ── Walls (with doorway gaps) ─────────────────────────────────────────────────
void World::buildWalls() {
    walls.clear(); m_wallRange.clear();
    const float wt = 0.25f, gw = 1.4f;
    for (auto& rp : rooms) {
        Room& r = *rp;
        int first = (int)walls.size();
        const AABB& b = r.bounds;
        struct Edge { bool alongX; float line, a, b; float outSign; };
        Edge edges[4] = {
            { true,  b.min.z, b.min.x, b.max.x, -1 },   // south
            { true,  b.max.z, b.min.x, b.max.x, +1 },   // north
            { false, b.min.x, b.min.z, b.max.z, -1 },   // west
            { false, b.max.x, b.min.z, b.max.z, +1 },   // east
        };
        for (const Edge& e : edges) {
            // gaps from doors on this line
            std::vector<std::pair<float,float>> gaps;
            for (const Door& d : doors) {
                if (d.alongX != e.alongX) continue;
                float line = e.alongX ? d.pos.z : d.pos.x;
                float along = e.alongX ? d.pos.x : d.pos.z;
                float yy = d.pos.y;
                if (std::fabs(line - e.line) > 0.05f) continue;
                const float yLo = (r.type == RoomType::STAIRCASE) ? b.min.y - 5.0f : b.min.y;   // the stairwell reaches the lower floor
                if (yy < yLo - 0.5f || yy > b.max.y + 0.5f) continue;
                if (along < e.a - 0.01f || along > e.b + 0.01f) continue;
                gaps.push_back({along - gw*0.5f, along + gw*0.5f});
            }
            std::sort(gaps.begin(), gaps.end());
            float lo = e.a - wt, hi = e.b + wt;       // cover corners
            float cur = lo;
            auto seg = [&](float s0, float s1) {
                if (s1 - s0 < 0.01f) return;
                Wall w; w.color = r.wallColor;
                float c0 = e.line + (e.outSign < 0 ? -wt : 0), c1 = e.line + (e.outSign < 0 ? 0 : wt);
                const float y0 = (r.type == RoomType::STAIRCASE) ? b.min.y - 5.0f : b.min.y;   // stairwell walls reach the lower floor
                if (e.alongX) { w.box.min = {s0, y0, c0}; w.box.max = {s1, b.max.y, c1}; }
                else          { w.box.min = {c0, y0, s0}; w.box.max = {c1, b.max.y, s1}; }
                walls.push_back(w);
            };
            for (auto& g : gaps) { seg(cur, g.first); cur = std::max(cur, g.second); }
            seg(cur, hi);
        }
        m_wallRange.push_back({first, (int)walls.size()});
    }
    LOGI("World: %zu wall segments, %zu doors", walls.size(), doors.size());
}

int World::roomIndexAt(const vec3& p) const {
    int best = -1; float bestA = 1e30f;
    for (size_t i = 0; i < rooms.size(); ++i) {
        const AABB& b = rooms[i]->bounds;
        if (p.x < b.min.x || p.x > b.max.x || p.z < b.min.z || p.z > b.max.z) continue;
        if (p.y < b.min.y - 0.6f || p.y > b.max.y + 0.6f) continue;
        float a = (b.max.x-b.min.x) * (b.max.z-b.min.z);
        if (a < bestA) { bestA = a; best = (int)i; }
    }
    return best;
}

void World::buildGraph() {
    m_doorRooms.clear();
    for (const Door& d : doors) {
        vec3 n = d.alongX ? vec3{0,0,1} : vec3{1,0,0};
        vec3 pa = d.pos + n * 0.9f + vec3{0,0.5f,0}, pb = d.pos - n * 0.9f + vec3{0,0.5f,0};
        m_doorRooms.push_back({roomIndexAt(pa), roomIndexAt(pb)});
    }
}

// ── Update ────────────────────────────────────────────────────────────────────
void World::update(float dt) {
    for (auto& r : rooms) r->update(dt);
    for (auto& d : doors) d.update(dt);
}

// ── Materials ─────────────────────────────────────────────────────────────────
void World::assignMaterials() {
    for (auto& rp : rooms) {
        Room& r = *rp;
        switch (r.type) {
        case RoomType::ENTRANCE: case RoomType::MAIN_HALL: case RoomType::CORRIDOR:
            r.texWall = "textures/plaster"; r.texFloor = "textures/tile_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::CLASSROOM: case RoomType::OFFICE:
            r.texWall = "textures/plaster_dark"; r.texFloor = "textures/wood_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::STORAGE: case RoomType::STAIRCASE:
            r.texWall = "textures/concrete_wall"; r.texFloor = "textures/concrete_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::BATHROOM:
            r.texWall = "textures/tile_wall"; r.texFloor = "textures/tile_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::GARAGE:
            r.texWall = "textures/concrete_wall"; r.texFloor = "textures/concrete_floor"; r.texCeil = "textures/metal_panel"; break;
        case RoomType::OUTDOOR:
            r.texWall = "textures/rust_metal"; r.texFloor = "textures/grass"; r.texCeil = ""; break;
        case RoomType::COMM_ROOM:
            r.texWall = "textures/metal_panel"; r.texFloor = "textures/tile_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::GATE_AREA:
            r.texWall = "textures/concrete_wall"; r.texFloor = "textures/concrete_floor"; r.texCeil = "textures/ceiling"; break;
        case RoomType::PUZZLE_ROOM:
            r.texWall = "textures/metal_panel"; r.texFloor = "textures/concrete_floor";
            r.texCeil = r.isUnderground ? "textures/concrete_wall" : "textures/ceiling"; break;
        case RoomType::UNDERGROUND_BASE: case RoomType::CELL: default:
            r.texWall = "textures/concrete_wall"; r.texFloor = "textures/concrete_floor"; r.texCeil = "textures/concrete_wall"; break;
        }
    }
}

// ── Render ────────────────────────────────────────────────────────────────────
void World::drawProp(Renderer& rend, const Prop& p) const {
    auto& rc = ResourceCache::get();
    const Mesh* m = (p.meshType != "box") ? rc.mesh(p.meshType) : nullptr;
    if (m) {
        rend.setMaterial(p.tex.empty() ? nullptr : rc.texture(p.tex), Renderer::MapMode::MESH, 1.0f, 1.0f);
        rend.drawMesh(*m, mat4::translate(p.pos.x, p.pos.y, p.pos.z) * mat4::rotateY(p.yaw), p.color);
        rend.clearMaterial();
    } else if (p.meshType == "box") {
        rend.drawBox(p.pos, p.scale, p.color);
    } else {                                   // model missing: bounding box stand-in
        rend.drawBox({p.pos.x, p.pos.y + p.scale.y * 0.5f, p.pos.z}, p.scale, p.color);
    }
}

void World::render(Renderer& rend) {
    auto& rc = ResourceCache::get();
    const vec3 cam = rend.getCameraPos();
    const float cull = Settings::get().drawDistance();       // graphics quality (LOW/MEDIUM/HIGH)
    const float propCull = Settings::get().propDistance();
    for (size_t ri = 0; ri < rooms.size(); ++ri) {
        Room& r = *rooms[ri];
        auto& b = r.bounds;
        // distance cull (fog hides everything beyond ~40 m anyway)
        float dx = std::max({b.min.x - cam.x, 0.0f, cam.x - b.max.x});
        float dz = std::max({b.min.z - cam.z, 0.0f, cam.z - b.max.z});
        if (dx*dx + dz*dz > cull*cull) continue;
        {   // view-frustum test of the room's bounding sphere
            const vec3 mid = {(b.min.x+b.max.x)*.5f, (b.min.y+b.max.y)*.5f, (b.min.z+b.max.z)*.5f};
            const float rad = 0.5f * std::sqrt((b.max.x-b.min.x)*(b.max.x-b.min.x) + (b.max.z-b.min.z)*(b.max.z-b.min.z) + 16.0f);
            if (!rend.sphereVisible(mid, rad)) continue;
        }

        PointLight pl[3];
        int nl = 0;
        for (auto& L : r.lights) {
            if (nl >= 3) break;
            pl[nl].pos = L.pos; pl[nl].color = L.color * L.brightness; pl[nl].range = L.range;
            ++nl;
        }
        rend.setLights(pl, nl);

        float cx = (b.min.x+b.max.x)*.5f, cz = (b.min.z+b.max.z)*.5f;
        float w = b.max.x - b.min.x, d = b.max.z - b.min.z;

        const Texture* tFloor = r.texFloor.empty() ? nullptr : rc.texture(r.texFloor);
        const Texture* tCeil  = r.texCeil.empty()  ? nullptr : rc.texture(r.texCeil);
        const Texture* tWall  = r.texWall.empty()  ? nullptr : rc.texture(r.texWall);

        rend.setMaterial(tFloor, Renderer::MapMode::WORLD, 0.30f, 1.0f);
        if (r.type == RoomType::STAIRCASE) {
            // 12 steps ramping from y=0 (z=58) down to y=-5 (z=70)
            for (int k = 0; k < 12; ++k) {
                float top = -5.0f * (k + 1) / 12.0f;
                float h = top + 5.0f;
                rend.drawBox({cx, -5.0f + h*0.5f, 58.5f + k}, {w, h, 1.0f}, r.floorColor);
            }
            rend.drawPlane({cx, b.min.y, (b.min.z+58)*.5f}, {w, 58 - b.min.z}, r.floorColor);
        } else {
            rend.drawPlane({cx, b.min.y, cz}, {w, d}, r.floorColor);
        }
        rend.setMaterial(tCeil, Renderer::MapMode::WORLD, 0.25f, 1.0f);
        rend.drawPlane({cx, b.max.y, cz}, {w, d}, r.ceilColor);

        rend.setMaterial(tWall, Renderer::MapMode::WORLD, 0.33f, 1.0f);
        if (ri < m_wallRange.size())
            for (int i = m_wallRange[ri].first; i < m_wallRange[ri].second; ++i) {
                const Wall& wl = walls[i];
                vec3 c = (wl.box.min + wl.box.max) * 0.5f, sz = wl.box.max - wl.box.min;
                if (!rend.sphereVisible(c, 0.5f * sz.length())) continue;     // wall segment outside the view
                rend.drawBox(c, sz, wl.color);
            }
        rend.clearMaterial();

        // decorations (models) -- nearer than propCull only
        {
            float px = std::max({b.min.x - cam.x, 0.0f, cam.x - b.max.x});
            float pz = std::max({b.min.z - cam.z, 0.0f, cam.z - b.max.z});
            if (px*px + pz*pz < propCull*propCull) {
                for (auto& p : r.props) {
                    float ddx = p.pos.x - cam.x, ddz = p.pos.z - cam.z;
                    if (ddx*ddx + ddz*ddz > propCull*propCull) continue;
                    if (!rend.sphereVisible({p.pos.x, p.pos.y + 0.8f, p.pos.z}, 1.6f)) continue;
                    drawProp(rend, p);
                }
                // ceiling lamps: glow with their (flickering) light
                if (const Mesh* lamp = rc.mesh("lamp")) {
                    const Texture* lt = rc.texture("textures/metal_panel");
                    for (auto& L : r.lights) {
                        rend.setMaterial(lt, Renderer::MapMode::MESH, 1.0f, 2.5f);
                        rend.setEmissive(0.9f * L.brightness);
                        rend.drawMesh(*lamp, mat4::translate(L.pos.x, b.max.y - 0.08f, L.pos.z),
                                      {L.color.x, L.color.y, L.color.z, 1.0f});
                        rend.clearMaterial();
                    }
                }
            }
        }
        rend.clearMaterial();
        for (auto& p : r.props) if (p.meshType == "box") rend.drawBox(p.pos, p.scale, p.color);
    }

    // Door frames + leaves (slide sideways into the wall when open)
    rend.setLights(nullptr, 0);
    const Mesh* frame = rc.mesh("door_frame");
    const Mesh* leaf  = rc.mesh("door_leaf");
    const Mesh* bars  = rc.mesh("cell_bars");
    for (auto& dr : doors) {
        float dd = std::fabs(dr.pos.x - cam.x) + std::fabs(dr.pos.z - cam.z);
        if (dd > cull) continue;
        const bool under = dr.pos.y < -1.0f;
        const float yaw = dr.alongX ? 0.0f : PI * 0.5f;
        if (frame) {
            rend.setMaterial(rc.texture(under ? "textures/concrete_wall" : "textures/plaster_dark"), Renderer::MapMode::MESH, 1.0f, 1.0f);
            rend.drawMesh(*frame, mat4::translate(dr.pos.x, dr.pos.y, dr.pos.z) * mat4::rotateY(yaw), {0.8f,0.75f,0.7f,1});
            rend.clearMaterial();
        }
        if (dr.opening) continue;
        float slide = std::min(1.0f, dr.openAngle / 90.0f) * 1.35f;
        const bool cellDoor = dr.label.compare(0, 4, "Cell") == 0;
        const Mesh* lm = cellDoor ? bars : leaf;
        if (lm) {
            vec4 tint = dr.locked ? vec4{0.7f,0.6f,0.55f,1} : vec4{1.0f,0.95f,0.9f,1};
            rend.setMaterial(rc.texture(cellDoor ? "textures/rust_metal" : "textures/door_wood"), Renderer::MapMode::MESH, 1.0f, 1.0f);
            vec3 c = dr.pos;
            if (dr.alongX) c.x += slide; else c.z += slide;
            rend.drawMesh(*lm, mat4::translate(c.x, c.y, c.z) * mat4::rotateY(yaw), tint);
            rend.clearMaterial();
        } else {                                              // model missing: original box leaf
            vec4 dc = dr.locked ? vec4{0.35f,0.22f,0.10f,1} : vec4{0.55f,0.38f,0.18f,1};
            vec3 c = dr.pos + vec3{0, 1.1f, 0};
            if (dr.alongX) { c.x += slide; rend.drawBox(c, {1.4f, 2.2f, 0.12f}, dc); }
            else           { c.z += slide; rend.drawBox(c, {0.12f, 2.2f, 1.4f}, dc); }
        }
    }
}

// ── Queries ───────────────────────────────────────────────────────────────────
Room* World::getRoomAt(const vec3& pos) {
    int i = roomIndexAt(pos);
    return i >= 0 ? rooms[i].get() : nullptr;
}

Door* World::getNearestDoor(const vec3& pos, float maxDist) {
    Door* best = nullptr;
    float bestD = maxDist * maxDist;
    for (auto& d : doors) {
        if (d.opening) continue;
        if (std::fabs(d.pos.y - pos.y) > 2.5f) continue;
        float dx = d.pos.x - pos.x, dz = d.pos.z - pos.z;
        float dist2 = dx*dx + dz*dz;
        if (dist2 < bestD) { bestD = dist2; best = &d; }
    }
    return best;
}

bool World::isUndergroundPos(const vec3& pos) const { return pos.z > m_undergroundBoundaryZ; }

float World::groundY(const vec3& p) const {
    if (p.z >= 70.0f) return -5.0f;
    if (p.z > 58.0f && p.x >= -5.0f && p.x <= 5.0f) return -5.0f * (p.z - 58.0f) / 12.0f;
    return 0.0f;
}

AABB World::doorBox(const Door& d) const {
    if (d.alongX) return { {d.pos.x-0.7f, d.pos.y, d.pos.z-0.15f}, {d.pos.x+0.7f, d.pos.y+2.2f, d.pos.z+0.15f} };
    return { {d.pos.x-0.15f, d.pos.y, d.pos.z-0.7f}, {d.pos.x+0.15f, d.pos.y+2.2f, d.pos.z+0.7f} };
}

bool World::blockedAt(float x, float z, float y, float r) const {
    // y is the FEET height.  A box blocks if the body (feet..feet+1.6 m) overlaps it
    // vertically, so low furniture can be jumped over.
    auto hit = [&](const AABB& a) {
        if (y >= a.max.y - 0.02f || y + 1.6f <= a.min.y) return false;
        float cx = std::min(std::max(x, a.min.x), a.max.x);
        float cz = std::min(std::max(z, a.min.z), a.max.z);
        float dx = x - cx, dz = z - cz;
        return dx*dx + dz*dz < r*r;
    };
    for (const Wall& w : walls) if (hit(w.box)) return true;
    for (const Door& d : doors) if (!d.opening && !d.open && hit(doorBox(d))) return true;
    for (const AABB& c : colliders) if (hit(c)) return true;
    return false;
}

bool World::isSolid(const vec3& p) const { return blockedAt(p.x, p.z, p.y, 0.01f); }

vec3 World::resolveCollision(const vec3& o, const vec3& n, float r) const {
    if (!blockedAt(n.x, n.z, o.y, r)) return n;
    if (blockedAt(o.x, o.z, o.y, r)) return n;        // already overlapping (e.g. landed on furniture): let the mover walk out
    if (!blockedAt(n.x, o.z, o.y, r)) return {n.x, n.y, o.z};     // slide along walls
    if (!blockedAt(o.x, n.z, o.y, r)) return {o.x, n.y, n.z};
    return o;
}

static bool seg2DHitsBox(float ax, float az, float bx, float bz, const AABB& a) {
    float t0 = 0, t1 = 1, dx = bx - ax, dz = bz - az;
    float p[4] = {-dx, dx, -dz, dz};
    float q[4] = {ax - a.min.x, a.max.x - ax, az - a.min.z, a.max.z - az};
    for (int i = 0; i < 4; ++i) {
        if (std::fabs(p[i]) < 1e-6f) { if (q[i] < 0) return false; }
        else { float t = q[i] / p[i];
               if (p[i] < 0) { if (t > t1) return false; if (t > t0) t0 = t; }
               else          { if (t < t0) return false; if (t < t1) t1 = t; } }
    }
    return true;
}

bool World::segmentClear(const vec3& a, const vec3& b) const {
    const float ym = std::min(a.y, b.y) + 1.2f;
    for (const Wall& w : walls) {
        if (ym < w.box.min.y || ym > w.box.max.y) continue;
        if (seg2DHitsBox(a.x, a.z, b.x, b.z, w.box)) return false;
    }
    for (const Door& d : doors) {
        if (d.opening || d.open) continue;
        AABB bx = doorBox(d);
        if (ym < bx.min.y || ym > bx.max.y) continue;
        if (seg2DHitsBox(a.x, a.z, b.x, b.z, bx)) return false;
    }
    return true;
}

void World::openDoorsNear(const vec3& p, float radius) {
    for (auto& d : doors) {
        if (d.opening || d.open || d.locked) continue;
        float dx = d.pos.x - p.x, dz = d.pos.z - p.z;
        if (dx*dx + dz*dz < radius*radius && std::fabs(d.pos.y - p.y) < 2.5f) d.open = true;
    }
}

bool World::findPath(const vec3& from, const vec3& to, std::vector<vec3>& out) const {
    out.clear();
    int ra = roomIndexAt(from + vec3{0,0.5f,0}), rb = roomIndexAt(to + vec3{0,0.5f,0});
    if (ra < 0 || rb < 0) return false;
    if (ra == rb) { out.push_back(to); return true; }
    const int N = (int)rooms.size();
    std::vector<int> prevRoom(N, -2), prevDoor(N, -1);
    std::vector<int> q; q.push_back(ra); prevRoom[ra] = -1;
    for (size_t h = 0; h < q.size() && prevRoom[rb] == -2; ++h) {
        int cur = q[h];
        for (size_t di = 0; di < doors.size(); ++di) {
            const Door& d = doors[di];
            if (d.locked && !d.open && !d.opening) continue;
            int x = m_doorRooms[di].first, y = m_doorRooms[di].second, nx = -1;
            if (x == cur) nx = y; else if (y == cur) nx = x;
            if (nx < 0 || prevRoom[nx] != -2) continue;
            prevRoom[nx] = cur; prevDoor[nx] = (int)di; q.push_back(nx);
        }
    }
    if (prevRoom[rb] == -2) return false;
    std::vector<int> route;      // door indices from goal back to start
    for (int r = rb; r != ra; r = prevRoom[r]) route.push_back(prevDoor[r]);
    int cur = ra;
    for (int i = (int)route.size() - 1; i >= 0; --i) {
        const Door& d = doors[route[i]];
        vec3 n = d.alongX ? vec3{0,0,1} : vec3{1,0,0};
        int roomPos = m_doorRooms[route[i]].first;       // room on the +n side
        vec3 sideCur  = d.pos + n * (cur == roomPos ?  0.9f : -0.9f);
        vec3 sideNext = d.pos + n * (cur == roomPos ? -0.9f :  0.9f);
        sideCur.y = sideNext.y = d.pos.y;
        out.push_back(sideCur); out.push_back(sideNext);
        cur = (cur == m_doorRooms[route[i]].first) ? m_doorRooms[route[i]].second : m_doorRooms[route[i]].first;
    }
    out.push_back(to);
    return true;
}

} // namespace TheWarden
