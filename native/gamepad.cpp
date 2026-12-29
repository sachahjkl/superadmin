#include "gamepad.hpp"

#include <algorithm>
#include <cmath>

namespace office {
namespace {

constexpr unsigned leftTrigger = padBit(PadButton::LeftTrigger);
constexpr unsigned rightTrigger = padBit(PadButton::RightTrigger);
constexpr unsigned digitalButtons = ((padBit(PadButton::Right) << 1) - 1) & ~(leftTrigger | rightTrigger);
constexpr float triggerRest = .15f;
constexpr float triggerRelease = .40f;
constexpr float triggerPress = .55f;

bool finite(const PadSample &sample) {
    return std::isfinite(sample.left.x) && std::isfinite(sample.left.y) &&
           std::isfinite(sample.right.x) && std::isfinite(sample.right.y) &&
           std::isfinite(sample.lt) && std::isfinite(sample.rt);
}

Vector2 conditionStick(Vector2 stick, float deadZone) {
    stick.x = std::clamp(stick.x, -1.0f, 1.0f);
    stick.y = std::clamp(stick.y, -1.0f, 1.0f);
    const float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
    if (length <= deadZone) return {};
    const float travel = (std::min(length, 1.0f) - deadZone) / (1.0f - deadZone);
    const float scale = travel / length;
    return {stick.x * scale, stick.y * scale};
}

bool heldTrigger(float value, unsigned previous, unsigned bit) {
    return (previous & bit) ? value > triggerRelease : value >= triggerPress;
}

bool heldInput(const PadFrame &frame) {
    return frame.buttons || frame.left.x || frame.left.y || frame.right.x || frame.right.y;
}

} // namespace

void Gamepad::reset() {
    devices = {};
    pendingCancellation |= active;
    active = false;
}

PadFrame Gamepad::update(const PadSamples &samples, bool enabled) {
    const auto current = std::find_if(samples.begin(), samples.end(), [this](const PadSample &sample) {
        return sample.id == owner;
    });
    const bool connected = owner >= 0 && current != samples.end();
    const bool lost = owner >= 0 && !connected;
    const bool invalid = connected && !finite(*current);
    if (lost || !enabled || (invalid && active)) reset();
    if (lost) owner = -1;

    PadFrame frame{.id = owner, .cancelled = lost || pendingCancellation};
    pendingCancellation = false;
    if (!enabled) return frame;

    auto next = decltype(devices){};
    PadFrame candidate{};
    bool ownerAtRest = owner < 0 || invalid;
    for (std::size_t slot = 0; slot < samples.size(); ++slot) {
        const auto &raw = samples[slot];
        if (raw.id < 0 || !finite(raw)) continue;
        const auto duplicate = std::find_if(next.begin(), next.end(), [&raw](const Device &device) {
            return device.id == raw.id;
        });
        if (duplicate != next.end()) continue;
        const auto old = std::find_if(devices.begin(), devices.end(), [&raw](const Device &device) {
            return device.id == raw.id;
        });
        const unsigned previous = old == devices.end() ? 0 : old->buttons;
        const float lt = std::clamp(raw.lt, 0.0f, 1.0f);
        const float rt = std::clamp(raw.rt, 0.0f, 1.0f);
        PadFrame input{.id = raw.id, .left = conditionStick(raw.left, .17f),
                      .right = conditionStick(raw.right, .15f), .buttons = raw.buttons & digitalButtons};
        if (heldTrigger(lt, previous, leftTrigger)) input.buttons |= leftTrigger;
        if (heldTrigger(rt, previous, rightTrigger)) input.buttons |= rightTrigger;
        const bool held = heldInput(input);
        const bool neutral = !held && lt <= triggerRest && rt <= triggerRest;
        const bool ready = old != devices.end() && old->ready;
        if (ready) {
            input.presses = input.buttons & ~previous;
            input.releases = previous & ~input.buttons;
            input.used = held || input.releases;
        }
        next[slot] = {.id = raw.id, .ready = neutral || (ready && !input.used)};

        if (raw.id == owner) {
            ownerAtRest = neutral && !input.used;
            if (ready) {
                input.cancelled = frame.cancelled;
                frame = input;
                next[slot].ready = true;
                next[slot].buttons = input.buttons;
            }
        } else if (ready && input.used && candidate.id < 0) {
            candidate = input;
        }
    }

    // A competing input that was ignored must return to neutral before it can take ownership.
    if (ownerAtRest && !frame.cancelled && candidate.id >= 0) {
        const bool changed = owner >= 0;
        owner = candidate.id;
        if (changed) {
            // The input that changed owners cannot move, shoot or activate a menu item.
            devices = next;
            active = false;
            return {.id = owner, .cancelled = true};
        }
        frame = candidate;
        for (auto &device : next) {
            if (device.id == owner) {
                device.ready = true;
                device.buttons = frame.buttons;
                break;
            }
        }
    }
    devices = next;
    active = heldInput(frame);
    return frame;
}

#if defined(__ANDROID__)
PadSamples readGamepads() { return {}; }
#elif !defined(__EMSCRIPTEN__)
PadSamples readGamepads() {
    constexpr std::array mapping{
        GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
        GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP,
        GAMEPAD_BUTTON_LEFT_TRIGGER_1, GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
        GAMEPAD_BUTTON_UNKNOWN, GAMEPAD_BUTTON_UNKNOWN,
        GAMEPAD_BUTTON_MIDDLE_LEFT, GAMEPAD_BUTTON_MIDDLE_RIGHT,
        GAMEPAD_BUTTON_LEFT_THUMB, GAMEPAD_BUTTON_RIGHT_THUMB,
        GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
        GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
    };
    PadSamples samples{};
    for (int id = 0; id < static_cast<int>(samples.size()); ++id) {
        if (!IsGamepadAvailable(id)) continue;
        // Raylib's GLFW disconnect callback clears the name before availability catches up.
        const char *name = GetGamepadName(id);
        if (!name || !*name) continue;
        auto &sample = samples[id];
        sample.id = id;
        sample.left = {GetGamepadAxisMovement(id, GAMEPAD_AXIS_LEFT_X), GetGamepadAxisMovement(id, GAMEPAD_AXIS_LEFT_Y)};
        sample.right = {GetGamepadAxisMovement(id, GAMEPAD_AXIS_RIGHT_X), GetGamepadAxisMovement(id, GAMEPAD_AXIS_RIGHT_Y)};
        // GLFW reports trigger rest at -1 and full pressure at 1.
        sample.lt = (GetGamepadAxisMovement(id, GAMEPAD_AXIS_LEFT_TRIGGER) + 1.0f) * .5f;
        sample.rt = (GetGamepadAxisMovement(id, GAMEPAD_AXIS_RIGHT_TRIGGER) + 1.0f) * .5f;
        for (unsigned index = 0; index < mapping.size(); ++index) {
            if (mapping[index] != GAMEPAD_BUTTON_UNKNOWN && IsGamepadButtonDown(id, mapping[index])) {
                sample.buttons |= padBit(PadButton(index));
            }
        }
    }
    return samples;
}
#endif

} // namespace office
