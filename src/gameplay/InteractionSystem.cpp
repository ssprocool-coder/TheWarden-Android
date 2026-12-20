#include "InteractionSystem.h"
#include "World.h"
#include "Player.h"
#include "Renderer.h"
#include "ResourceCache.h"
#include "AudioManager.h"
#include "PuzzleManager.h"
#include "Logger.h"
#include "Settings.h"
#include <cmath>

namespace TheWarden {

static const char* ITEM_NAMES_[ITEM_COUNT] = {
    "Cell Key","Storage Key","Garage Key","Office Key","Comm Key","Gate Key","Fuse","Battery",
    "Valve Handle","Keycard","Flashlight","Note A","Note B","Note C","Circuit Wire"
};
const char* InteractionSystem::itemName(int id) { return (id >= 0 && id < ITEM_COUNT) ? ITEM_NAMES_[id] : "Item"; }

InteractionSystem& InteractionSystem::get() { static InteractionSystem i; return i; }

void InteractionSystem::build(World& world) {
    m_ents.clear();
    m_hiding = false;
    int pickIdx = 0;
    auto item = [&](ItemID id, float x, float y, float z) {
        Entity e; e.kind = Entity::PICKUP; e.pos = {x, y, z}; e.size = {0.3f, 0.3f, 0.3f};
        e.color = {1.0f, 0.85f, 0.2f, 1.0f}; e.arg = (int)id; e.label = itemName((int)id);
        e.pickIndex = pickIdx++; m_ents.push_back(e);
    };
    auto station = [&](int puzzle, const char* label, float x, float y, float z) {
        Entity e; e.kind = Entity::STATION; e.pos = {x, y, z}; e.size = {0.8f, 1.2f, 0.4f};
        e.color = {0.2f, 0.4f, 0.9f, 1.0f}; e.arg = puzzle; e.label = label; m_ents.push_back(e);
    };
    auto locker = [&](float x, float y, float z) {
        Entity e; e.kind = Entity::LOCKER; e.pos = {x, y, z}; e.size = {0.8f, 1.9f, 0.7f};
        e.color = {0.22f, 0.17f, 0.12f, 1.0f}; e.label = "Locker (hide)"; m_ents.push_back(e);
    };
    auto student = [&](int idx, float x, float y, float z) {
        Entity e; e.kind = Entity::STUDENT; e.pos = {x, y, z}; e.size = {0.45f, 1.4f, 0.3f};
        e.color = {0.6f, 0.6f, 0.75f, 1.0f}; e.arg = idx;
        e.label = (idx >= 0 && idx < NUM_STUDENTS) ? "Student: " + GameState::get().students[idx].name : "Student";
        m_ents.push_back(e);
    };

    // ---- Pickups (order of creation = bit index in GameState::pickedMask; keep stable) ----
    item(ItemID::ITEM_FLASHLIGHT,  -3,  -5, 107);   // player's cell
    item(ItemID::ITEM_NOTE_A,       8,  -5,  74);   // underground corridor
    item(ItemID::ITEM_FUSE,        -2,  -5,  95);
    item(ItemID::ITEM_KEY_GARAGE,   8,   0,  10);   // entrance
    item(ItemID::ITEM_KEY_STORAGE, -17,  0,   3);   // bathroom
    item(ItemID::ITEM_KEY_OFFICE,  -17,  0,  15);   // classroom C
    item(ItemID::ITEM_CIRCUIT_WIRE,-17,  0,  47);   // storage office
    item(ItemID::ITEM_VALVE_HANDLE,-17,  0,  38);   // classroom D
    item(ItemID::ITEM_NOTE_B,       47,  0,  15);   // classroom A
    item(ItemID::ITEM_NOTE_C,       25,  0,  41);   // north corridor
    item(ItemID::ITEM_KEY_COMM,     47,  0,  34);   // classroom B
    item(ItemID::ITEM_BATTERY,      47,  0,  62);   // storage room
    item(ItemID::ITEM_KEYCARD,      47,  0,  47);   // warden's office

    // ---- Lore pages: environmental storytelling (re-readable, not part of the inventory) ----
    auto lore = [&](const char* label, const char* text, float x, float y, float z) {
        Entity e; e.kind = Entity::LORE; e.pos = {x, y, z}; e.size = {0.3f, 0.3f, 0.3f};
        e.color = {0.4f, 0.8f, 1.0f, 1.0f}; e.label = label; e.text = text; m_ents.push_back(e);
    };
    lore("Notice board page", "NOTICE: Night classes are cancelled until further notice. All students must report to the Warden's office when the bell rings. Do not use the basement stairs. - Administration", -3, 0, 4);
    lore("Torn diary page", "Day 12. They keep taking students 'for discipline'. Nobody who goes to the basement comes back the same. I hid a key in the old pipes. If I get out, I will tell everyone.", -17, 0, 22);
    lore("Requisition form", "REQUISITION: 10 cots. 10 cell locks. 1 aluminum bat. Approved by the Warden. Reason: 'Order must be kept.'", -17, 0, 52);
    lore("Handwritten warning", "She hears everything. Running is loud. Crouch and she may walk right past you. If she sees you hide, she WILL look there.", 47, 0, 54);
    lore("Scratched message", "If you are reading this you are in the cells. She will not follow you down the stairs. The basement is the only place she cannot go. Rest there, then climb back up and finish this.", 0, -5, 98);
    lore("Gate instructions", "GATE: Opens with the override code AND the keycard. Someone must radio for help first, or the gate will stay jammed.", 12, 0, -34);

    // ---- Puzzle stations (index = puzzle number) ----
    station(0,  "Pipes",              10, -5,  76);
    station(1,  "Number Lock",        -3, -5,  85);
    station(2,  "Circuit Panel",      30, -5,  90);
    station(3,  "Fuse Box",           22, -5,  92);
    station(4,  "Symbol Panel",       30, -5, 112);
    station(5,  "Memory Tiles",       22, -5, 117);
    station(6,  "Security Panel",     25,  0,  14);
    station(7,  "Generator",          15,  0,  66);
    station(8,  "Valve",              40,  0,  -3);
    station(9,  "Classroom Clues",    40,  0,  38);
    station(10, "Safe",               46,  0,  52);
    station(11, "Hidden Passage",    -12,  0,  54);
    station(12, "Radio",              25,  0,  31);
    station(13, "Door Mechanism",     46,  0,  22);
    station(14, "Main Gate Control",   5,  0, -34);

    // ---- Lockers ----
    locker(  0, 0, 34); locker( 28, 0, 14); locker( 28, 0, 42); locker(-18, 0, 14);
    locker( 48, 0, 30); locker( 28, 0, 54); locker( -3, 0, 10); locker(-12, 0, 42);

    // ---- Students (cells 2..10 -> student 0..8; student 9 in the puzzle room) ----
    for (int i = 0; i < 4; ++i) student(i, -3.0f + 4*(i+1), -5, 105);
    for (int i = 0; i < 5; ++i) student(4 + i, 17.0f + 4*i, -5, 75);
    student(9, 30, -5, 104);

    // face stations / lockers / students towards the middle of their room (snapped to a wall axis)
    for (auto& e : m_ents) {
        if (e.kind == Entity::PICKUP || e.kind == Entity::LORE) continue;
        if (Room* r = world.getRoomAt({e.pos.x, e.pos.y + 0.5f, e.pos.z})) {
            float dx = (r->bounds.min.x + r->bounds.max.x) * 0.5f - e.pos.x, dz = (r->bounds.min.z + r->bounds.max.z) * 0.5f - e.pos.z;
            e.yaw = (std::fabs(dx) > std::fabs(dz)) ? (dx > 0 ? PI * 0.5f : -PI * 0.5f) : (dz > 0 ? 0.0f : PI);
        }
    }
    syncFromState();
}

void InteractionSystem::syncFromState() {
    auto& gs = GameState::get();
    for (auto& e : m_ents) {
        if (e.kind == Entity::PICKUP) e.active = !(gs.pickedMask & (1u << e.pickIndex));
        if (e.kind == Entity::STUDENT && e.arg >= 0 && e.arg < NUM_STUDENTS) e.active = !gs.students[e.arg].rescued;
    }
}

void InteractionSystem::rescueStudent(int idx) {
    for (auto& e : m_ents) if (e.kind == Entity::STUDENT && e.arg == idx) e.active = false;
}

void InteractionSystem::render(Renderer& rend, float time) const {
    rend.setLights(nullptr, 0);
    auto& rc = ResourceCache::get();
    static const char* kPickupModel[ITEM_COUNT] = {
        "pk_key","pk_key","pk_key","pk_key","pk_key","pk_key","pk_fuse","pk_battery",
        "pk_valve","pk_card","pk_flashlight","pk_note","pk_note","pk_note","pk_wire" };
    const float cullD = Settings::get().propDistance() * 1.3f;
    const bool shadows = Settings::get().blobShadows();
    const vec3 camP = rend.getCameraPos();
    for (const auto& e : m_ents) {
        if (!e.active) continue;
        { const float ddx = e.pos.x - camP.x, ddz = e.pos.z - camP.z;
          if (ddx * ddx + ddz * ddz > cullD * cullD) continue;
          if (!rend.sphereVisible({e.pos.x, e.pos.y + 1.0f, e.pos.z}, 1.6f)) continue; }
        if (shadows) rend.drawBlobShadow(e.pos, e.kind == Entity::STUDENT ? 0.45f : e.kind == Entity::LOCKER ? 0.65f :
                                                 e.kind == Entity::STATION ? 0.6f : 0.22f, e.kind == Entity::PICKUP || e.kind == Entity::LORE ? 0.25f : 0.38f);
        vec4 c = e.color;
        vec3 pos = e.pos;
        const Mesh* mesh = nullptr; const Texture* tex = nullptr; float yaw = e.yaw; float emissive = 0.0f; float gain = 1.0f;
        if (e.kind == Entity::PICKUP || e.kind == Entity::LORE) {
            float pulse = 0.65f + 0.35f * std::sin(time * 4.0f + pos.x);
            c = e.kind == Entity::LORE ? vec4{0.4f * pulse, 0.8f * pulse, 1.0f * pulse, 1.0f} : vec4{1.0f * pulse, 0.85f * pulse, 0.2f * pulse, 1.0f};
            pos.y += 0.9f + 0.08f * std::sin(time * 2.0f);
            if (e.kind == Entity::LORE) mesh = rc.mesh("pk_note");
            else if (e.arg >= 0 && e.arg < ITEM_COUNT) mesh = rc.mesh(kPickupModel[e.arg]);
            tex = rc.texture("textures/metal_panel"); yaw = time * 1.5f; emissive = 1.2f; gain = 3.0f;
            if (mesh) {
                rend.setMaterial(tex, Renderer::MapMode::MESH, 1.0f, gain); rend.setEmissive(emissive);
                rend.drawMesh(*mesh, mat4::translate(pos.x, pos.y, pos.z) * mat4::rotateY(yaw) * mat4::scale(1.6f, 1.6f, 1.6f), c);
                rend.clearMaterial();
                continue;
            }
        } else if (e.kind == Entity::STATION) {
            auto& gs = GameState::get();
            if (gs.puzzles[e.arg].solved)        c = {0.2f, 0.7f, 0.25f, 1.0f};
            else if (!gs.puzzles[e.arg].unlocked) c = {0.6f, 0.15f, 0.15f, 1.0f};
            const Mesh* body = rc.mesh("terminal"); const Mesh* scr = rc.mesh("terminal_screen");
            if (body && scr) {
                mat4 T = mat4::translate(e.pos.x, e.pos.y, e.pos.z) * mat4::rotateY(yaw);
                rend.setMaterial(rc.texture("textures/metal_panel"), Renderer::MapMode::MESH, 1.0f, 1.6f);
                rend.drawMesh(*body, T, {0.8f, 0.85f, 0.9f, 1});
                rend.clearMaterial();
                float flick = 0.8f + 0.2f * std::sin(time * 9.0f + e.pos.x);
                rend.setEmissive(1.6f * flick);
                rend.drawMesh(*scr, T, {c.x * 0.8f, c.y * 0.8f, c.z * 0.8f, 1});
                rend.clearMaterial();
                continue;
            }
            pos.y += e.size.y * 0.5f + 0.1f;
        } else if (e.kind == Entity::LOCKER) {
            if (const Mesh* m = rc.mesh("locker")) {
                rend.setMaterial(rc.texture("textures/metal_panel"), Renderer::MapMode::MESH, 1.0f, 1.8f);
                rend.drawMesh(*m, mat4::translate(e.pos.x, e.pos.y, e.pos.z) * mat4::rotateY(yaw), {0.75f, 0.6f, 0.45f, 1});
                rend.clearMaterial();
                continue;
            }
            pos.y += e.size.y * 0.5f;
        } else if (e.kind == Entity::STUDENT) {
            if (const Mesh* m = rc.mesh("student")) {
                rend.setMaterial(rc.texture("textures/characters"), Renderer::MapMode::MESH, 1.0f, 1.3f);
                rend.drawMesh(*m, mat4::translate(e.pos.x, e.pos.y, e.pos.z) * mat4::rotateY(yaw), {1, 1, 1, 1});
                rend.clearMaterial();
                continue;
            }
            pos.y += e.size.y * 0.5f;
        } else {
            pos.y += e.size.y * 0.5f;
        }
        rend.drawBox(pos, e.size, c);                              // procedural fallback
        if (e.kind == Entity::STUDENT)
            rend.drawSphere({pos.x, pos.y + e.size.y * 0.5f + 0.18f, pos.z}, 0.18f, {0.85f, 0.7f, 0.6f, 1.0f});
    }
}

const InteractionSystem::Entity* InteractionSystem::nearest(const vec3& p, float maxDist) const {
    const Entity* best = nullptr; float bd = maxDist * maxDist;
    for (const auto& e : m_ents) {
        if (!e.active || e.kind == Entity::STUDENT) continue;
        if (std::fabs(e.pos.y - p.y) > 2.5f) continue;
        float dx = e.pos.x - p.x, dz = e.pos.z - p.z, d2 = dx*dx + dz*dz;
        if (d2 < bd) { bd = d2; best = &e; }
    }
    return best;
}
InteractionSystem::Entity* InteractionSystem::nearest(const vec3& p, float maxDist) {
    return const_cast<Entity*>(static_cast<const InteractionSystem*>(this)->nearest(p, maxDist));
}

void InteractionSystem::ejectFromHiding(Player& player) {
    if (!m_hiding) return;
    m_hiding = false; player.setHiding(false); player.setPosition(m_exitPos);
}

std::string InteractionSystem::prompt(const Player& player, World& world) const {
    if (m_hiding) return "USE: leave hiding spot";
    const vec3& p = player.getPosition();
    const Entity* e = nearest(p, 2.2f);
    Door* d = world.getNearestDoor(p, 2.0f);
    float de = e ? (e->pos - p).length() : 1e9f, dd = d ? (d->pos - p).length() : 1e9f;
    if (e && de <= dd) return "USE: " + e->label;
    if (d && !d->open) return std::string("USE: open ") + d->label + (d->locked ? " (locked)" : "");
    return "";
}

bool InteractionSystem::interact(Player& player, World& world) {
    auto say = [&](const std::string& m) { if (notify) notify(m); };
    if (m_hiding) {
        m_hiding = false; player.setHiding(false); player.setPosition(m_exitPos);
        return true;
    }
    const vec3 p = player.getPosition();
    Entity* e = nearest(p, 2.2f);
    Door* d = world.getNearestDoor(p, 2.0f);
    float de = e ? (e->pos - p).length() : 1e9f, dd = d ? (d->pos - p).length() : 1e9f;

    if (e && de <= dd) {
        auto& gs = GameState::get();
        switch (e->kind) {
        case Entity::PICKUP:
            player.pickUpItem((ItemID)e->arg);
            gs.pickedMask |= (1u << e->pickIndex);
            e->active = false;
            AudioManager::get().playSound(SoundID::SFX_PICKUP, 0.9f);
            say(std::string("Picked up: ") + e->label);
            if (e->arg == (int)ItemID::ITEM_NOTE_A || e->arg == (int)ItemID::ITEM_NOTE_B ||
                e->arg == (int)ItemID::ITEM_NOTE_C) { if (onNote) onNote(e->arg); }
            return true;
        case Entity::LORE:
            AudioManager::get().playSound(SoundID::SFX_PICKUP, 0.5f);
            if (onLore) onLore(e->text);
            return true;
        case Entity::LOCKER:
            m_exitPos = p; m_hiding = true;
            AudioManager::get().playSound(SoundID::SFX_LOCKER, 0.8f);
            player.setPosition({e->pos.x, e->pos.y, e->pos.z});
            player.setHiding(true);
            say("Hiding... USE to come out");
            return true;
        case Entity::STATION: {
            int idx = e->arg;
            if (gs.puzzles[idx].solved) { say("Already solved."); return true; }
            if (!gs.puzzles[idx].unlocked) {
                say(idx > 0 ? "Locked: solve \"" + gs.puzzles[idx-1].name + "\" first." : "Locked.");
                return true;
            }
            if (onStation) onStation(idx);
            return true;
        }
        default: break;
        }
        return false;
    }
    if (d && !d->open) {
        if (d->locked) {
            bool has = d->keyItemId >= 0 && GameState::get().inventory.test((size_t)d->keyItemId);
            if (has) {
                d->locked = false; d->open = true;
                AudioManager::get().playSound(SoundID::SFX_DOOR_OPEN, 0.8f);
                say(std::string("Unlocked: ") + d->label);
            } else if (d->cellIndex >= 0) {
                AudioManager::get().playSound(SoundID::SFX_DOOR_LOCKED, 0.8f);
                say("The cell is locked. Help is needed to open it.");
            } else {
                AudioManager::get().playSound(SoundID::SFX_DOOR_LOCKED, 0.8f);
                say(d->keyItemId >= 0 ? std::string("Locked. Needs: ") + itemName(d->keyItemId) : "Locked.");
            }
        } else {
            d->open = true;
            AudioManager::get().playSound(SoundID::SFX_DOOR_OPEN, 0.6f);
        }
        return true;
    }
    return false;
}

} // namespace TheWarden
