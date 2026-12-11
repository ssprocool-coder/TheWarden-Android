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
    INTERACT, CROUCH, SPRINT, INVENTORY, PAUSE, COUNT
};

class InputManager {
public:
    static InputManager& get();

    void onTouchDown(int id, float x, float y);
    void onTouchMove(int id, float x, float y);
    void onTouchUp  (int id, float x, float y);
    void update(float dt);

    // Joystick (left side)
    vec2 getJoystick()    const { return m_joystick; }
    bool isMoving()       const { return m_joystick.length() > 0.05f; }

    // Camera swipe (right side)
    vec2 getCameraSwipe() const { return m_cameraSwipe; }

    bool isButtonPressed(Button b) const;
    bool isButtonJustPressed(Button b) const;

    void setScreenSize(int w, int h);

    // Joystick center (normalized 0-1)
    vec2 joystickCenter{ 0.18f, 0.78f };
    float joystickRadius = 0.10f;  // fraction of screen width

private:
    InputManager() = default;

    int   m_width = 1080, m_height = 1920;
    vec2  m_joystick;
    int   m_joystickTouchId = -1;
    vec2  m_joystickBase;

    vec2  m_cameraSwipe;
    int   m_cameraTouchId = -1;
    vec2  m_cameraPrev;

    std::array<TouchPoint, MAX_TOUCHES> m_touches;
    std::array<bool, (int)Button::COUNT> m_btnState{};
    std::array<bool, (int)Button::COUNT> m_btnPrev{};

    struct ButtonRegion {
        float x, y, w, h; // normalized
        Button id;
    };
    static constexpr int NUM_BUTTONS = 5;
    ButtonRegion m_btnRegions[NUM_BUTTONS] = {
        {0.72f, 0.68f, 0.12f, 0.07f, Button::INTERACT},
        {0.72f, 0.77f, 0.12f, 0.07f, Button::CROUCH},
        {0.84f, 0.68f, 0.12f, 0.07f, Button::SPRINT},
        {0.84f, 0.77f, 0.12f, 0.07f, Button::INVENTORY},
        {0.84f, 0.04f, 0.12f, 0.07f, Button::PAUSE},
    };

    TouchPoint* findTouch(int id);
    void        releaseTouch(int id);
};

} // namespace TheWarden
