#include "gamepad.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <utility>

namespace {

using namespace office;

void checkQuiet(PadFrame frame, int id = -1, bool cancelled = false) {
    assert(frame.id == id && frame.cancelled == cancelled && !frame.used);
    assert(!frame.buttons && !frame.presses && !frame.releases);
    assert(!frame.left.x && !frame.left.y && !frame.right.x && !frame.right.y);
}

void buttonsAndReconnect() {
    Gamepad pad;
    PadSamples samples{{{.id = 32, .buttons = padBit(PadButton::South)}}};
    auto &sample = samples[0];
    checkQuiet(pad.update(samples, true));
    sample.buttons = 0;
    checkQuiet(pad.update(samples, true));
    for (unsigned index = 0; index <= unsigned(PadButton::Right); ++index) {
        const auto button = PadButton(index);
        const unsigned bit = padBit(button);
        if (button == PadButton::LeftTrigger || button == PadButton::RightTrigger) continue;
        sample.buttons = bit;
        auto frame = pad.update(samples, true);
        assert(frame.id == 32 && frame.used && frame.buttons == bit && frame.presses == bit && !frame.releases);
        frame = pad.update(samples, true);
        assert(frame.held(button) && !frame.presses && !frame.releases);
        sample.buttons = 0;
        frame = pad.update(samples, true);
        assert(frame.id == 32 && frame.used && frame.released(button) && !frame.buttons && !frame.presses);
        checkQuiet(pad.update(samples, true), 32);
    }

    sample.buttons = padBit(PadButton::LeftBumper);
    assert(pad.update(samples, true).pressed(PadButton::LeftBumper));
    sample = {};
    checkQuiet(pad.update(samples, true), -1, true);
    sample = {.id = 32, .rt = 1};
    checkQuiet(pad.update(samples, true));
    sample.rt = .3f;
    checkQuiet(pad.update(samples, true));
    sample.rt = 0;
    checkQuiet(pad.update(samples, true));
    sample.rt = 1;
    assert(pad.update(samples, true).pressed(PadButton::RightTrigger));
}

void sticksAndTriggers() {
    Gamepad pad;
    PadSamples samples{{{.id = 7}}};
    auto &sample = samples[0];
    sample.left = {.11f, .11f};
    sample.right = {.10f, -.10f};
    checkQuiet(pad.update(samples, true));
    sample.left = {.14f, -.14f};
    auto frame = pad.update(samples, true);
    assert(frame.id == 7 && frame.used && !frame.presses && !frame.releases);
    assert(frame.left.x > 0 && frame.left.x < .05f && frame.left.y == -frame.left.x);
    assert(!frame.right.x && !frame.right.y);
    sample.left = {-.585f, 0};
    sample.right = {1, 1};
    frame = pad.update(samples, true);
    assert(std::abs(frame.left.x + .5f) < .0001f);
    assert(std::abs(std::hypot(frame.right.x, frame.right.y) - 1) < .0001f);
    sample.left = {};
    sample.right = {};
    sample.buttons = padBit(PadButton::RightTrigger) | (1u << 25);
    checkQuiet(pad.update(samples, true), 7);

    sample.rt = .54f;
    checkQuiet(pad.update(samples, true), 7);
    sample.rt = .55f;
    frame = pad.update(samples, true);
    assert(frame.pressed(PadButton::RightTrigger) && !frame.held(PadButton::LeftTrigger));
    sample.rt = .45f;
    sample.lt = 1;
    frame = pad.update(samples, true);
    assert(frame.pressed(PadButton::LeftTrigger) && !frame.pressed(PadButton::RightTrigger));
    assert(frame.held(PadButton::RightTrigger));
    sample.rt = .40f;
    frame = pad.update(samples, true);
    assert(frame.released(PadButton::RightTrigger) && frame.held(PadButton::LeftTrigger));
    sample.rt = .52f;
    frame = pad.update(samples, true);
    assert(!frame.held(PadButton::RightTrigger) && !frame.presses && !frame.releases);
    sample.rt = 1;
    assert(pad.update(samples, true).pressed(PadButton::RightTrigger));
}

void ownership() {
    Gamepad pad;
    PadSamples samples{{{.id = 9}, {.id = 87}, {.id = 12}}};
    checkQuiet(pad.update(samples, true));
    samples[0].right = {1, 0};
    auto frame = pad.update(samples, true);
    assert(frame.id == 9 && frame.right.x == 1);
    samples[1].rt = 1;
    samples[2] = {};
    std::swap(samples[0], samples[1]);
    frame = pad.update(samples, true);
    assert(frame.id == 9 && frame.right.x == 1 && !frame.buttons && !frame.cancelled);

    samples[1].right = {};
    checkQuiet(pad.update(samples, true), 9);
    samples[0].rt = .45f;
    checkQuiet(pad.update(samples, true), 9);
    samples[0].rt = 1;
    checkQuiet(pad.update(samples, true), 9);
    samples[0].rt = 0;
    checkQuiet(pad.update(samples, true), 9);
    samples[0].rt = .25f;
    checkQuiet(pad.update(samples, true), 9);
    samples[0].rt = 1;
    samples[0].left = {0, 1};
    checkQuiet(pad.update(samples, true), 87, true);
    checkQuiet(pad.update(samples, true), 87);
    samples[0].left = {};
    checkQuiet(pad.update(samples, true), 87);
    samples[0].rt = 0;
    checkQuiet(pad.update(samples, true), 87);
    samples[0].rt = 1;
    frame = pad.update(samples, true);
    assert(frame.id == 87 && frame.pressed(PadButton::RightTrigger) && !frame.right.x);

    samples[2] = {.id = 12};
    assert(pad.update(samples, true).held(PadButton::RightTrigger));
    samples[0].rt = 0;
    samples[2].buttons = padBit(PadButton::South);
    frame = pad.update(samples, true);
    assert(frame.id == 87 && frame.released(PadButton::RightTrigger) && !frame.buttons);
    checkQuiet(pad.update(samples, true), 87);
    samples[2].buttons = 0;
    checkQuiet(pad.update(samples, true), 87);
    samples[2].buttons = padBit(PadButton::South);
    checkQuiet(pad.update(samples, true), 12, true);
    checkQuiet(pad.update(samples, true), 12);
    samples[2].buttons = 0;
    checkQuiet(pad.update(samples, true), 12);
    samples[2].buttons = padBit(PadButton::South);
    frame = pad.update(samples, true);
    assert(frame.id == 12 && frame.pressed(PadButton::South));
    samples[2] = {};
    samples[1].rt = 1;
    checkQuiet(pad.update(samples, true), -1, true);
    checkQuiet(pad.update(samples, true));
    samples[1].rt = 0;
    checkQuiet(pad.update(samples, true));
    samples[1].rt = 1;
    frame = pad.update(samples, true);
    assert(frame.id == 9 && frame.pressed(PadButton::RightTrigger));
}

void cancellationAndBounds() {
    Gamepad pad;
    PadSamples samples{{{.id = 5}}};
    auto &sample = samples[0];
    checkQuiet(pad.update(samples, true));
    sample.rt = 1;
    assert(pad.update(samples, true).pressed(PadButton::RightTrigger));
    checkQuiet(pad.update(samples, false), 5, true);
    checkQuiet(pad.update(samples, false), 5);
    checkQuiet(pad.update(samples, true), 5);
    sample.rt = 0;
    checkQuiet(pad.update(samples, true), 5);
    sample.buttons = padBit(PadButton::LeftBumper);
    assert(pad.update(samples, true).pressed(PadButton::LeftBumper));
    pad.reset();
    pad.reset();
    checkQuiet(pad.update(samples, true), 5, true);
    sample.buttons = 0;
    checkQuiet(pad.update(samples, true), 5);
    sample.buttons = padBit(PadButton::LeftBumper);
    assert(pad.update(samples, true).pressed(PadButton::LeftBumper));
    sample.buttons = 0;
    sample.left.x = std::numeric_limits<float>::quiet_NaN();
    checkQuiet(pad.update(samples, true), 5, true);
    sample.left.x = std::numeric_limits<float>::infinity();
    checkQuiet(pad.update(samples, true), 5);
    sample.left = {};
    sample.lt = -3;
    checkQuiet(pad.update(samples, true), 5);
    sample.left = {std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    sample.rt = 20;
    const auto frame = pad.update(samples, true);
    assert(frame.id == 5 && frame.used && frame.pressed(PadButton::RightTrigger));
    assert(frame.left.x > 0 && frame.left.y == -frame.left.x);
    assert(std::abs(std::hypot(frame.left.x, frame.left.y) - 1) < .0001f);
}

#if defined(GAMEPAD_TEST_RAYLIB_STUBS)
int selectedButton = GAMEPAD_BUTTON_UNKNOWN;
unsigned availableCalls = 0, nameCalls = 0, axisCalls = 0, buttonCalls = 0;
float trigger = -1;

void desktopMapping() {
    constexpr int mapping[] = {
        GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
        GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP,
        GAMEPAD_BUTTON_LEFT_TRIGGER_1, GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
        GAMEPAD_BUTTON_LEFT_TRIGGER_2, GAMEPAD_BUTTON_RIGHT_TRIGGER_2,
        GAMEPAD_BUTTON_MIDDLE_LEFT, GAMEPAD_BUTTON_MIDDLE_RIGHT,
        GAMEPAD_BUTTON_LEFT_THUMB, GAMEPAD_BUTTON_RIGHT_THUMB,
        GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
        GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
    };
    for (unsigned index = 0; index <= unsigned(PadButton::Right); ++index) {
        selectedButton = mapping[index];
        availableCalls = nameCalls = axisCalls = buttonCalls = 0;
        const auto button = PadButton(index);
        const unsigned expected = button == PadButton::LeftTrigger || button == PadButton::RightTrigger
            ? 0 : padBit(button);
        const auto samples = readGamepads();
        assert(samples[0].id == -1 && samples[1].id == -1 && samples[2].id == -1);
        assert(samples[3].id == 3 && samples[3].buttons == expected);
        assert(samples[3].left.x == .25f && samples[3].left.y == -.5f);
        assert(samples[3].right.x == -.75f && samples[3].right.y == 1);
        assert(!samples[3].lt && samples[3].rt == 1);
        assert(availableCalls == 4 && nameCalls == 2 && axisCalls == 6 && buttonCalls == 14);
    }
    trigger = 0;
    assert(readGamepads()[3].lt == .5f);
    trigger = 1;
    assert(readGamepads()[3].lt == 1);
}
#endif

} // namespace

#if defined(GAMEPAD_TEST_RAYLIB_STUBS)
bool IsGamepadAvailable(int id) {
    ++availableCalls;
    return id == 1 || id == 3;
}

const char *GetGamepadName(int id) {
    ++nameCalls;
    return id == 3 ? "Mapped gamepad" : "";
}

float GetGamepadAxisMovement(int id, int axis) {
    assert(id == 3 && axis >= 0 && axis < 6);
    ++axisCalls;
    const float axes[] = {.25f, -.5f, -.75f, 1, trigger, 1};
    return axes[axis];
}

bool IsGamepadButtonDown(int id, int button) {
    assert(id == 3);
    ++buttonCalls;
    return selectedButton == button;
}
#endif

int main() {
    buttonsAndReconnect();
    sticksAndTriggers();
    ownership();
    cancellationAndBounds();
#if defined(GAMEPAD_TEST_RAYLIB_STUBS)
    desktopMapping();
#elif defined(__ANDROID__)
    for (const auto &sample : readGamepads()) assert(sample.id == -1 && !sample.buttons);
#endif
}
