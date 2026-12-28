#pragma once

#include <raylib.h>
#include <array>
#include <span>

namespace office {

enum class Tool;
struct Type;

enum class TouchAction {
    Dispatch, Tools, Settings, Back, Noclip, Watch, Jump, Crouch, Use, Inspect, Attention,
    Pickup, Primary, Secondary, DoorTarget, Rotate, ReachNear, ReachFar, Camera, Recall, Count
};

inline constexpr auto touchActionCount = static_cast<unsigned>(TouchAction::Count);

struct TouchPoint {
    int id;
    Vector2 position;
};

struct TouchContext {
    Tool tool{};
    bool lifting = false;
    bool flying = false;
    bool watching = false;
    bool notePrepared = false;
    bool doorTarget = false;
    bool attention = false;
    bool thirdPerson=false, approved=false;
};

// Keep contextual actions bound to the target shown when the finger landed.
struct TouchTarget {
    int object = -1;
    int person = -1;
    bool use = false;
    bool pickup = false;
    bool recall = false;
    bool deliver = false;
    bool sit=false, revive=false;
    bool command=false;
    int assignment=-1;
    bool operator==(const TouchTarget &) const = default;
};

struct TouchButton {
    Vector2 centre{};
    float radius = 0;
};

struct TouchLayout {
    float scale = 0;
    Rectangle movement{};
    std::array<TouchButton, touchActionCount> buttons{};
    const TouchButton &button(TouchAction action) const { return buttons[static_cast<unsigned>(action)]; }
};

// Coordinates use raylib screen space, independent of the 3D render scale.
TouchLayout touchLayout(Vector2 screen, const TouchContext &context, TouchTarget target = {});

struct TouchButtonState {
    bool held = false;
    // Hold actions press on touch-down. Tap actions press on a clean release.
    bool pressed = false;
    bool released = false;
};

struct TouchFrame {
    Vector2 move{}; // Right and forward in [-1, 1].
    Vector2 look{}, rotation{}; // Right and down deltas at a reference height of 720.
    bool sprint = false;
    bool cancelled = false;
    // Station indices remain stable until the floor changes and cancels all touches.
    int noteRecipient = -1;
    // The last look delta can change the target on the release frame.
    TouchTarget actionTarget{};
    std::array<TouchButtonState, touchActionCount> buttons{};

    bool held(TouchAction action) const { return buttons[static_cast<unsigned>(action)].held; }
    bool pressed(TouchAction action) const { return buttons[static_cast<unsigned>(action)].pressed; }
    bool released(TouchAction action) const { return buttons[static_cast<unsigned>(action)].released; }
    bool matchesNoteTarget(int person) const { return pressed(TouchAction::Primary) && noteRecipient==person; }
};

class TouchControls {
public:
    // Sample once per frame. Mark menus, focus loss and cancelled input as inactive.
    TouchFrame update(Vector2 screen, const TouchContext &context, std::span<const TouchPoint> points, bool active = true);
    TouchFrame poll(const TouchContext &context, bool active = true);
    // The next update waits for an empty sample before accepting new fingers.
    void cancel();
    void setTarget(TouchTarget target);
    void draw(const Type &type) const;

private:
    enum class Role { Ignore, Move, Look, Button };
    struct Finger {
        int id = -1;
        Role role = Role::Ignore;
        TouchAction action = TouchAction::Count;
        Vector2 start{}, last{};
        bool dragged = false;
    };

    static constexpr int maxFingers = 16;
    std::array<Finger, maxFingers> fingers{};
    TouchLayout layout{};
    TouchContext context{};
    TouchTarget target{};
    TouchFrame frame{};
    Vector2 screen{}, stickCentre{}, stickOffset{};
    bool blocked = false;
    bool visible = false;

    void start(Finger &finger, const TouchPoint &point, bool watching);
    void drag(Finger &finger, Vector2 position);
    void finish(Finger &finger);
};

} // namespace office
