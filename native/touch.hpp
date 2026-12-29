#pragma once

#include <raylib.h>
#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace office {

enum class Tool;
struct Type;
struct Entity;
struct PropState;
struct Person;

enum class TouchAction {
    Dispatch, Tools, Settings, Back, Noclip, Watch, Jump, Crouch, Use, Inspect, Attention,
    Pickup, Primary, Secondary, DoorTarget, Rotate, ReachNear, ReachFar, Camera, Recall, Arrange,
    LabelMode, ClearPortals, Count
};

inline constexpr auto touchActionCount = static_cast<unsigned>(TouchAction::Count);

struct TouchPoint {
    int id;
    Vector2 position{};
    // Keep excursions that a coalesced move back to the press would hide.
    Vector2 low=position, high=position;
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
    bool throne=false, pushing=false;
    bool portalMode=false, hasPortals=false;
};

// Only local actions and opening a menu are valid prompt shortcuts.
enum class PromptAction { None, Use, Pickup, Inspect, Coffee, Stamp, Recall, ChooseDoor, PlaceDoor, RemoveDoor, Ring };

struct TouchPrompt {
    PromptAction action = PromptAction::None;
    std::string label;
    bool operator==(const TouchPrompt &) const = default;
};

inline constexpr unsigned maxPrompts=4;

struct TargetLabel {
    std::string name, detail, duty;
    bool operator==(const TargetLabel &) const = default;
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
    bool command=false, bell=false, pushing=false;
    int assignment=-1;
    std::string floor, server, session, destination;
    std::uint64_t ticket=0, experiment=0;
    std::int64_t epoch=0, run=0;
    bool online=false, switched=false, approved=false;
    Tool tool{};
    int seat=-1;
    std::array<int,3> wall{};
    TargetLabel identity{};
    std::array<TouchPrompt,maxPrompts> prompts{};
    unsigned count=0;
    void add(PromptAction action,std::string label);
    void addObject(const Entity &item,const PropState &prop,const Person *subject,bool nearby);
    bool operator==(const TouchTarget &) const = default;
};

struct TouchButton {
    Vector2 centre{};
    float radius = 0;
};

struct TouchLayout {
    float scale = 0;
    Rectangle movement{};
    Rectangle identity{};
    std::array<Rectangle,maxPrompts> prompts{};
    std::array<TouchButton, touchActionCount> buttons{};
    const TouchButton &button(TouchAction action) const { return buttons[static_cast<unsigned>(action)]; }
};

// Coordinates use raylib screen space, independent of the 3D render scale.
TouchLayout touchLayout(Vector2 screen, const TouchContext &context, const TouchTarget &target = {});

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
    PromptAction prompt=PromptAction::None;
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
    void setTarget(const TouchTarget &target);
    void draw(const Type &type) const;
    void drawPrompts(const Type &type) const;

private:
    enum class Role { Ignore, Move, Look, Button, Prompt };
    struct Finger {
        int id = -1;
        Role role = Role::Ignore;
        TouchAction action = TouchAction::Count;
        Vector2 start{}, last{};
        bool dragged = false;
        unsigned prompt=0;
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
    void drag(Finger &finger, const TouchPoint &point);
    void finish(Finger &finger);
};

} // namespace office
