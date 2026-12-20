#pragma once
#include "Math.h"
#include "GameState.h"
#include <functional>
#include <string>
#include <vector>

namespace TheWarden {

class World;
class Player;
class Renderer;

// World objects the player can use with the USE button: item pickups, puzzle
// stations, hiding lockers and the caged students.  Doors are handled through
// World::doors.  All of this is procedural geometry (no asset files).
class InteractionSystem {
public:
    static InteractionSystem& get();

    struct Entity {
        enum Kind { PICKUP, STATION, LOCKER, STUDENT, LORE } kind;
        vec3 pos;           // floor position
        vec3 size;
        vec4 color;
        std::string label;
        std::string text;      // LORE: the page that is read
        int  arg = 0;       // item id / puzzle idx / student idx
        int  pickIndex = -1;// bit in GameState::pickedMask
        bool active = true;
        float yaw = 0.0f;   // facing (set in build)
    };

    // Floor positions of every pickup/station/locker/student (to keep decoration clear of them).
    void positions(std::vector<vec3>& out) const { for (auto& e : m_ents) out.push_back(e.pos); }

    void build(World& world);                       // (re)create all entities
    void syncFromState();                           // after load: hide collected pickups / rescued students
    void render(Renderer& rend, float time) const;

    // Text for the USE prompt ("" if nothing in reach).
    std::string prompt(const Player& player, World& world) const;
    // Performs the action. Returns false if nothing was in reach.
    bool interact(Player& player, World& world);

    // Callbacks provided by the engine
    std::function<void(int)>                 onStation;     // puzzle index
    std::function<void(const std::string&)>  notify;        // short on-screen message
    std::function<void(int)>                 onNote;
    std::function<void(const std::string&)>  onLore;        // environmental-storytelling pages        // note item id picked up

    void rescueStudent(int idx);                    // hides the figure (door is opened by caller)
    bool isHiding() const { return m_hiding; }
    void ejectFromHiding(Player& player);        // Granny dragged the player out
    static const char* itemName(int id);

private:
    Entity* nearest(const vec3& p, float maxDist);
    const Entity* nearest(const vec3& p, float maxDist) const;
    std::vector<Entity> m_ents;
    bool m_hiding = false;
    vec3 m_exitPos;
};

} // namespace TheWarden
