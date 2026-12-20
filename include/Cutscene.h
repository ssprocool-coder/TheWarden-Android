#pragma once
#include "Math.h"
#include "Camera.h"
#include "UI.h"
#include <functional>
#include <vector>

namespace TheWarden {

// A scripted camera move with optional narration.  While a cutscene plays the game world is
// frozen, the HUD is hidden, cinematic bars are drawn and the player can skip it.
struct CamKey {
    vec3  pos;
    float yaw   = 0.0f;
    float pitch = 0.0f;
    float dur   = 2.0f;      // seconds to travel from this key to the next (last key: hold time)
};

struct Cutscene {
    std::vector<CamKey>       keys;
    std::vector<DialogueLine> lines;       // narration, played by the engine's DialogueUI
    float fadeIn  = 0.8f;                  // from black
    float fadeOut = 0.8f;                  // to black at the end
    bool  letterbox = true;
};

class CutsceneSystem {
public:
    void play(const Cutscene& c, std::function<void()> onDone);
    // `hold` = narration still running: the camera holds on the last key until it finishes.
    void update(float dt, bool hold);
    void render(Renderer& rend);
    void skip();
    bool hitSkip(float ux, float uy) const;

    bool    active() const { return m_active; }
    Camera* camera()       { return &m_cam; }
    float   time()   const { return m_t; }
    const Cutscene& current() const { return m_c; }

private:
    float total() const;
    void  applyCamera();
    Cutscene m_c;
    Camera   m_cam;
    float    m_t = 0.0f;
    bool     m_active = false;
    std::function<void()> m_onDone;
    float    m_uw = 1280, m_uh = 720;
};

} // namespace TheWarden
