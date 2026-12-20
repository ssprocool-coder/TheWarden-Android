#pragma once
#include "Math.h"
#include <array>
#include <functional>

namespace TheWarden {

constexpr int MAX_TOUCHES = 5;

struct TouchPoint {
    int   id      = -1;
    float x       = 0, y = 0;
    float startX  = 0, startY = 0;
    bool  active  = false;
};

enum class Button {
    INTERACT, CROUCH, SPRINT, INVENTORY, PAUSE, JUMP, COUNT
};

class InputManager {
public:
    static InputManager& get();

    void onTouchDown(int id, float x, float y);
    void onTouchMove(int id, float x, float y);
    void onTouchUp  (int id, float x, float y);
    void update(float dt);      // (kept for API compatibility; does nothing)
    void endFrame();            // call once at the END of each game update: clears per-frame deltas

    // Joystick (left side)
    vec2 getJoystick()    const { return m_joystick; }
    bool isMoving()       const { return m_joystick.length() > 0.05f; }

    // Camera swipe (right side)
    vec2 getCameraSwipe() const { return m_cameraSwipe; }

    bool isButtonPressed(Button b) const;
    bool isButtonJustPressed(Button b) const;

    void setScreenSize(int w, int h);

    // ── Touch layout (landscape-first, in UI units: 1 unit = min(W,H)/720 px) ─
    struct URect { float x, y, w, h; };
    struct TouchLayout {
        URect btn[(int)Button::COUNT];   // button rectangles, anchored to the screen corners
        vec2  joyCenter;                 // resting position of the on-screen stick
        float joyRadius;                 // stick travel radius
        float lookMinX;                  // look-swipe area starts here (right part of the screen)
        float dw, dh;                    // screen size in UI units
    };
    const TouchLayout& layout() const { return m_layout; }
    float unit() const { return m_unit; }
    float lookSensitivity = 1.0f;        // user setting (Settings menu)
    vec2  joystickVisual() const { return m_joystickActive ? m_joystickBaseUI : m_layout.joyCenter; }
    bool  joystickActive() const { return m_joystickActive; }
    void  releaseAll();                  // called on pause/focus loss: no stuck buttons
private:
    InputManager() = default;
    void  buildLayout();
    int   m_width = 1920, m_height = 1080;
    float m_unit = 1.5f;
    TouchLayout m_layout{};
    vec2  m_joystick;
    int   m_joystickTouchId = -1;
    bool  m_joystickActive = false;
    vec2  m_joystickBase;       // px
    vec2  m_joystickBaseUI;     // UI units (for drawing)
    vec2  m_cameraSwipe;
    int   m_cameraTouchId = -1;
    vec2  m_cameraPrev;
    std::array<TouchPoint, MAX_TOUCHES> m_touches;
    std::array<bool, (int)Button::COUNT> m_btnState{};
    std::array<bool, (int)Button::COUNT> m_btnPrev{};
    std::array<bool, (int)Button::COUNT> m_btnLatch{};   // pressed at any time since the last frame (short taps)
    int   m_btnTouch[(int)Button::COUNT];   // touch id holding each button (-1 = none)
    TouchPoint* findTouch(int id);
    void        releaseTouch(int id);
};

} // namespace TheWarden
