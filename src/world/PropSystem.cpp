#include "World.h"
#include <cmath>
#include <algorithm>

// Furniture/props.  Each solid prop gets a footprint collider (see World::colliders); placement avoids doorways and
// the supplied reserved points (pickups, puzzle stations, lockers, students).
namespace TheWarden {

namespace {
struct Spec { const char* model; const char* tex; vec3 box; vec4 col; };
const Spec kSpecs[] = {
    {"desk_set",     "textures/wood_dark",     {0.9f,0.9f,1.5f}, {1.0f,0.95f,0.9f,1}},
    {"teacher_desk", "textures/wood_dark",     {1.6f,0.8f,0.8f}, {1.0f,0.95f,0.9f,1}},
    {"bed",          "textures/rust_metal",    {0.9f,0.7f,1.9f}, {0.9f,0.9f,0.9f,1}},
    {"toilet",       "textures/tile_wall",     {0.4f,0.9f,0.7f}, {1,1,1,1}},
    {"sink",         "textures/tile_wall",     {0.6f,1.4f,0.5f}, {1,1,1,1}},
    {"shelf",        "textures/wood_dark",     {1.2f,2.0f,0.4f}, {0.9f,0.85f,0.8f,1}},
    {"crate",        "textures/wood_dark",     {0.6f,0.6f,0.6f}, {1,0.95f,0.9f,1}},
    {"barrel",       "textures/rust_metal",    {0.6f,0.9f,0.6f}, {1,1,1,1}},
    {"locker",       "textures/metal_panel",   {0.8f,1.9f,0.7f}, {0.8f,0.9f,0.8f,1}},
    {"bench",        "textures/wood_dark",     {1.6f,0.5f,0.4f}, {1,0.95f,0.9f,1}},
    {"tree",         "textures/bark",          {1.0f,4.0f,1.0f}, {0.5f,0.65f,0.45f,1}},
    {"window_pane",  "textures/window",        {1.5f,1.3f,0.1f}, {1,1,1,1}},
    {"blackboard",   "textures/blackboard",    {3.2f,1.2f,0.1f}, {1,1,1,1}},
};
const Spec* spec(const std::string& n) { for (auto& s : kSpecs) if (n == s.model) return &s; return &kSpecs[0]; }
}

void World::populateProps(const std::vector<vec3>& reserved) {
    colliders.clear();
    for (auto& r : rooms) {
        r->props.clear();
        addFurniture(*r, reserved);
        for (const Prop& p : r->props) {
            if (p.meshType == "window_pane" || p.meshType == "blackboard") continue;   // wall decoration
            float sx = p.scale.x, sz = p.scale.z;
            if (p.meshType == "tree") sx = sz = 0.7f;                                   // trunk only
            const float c = std::fabs(std::cos(p.yaw)), sn = std::fabs(std::sin(p.yaw));
            const float hx = (c * sx + sn * sz) * 0.5f, hz = (sn * sx + c * sz) * 0.5f;  // rotated footprint, axis aligned
            AABB a; a.min = {p.pos.x - hx, p.pos.y, p.pos.z - hz}; a.max = {p.pos.x + hx, p.pos.y + p.scale.y, p.pos.z + hz};
            colliders.push_back(a);
        }
    }
}

void World::addFurniture(Room& r, const std::vector<vec3>& reserved) {
    const AABB& b = r.bounds;
    const float cx = (b.min.x + b.max.x) * 0.5f, cz = (b.min.z + b.max.z) * 0.5f;
    const float w = b.max.x - b.min.x, d = b.max.z - b.min.z;
    const float fy = b.min.y;

    auto clear = [&](float x, float z, float rad) {
        for (const Door& dr : doors) {
            if (std::fabs(dr.pos.y - fy) > 1.5f) continue;
            float dx = dr.pos.x - x, dz = dr.pos.z - z;
            if (dx*dx + dz*dz < (rad + 1.4f) * (rad + 1.4f)) return false;
        }
        for (const vec3& v : reserved) {
            if (std::fabs(v.y - fy) > 1.5f) continue;
            float dx = v.x - x, dz = v.z - z;
            if (dx*dx + dz*dz < (rad + 1.0f) * (rad + 1.0f)) return false;
        }
        for (const Prop& p : r.props) {
            if (p.meshType == "window_pane" || p.meshType == "blackboard") continue;
            float dx = p.pos.x - x, dz = p.pos.z - z;
            if (dx*dx + dz*dz < (rad + 0.45f) * (rad + 0.45f)) return false;
        }
        return true;
    };
    auto add = [&](const char* model, float x, float z, float yaw, float rad = 0.5f) {
        if (!clear(x, z, rad)) return false;
        const Spec* s = spec(model);
        Prop p; p.meshType = model; p.pos = {x, fy, z}; p.yaw = yaw; p.scale = s->box; p.color = s->col; p.tex = s->tex;
        r.props.push_back(p); return true;
    };
    auto windowAt = [&](float x, float z, float yaw) {   // windows ignore the clear() test; only door gaps matter
        for (const Door& dr : doors) {
            if (std::fabs(dr.pos.y - fy) > 1.5f) continue;
            float dx = dr.pos.x - x, dz = dr.pos.z - z;
            if (dx*dx + dz*dz < 2.2f * 2.2f) return;
        }
        const Spec* s = spec("window_pane");
        Prop p; p.meshType = "window_pane"; p.pos = {x, fy + 2.1f, z}; p.yaw = yaw; p.scale = s->box; p.color = s->col; p.tex = s->tex;
        r.props.push_back(p);
    };
    auto windows = [&](bool south, bool north, bool west, bool east) {
        const float off = 0.05f;
        for (float f : {0.25f, 0.5f, 0.75f}) {
            if (south && w >= 8) windowAt(b.min.x + w*f, b.min.z + off, 0.0f);
            if (north && w >= 8) windowAt(b.min.x + w*f, b.max.z - off, PI);
            if (west  && d >= 8) windowAt(b.min.x + off, b.min.z + d*f, PI*0.5f);
            if (east  && d >= 8) windowAt(b.max.x - off, b.min.z + d*f, -PI*0.5f);
        }
    };

    switch (r.type) {
    case RoomType::CLASSROOM: {
        windows(true, false, true, true);
        { const Spec* s = spec("blackboard"); Prop p; p.meshType = "blackboard"; p.pos = {cx, fy + 1.8f, b.max.z - 0.06f}; p.yaw = PI; p.scale = s->box; p.color = s->col; p.tex = s->tex; r.props.push_back(p); }
        add("teacher_desk", cx, b.max.z - 2.2f, 0.0f, 1.0f);
        int nx = std::max(1, (int)((w - 8.0f) / 2.2f)), nz = std::max(1, (int)((d - 8.0f) / 2.4f));
        for (int i = 0; i < nx; ++i) for (int j = 0; j < nz; ++j)
            add("desk_set", cx + (i - (nx - 1) * 0.5f) * 2.2f, cz + (j - (nz - 1) * 0.5f) * 2.4f - 1.0f, PI, 0.9f);
        break; }
    case RoomType::ENTRANCE:
        windows(false, false, true, true);
        add("bench", b.min.x + 0.6f, cz + 3.0f, PI*0.5f); add("bench", b.max.x - 0.6f, cz - 2.0f, -PI*0.5f);
        break;
    case RoomType::MAIN_HALL:
        windows(false, false, true, true);
        for (float x = b.min.x + 2.0f; x < b.max.x - 2.0f; x += 1.0f) add("locker", x, b.max.z - 0.5f, PI, 0.4f);
        add("bench", cx - 6, b.min.z + 1.0f, 0); add("bench", cx + 6, b.min.z + 1.0f, 0);
        add("crate", b.max.x - 1.0f, cz, 0.3f);
        break;
    case RoomType::CORRIDOR:
        windows(true, true, false, false);
        for (float x = b.min.x + 4.0f; x < b.max.x - 3.0f; x += 7.0f) add("bench", x, b.min.z + 0.5f, 0);
        add("crate", b.max.x - 1.0f, b.max.z - 1.0f, 0.5f); add("barrel", b.min.x + 1.0f, b.max.z - 1.0f, 0);
        break;
    case RoomType::OFFICE:
        windows(true, false, false, true);
        add("teacher_desk", cx, cz, 0.0f, 1.0f); add("shelf", b.max.x - 0.5f, cz + 3.0f, -PI*0.5f); add("shelf", b.max.x - 0.5f, cz - 3.0f, -PI*0.5f);
        add("crate", b.min.x + 1.0f, b.max.z - 1.0f, 0.4f);
        break;
    case RoomType::STORAGE:
        for (float x = b.min.x + 2.0f; x < b.max.x - 2.0f; x += 1.5f) add("shelf", x, b.max.z - 0.4f, PI, 0.6f);
        add("barrel", b.min.x + 1.0f, b.min.z + 1.0f, 0); add("barrel", b.min.x + 1.8f, b.min.z + 1.2f, 0);
        add("crate", cx, cz, 0.2f); add("crate", cx + 0.7f, cz + 0.1f, 0.6f); add("crate", cx + 3, cz - 1, 0);
        break;
    case RoomType::BATHROOM:
        for (int i = 0; i < 3; ++i) add("toilet", b.min.x + 2.0f + i * 3.5f, b.max.z - 0.55f, PI, 0.5f);
        for (int i = 0; i < 3; ++i) add("sink",   b.min.x + 2.0f + i * 3.5f, b.min.z + 0.45f, 0.0f, 0.5f);
        break;
    case RoomType::GARAGE:
        add("teacher_desk", b.min.x + 2.0f, b.max.z - 0.7f, PI, 1.0f);
        add("barrel", b.max.x - 1.0f, b.max.z - 1.0f, 0); add("barrel", b.max.x - 1.0f, b.max.z - 1.9f, 0);
        add("crate", cx, cz, 0.4f); add("crate", cx + 1.0f, cz + 0.3f, 0.1f);
        break;
    case RoomType::PUZZLE_ROOM:
        add("crate", b.min.x + 1.0f, b.min.z + 1.0f, 0.2f); add("barrel", b.max.x - 1.0f, b.min.z + 1.0f, 0);
        add("barrel", b.min.x + 1.0f, b.max.z - 1.0f, 0);  add("shelf", cx, b.max.z - 0.4f, PI);
        break;
    case RoomType::COMM_ROOM:
        add("teacher_desk", cx, b.max.z - 1.2f, PI, 1.0f); add("shelf", b.min.x + 0.4f, cz, PI*0.5f);
        break;
    case RoomType::UNDERGROUND_BASE:
        add("barrel", b.min.x + 0.8f, b.min.z + 2.0f, 0); add("crate", b.max.x - 0.8f, b.max.z - 2.0f, 0.3f);
        add("barrel", b.max.x - 0.8f, b.min.z + 5.0f, 0); add("crate", b.min.x + 0.9f, b.max.z - 6.0f, 0.1f);
        break;
    case RoomType::CELL:
        add("bed", b.min.x + 0.7f, b.min.z + 2.3f, 0.0f, 0.8f);
        add("toilet", b.max.x - 0.6f, b.min.z + 0.5f, 0.0f, 0.5f);
        break;
    case RoomType::OUTDOOR: {
        unsigned s = 12345u;
        auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xFFFF) / 65535.0f; };
        for (int i = 0; i < 40 && (int)r.props.size() < 16; ++i) {
            float x = b.min.x + 2 + rnd() * (w - 4), z = b.min.z + 2 + rnd() * (d - 4);
            if (x > -4.0f && x < 18.0f) continue;       // keep the paths clear
            add("tree", x, z, rnd() * 6.28f, 1.5f);
        }
        break; }
    default: break;
    }
}

} // namespace TheWarden
