#include "World.h"
#include "InteractionSystem.h"
#include "Granny.h"
#include "Player.h"
#include "GameState.h"
#include "Renderer.h"
#include <cstdio>
#include <set>
#include <queue>
#include <cmath>
using namespace TheWarden;
namespace TheWarden { Renderer g_renderer; }
static World w;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Granny* mkGranny(const vec3& start, std::vector<PatrolNode> patrol) {
    static Granny g; g = Granny();
    g.init(start, patrol); g.setBaseBoundaryZ(w.getUndergroundBoundaryZ()); g.isActive = true;
    g.resolveMove = [](const vec3& o, const vec3& n) { vec3 r = w.resolveCollision(o, n, 0.4f); r.y = w.groundY(r); return r; };
    g.lineOfSight = [](const vec3& a, const vec3& b) { return w.segmentClear(a, b); };
    g.findPath    = [](const vec3& a, const vec3& b, std::vector<vec3>& o) { return w.findPath(a, b, o); };
    g.onMoved     = [](const vec3& p) { w.openDoorsNear(p, 1.6f); };
    return &g;
}

int main() {
    GameState::get().reset();
    w.build();
    InteractionSystem::get().build(w);
    { std::vector<vec3> reserved; InteractionSystem::get().positions(reserved); w.populateProps(reserved); }
    printf("world: %zu walls, %zu furniture colliders, %zu doors\n", w.walls.size(), w.colliders.size(), w.doors.size());

    // ---- 1. reachability with furniture (all doors open) ----
    for (auto& d : w.doors) d.open = true;
    const float S = 0.25f; auto key = [&](float x, float z) { return std::make_pair((int)std::floor(x/S), (int)std::floor(z/S)); };
    std::set<std::pair<int,int>> seen; std::queue<vec3> q; vec3 st{-3, -5, 105}; q.push(st); seen.insert(key(st.x, st.z));
    const int dx[4] = {1,-1,0,0}, dz[4] = {0,0,1,-1};
    while (!q.empty()) { vec3 p = q.front(); q.pop();
        for (int i = 0; i < 4; ++i) { vec3 n{p.x + dx[i]*S, 0, p.z + dz[i]*S}; n.y = w.groundY(n); vec3 o = p; o.y = w.groundY(p);
            if (n.x < -40 || n.x > 70 || n.z < -45 || n.z > 125) continue;
            vec3 r = w.resolveCollision(o, n, 0.35f);
            if (std::fabs(r.x - n.x) > 1e-4f || std::fabs(r.z - n.z) > 1e-4f) continue;
            if (seen.insert(key(n.x, n.z)).second) q.push(n); } }
    { struct P{const char*n; float x,z;} r[] = {{"cell1",-3,105},{"cell1 door",-3,109},{"CBA mid",5,115},{"CBA->UPR door",14,115},{"UPR",25,110},{"UPR->CBB door",25,101},{"CBB",25,90},{"CBB->UC door",14,90},{"UC",5,85},{"UC south",0,72},{"stairs door",0,70.5f},{"stairs mid",0,64},{"stairs top",0,58.5f},{"back corridor",0,52}};
      for (auto& p : r) printf("   route %-14s (%.1f,%.1f): %s\n", p.n, p.x, p.z, seen.count(key(p.x,p.z)) ? "ok" : "BLOCKED"); }
    std::vector<vec3> pts; InteractionSystem::get().positions(pts);
    int unreach = 0;
    for (const vec3& p : pts) {
        bool ok = false;
        for (float ox = -2.0f; ox <= 2.0f && !ok; ox += S) for (float oz = -2.0f; oz <= 2.0f && !ok; oz += S)
            if (ox*ox + oz*oz <= 2.0f*2.0f && seen.count(key(p.x + ox, p.z + oz))) ok = true;   // USE reach is 2.2 m
        if (!ok) { ++unreach; printf("  unreachable interactable at (%.1f,%.1f,%.1f)\n", p.x, p.y, p.z); }
    }
    printf("[1] interactables: %zu, unreachable: %d, walkable cells: %zu\n", pts.size(), unreach, seen.size());
    fails += unreach;
    // every door must have walkable space on both sides
    int blockedDoors = 0;
    for (auto& d : w.doors) {
        vec3 n = d.alongX ? vec3{0,0,1} : vec3{1,0,0};
        for (float s : {-1.0f, 1.0f}) { vec3 p = d.pos + n * (1.0f * s); if (!seen.count(key(p.x, p.z))) { ++blockedDoors; printf("  door '%s' blocked by furniture on one side\n", d.label.c_str()); break; } }
    }
    printf("[1b] doors with furniture blocking an approach: %d of %zu\n", blockedDoors, w.doors.size()); fails += blockedDoors;

    // ---- 2. jumping over low furniture ----
    int lowTested = 0, jumpOk = 0;
    for (const AABB& c : w.colliders) {
        if (c.max.y > 0.62f || c.max.y < 0.2f) continue;           // low props only
        float cz = (c.min.z + c.max.z) * 0.5f; vec3 o{c.min.x - 0.5f, 0.0f, cz}, n{c.min.x - 0.2f, 0.0f, cz};
        if (w.resolveCollision(o, n, 0.35f).x < n.x - 1e-4f) {      // blocked on the ground...
            ++lowTested; vec3 oa = o; oa.y = 0.7f; vec3 na = n; na.y = 0.7f;
            if (w.resolveCollision(oa, na, 0.35f).x >= na.x - 1e-4f) ++jumpOk;   // ...but free at jump height
        }
        if (lowTested >= 12) break;
    }
    printf("[2] low props blocking on the ground: %d; passable at jump height: %d\n", lowTested, jumpOk);
    CHECK(lowTested == 0 || jumpOk == lowTested, "jump does not clear low furniture");

    // ---- 3. Granny patrol: no long stalls, visits all nodes ----
    {
        std::vector<PatrolNode> patrol = {
            {{ 2.5f, 0,  6}, 1.0f}, {{12, 0, 25}, 1.0f}, {{-12, 0, 20}, 1.0f}, {{12, 0, 25}, 0.5f},
            {{12, 0, 40}, 1.0f}, {{-12, 0, 36}, 1.0f}, {{12, 0, 40}, 0.5f}, {{12, 0, 50}, 1.0f},
            {{-12, 0, 50}, 1.0f}, {{12, 0, 50}, 0.5f}, {{12, 0, 40}, 0.5f}, {{12, 0, 25}, 0.5f} };
        for (auto& d : w.doors) if (d.cellIndex < 0 && d.keyItemId < 0) d.open = false;   // closed again: she must open them
        Granny* g = mkGranny({12, 0, 25}, patrol);
        vec3 far{5, -5, 80};                           // player safely underground
        float t = 0, still = 0, maxStill = 0, dist = 0; vec3 prev = g->getPosition(); std::set<int> visited;
        for (int i = 0; i < 30 * 600; ++i) {           // 10 minutes at 30 Hz
            g->update(1.0f / 30.0f, far, true, 0.0f, false); t += 1.0f / 30.0f; w.update(1.0f / 30.0f);
            vec3 p = g->getPosition(); float m = (p - prev).length(); dist += m; prev = p;
            still = (m < 0.002f) ? still + 1.0f/30.0f : 0.0f; if (still > maxStill) maxStill = still;
            for (int n = 0; n < (int)patrol.size(); ++n) if ((p - patrol[n].pos).length() < 0.8f) visited.insert(n);
        }
        printf("[3] patrol 10 min: travelled %.0f m, patrol nodes visited %zu/%zu, longest standstill %.1fs\n", dist, visited.size(), patrol.size(), maxStill);
        CHECK(visited.size() >= patrol.size() - 2, "Granny did not reach most patrol nodes");
        CHECK(maxStill < 12.0f, "Granny stood still too long (stuck)");
    }

    // ---- 4. Detection scenarios (state machine) ----
    auto trial = [&](const char* name, bool crouch, float noise, bool hide, float dist, float seconds) {
        for (auto& d : w.doors) d.open = true;
        vec3 gp{12, 0, 25}; Granny* g = mkGranny(gp, {{gp, 100.0f}});
        g->update(0.01f, {12, 0, 5}, false, 0, false);
        vec3 pp{12, 0, 25 + dist};                      // player straight ahead (+z), Granny faces +z by default
        GrannyState first = GrannyState::PATROL; float tFirst = -1, tChase = -1;
        for (float t = 0; t < seconds; t += 1.0f/30.0f) {
            g->setPlayerStealth(crouch, false);
            g->update(1.0f/30.0f, pp, true, noise, hide);
            if (g->getState() != GrannyState::PATROL && tFirst < 0) { tFirst = t; first = g->getState(); }
            if (g->getState() == GrannyState::CHASE && tChase < 0) tChase = t;
        }
        printf("    %-34s first reaction: %s @%.2fs, chase @%s\n", name, tFirst < 0 ? "none" : (first == GrannyState::INVESTIGATE ? "INVESTIGATE" : first == GrannyState::ALERT ? "ALERT" : "other"),
               tFirst, tChase < 0 ? "never" : (std::to_string(tChase).substr(0, 4) + "s").c_str());
        return std::make_pair(tFirst, tChase);
    };
    printf("[4] detection (player 7 m in front of Granny, 8 s):\n");
    auto a = trial("walking in plain sight",      false, 0.5f, false, 7.0f, 8.0f);
    auto b = trial("crouching, silent, in sight", true,  0.0f, false, 7.0f, 8.0f);
    auto c = trial("hiding (never saw it)",       false, 0.0f, true,  7.0f, 8.0f);
    auto d2 = trial("running 10 m away (noise)",  false, 1.0f, false, 10.0f, 8.0f);
    auto e2 = trial("walking 20 m away",          false, 0.5f, false, 20.0f, 8.0f);
    CHECK(a.second > 0, "visible walking player was never chased");
    CHECK(a.second > a.first + 0.5f || a.first > 0.1f, "no reaction delay");
    CHECK(c.first < 0, "hidden player detected");
    CHECK(b.second < 0 || b.second > a.second, "crouching gave no advantage");
    CHECK(d2.first >= 0, "running 10 m away was not heard");
    CHECK(e2.first < 0, "walking 20 m away should not be heard");

    // ---- 5. Hide-bust: Granny sees the player duck into a locker ----
    {
        for (auto& d : w.doors) d.open = true;
        vec3 gp{12, 0, 25}; Granny* g = mkGranny(gp, {{gp, 100.0f}});
        vec3 pp{12, 0, 31}; bool caught = false; g->onPlayerCaught = [&]() { caught = true; };
        float t = 0; bool hide = false;
        for (; t < 12.0f && !caught; t += 1.0f/30.0f) {
            if (t > 2.5f && !hide) hide = true;       // duck into a locker while she is chasing
            g->setPlayerStealth(false, false);
            g->update(1.0f/30.0f, pp, !hide, hide ? 0.0f : 0.5f, hide);
        }
        printf("[5] she SAW the player hide -> drags them out: %s (t=%.1fs)\n", caught ? "YES" : "NO", t);
        CHECK(caught, "hiding in front of Granny should get you caught");
        // unseen hiding: she never saw the hide
        Granny* g2 = mkGranny({12, 0, 25}, {{{12, 0, 25}, 100.0f}}); bool c2 = false; g2->onPlayerCaught = [&]() { c2 = true; };
        for (float tt = 0; tt < 15.0f; tt += 1.0f/30.0f) { g2->setPlayerStealth(false, false); g2->update(1.0f/30.0f, {12, 0, 45}, false, 0.0f, true); }
        printf("[5b] player hidden out of sight: caught=%s\n", c2 ? "YES" : "no"); CHECK(!c2, "unseen hidden player was caught");
    }
    printf("RESULT: %d failure(s)\n", fails);
    return fails;
}
