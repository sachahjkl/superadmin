#pragma once

#include <raylib.h>
#include <array>
#include <cstdint>

namespace office {

// Standard positions keep the same meaning on controllers with different printed labels.
enum class PadButton : unsigned {
    South, East, West, North, LeftBumper, RightBumper, LeftTrigger, RightTrigger,
    View, Start, LeftStick, RightStick, Up, Down, Left, Right
};
constexpr unsigned padBit(PadButton button) { return 1u << unsigned(button); }

struct PadSample {
    int id = -1;
    Vector2 left{}, right{};
    float lt = 0, rt = 0;
    unsigned buttons = 0;
};
using PadSamples = std::array<PadSample, 4>;

// Stick Y increases downwards. Both triggers range from zero (rest) to one.
PadSamples readGamepads();

struct PadFrame {
    int id = -1;
    Vector2 left{}, right{};
    unsigned buttons = 0, presses = 0, releases = 0;
    bool cancelled = false, used = false;

    bool held(PadButton button) const { return (buttons & padBit(button)) != 0; }
    bool pressed(PadButton button) const { return (presses & padBit(button)) != 0; }
    bool released(PadButton button) const { return (releases & padBit(button)) != 0; }
};

class Gamepad {
public:
    PadFrame update(const PadSamples &samples, bool enabled);
    void reset();
private:
    struct Device {
        int id = -1;
        bool ready = false;
        unsigned buttons = 0;
    };
    std::array<Device, 4> devices{};
    int owner = -1;
    bool active = false;
    bool pendingCancellation = false;
};

} // namespace office
