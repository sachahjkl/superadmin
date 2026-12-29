#pragma once

#include "../gamepad.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace office::menus {

enum class PadDirection { None, Up, Down, Left, Right };
enum class PadControl { Button, Slider, Scroll, List };

class MenuPad {
    struct Key {
        std::string id, identity;
        bool operator==(const Key &) const = default;
    };
    struct Control {
        Rectangle bounds;
        Key key;
        PadControl kind;
    };
    std::vector<Control> previous, current;
    Key focus, activation, scrollTarget;
    PadDirection heldDirection = PadDirection::None;
    float repeat = 0, scrollRemainder = 0;
    int rows = 0, shoulder = 0, owner = -1;
    bool blocked = true, visible = false, southHeld = false;

    static Vector2 center(Rectangle bounds) {
        return {bounds.x + bounds.width * .5f, bounds.y + bounds.height * .5f};
    }

    static float distance(Vector2 point, Rectangle bounds) {
        const float dx = point.x - std::clamp(point.x, bounds.x, bounds.x + bounds.width);
        const float dy = point.y - std::clamp(point.y, bounds.y, bounds.y + bounds.height);
        return dx * dx + dy * dy;
    }

    static PadDirection direction(const PadFrame &pad, PadDirection prior) {
        const int x = int(pad.held(PadButton::Right)) - int(pad.held(PadButton::Left));
        const int y = int(pad.held(PadButton::Down)) - int(pad.held(PadButton::Up));
        if (x || y) {
            if (y && x && (prior == PadDirection::Left || prior == PadDirection::Right))
                return x < 0 ? PadDirection::Left : PadDirection::Right;
            if (y) return y < 0 ? PadDirection::Up : PadDirection::Down;
            return x < 0 ? PadDirection::Left : PadDirection::Right;
        }
        const auto [left, down] = pad.left;
        const float horizontal = std::abs(left), vertical = std::abs(down);
        if (prior == PadDirection::Left && left <= -.35f && vertical < horizontal + .12f) return prior;
        if (prior == PadDirection::Right && left >= .35f && vertical < horizontal + .12f) return prior;
        if (prior == PadDirection::Up && down <= -.35f && horizontal < vertical + .12f) return prior;
        if (prior == PadDirection::Down && down >= .35f && horizontal < vertical + .12f) return prior;
        if (std::max(horizontal, vertical) < .55f) return PadDirection::None;
        if (horizontal > vertical) return left < 0 ? PadDirection::Left : PadDirection::Right;
        return down < 0 ? PadDirection::Up : PadDirection::Down;
    }

    const Control *focused(const std::vector<Control> &controls) const {
        const auto found = std::ranges::find(controls, focus, &Control::key);
        return found == controls.end() ? nullptr : &*found;
    }

    void choose(const std::vector<Control> &controls, const Control *origin = nullptr) {
        const Control *best = nullptr;
        float score = std::numeric_limits<float>::max();
        for (const auto &control : controls) {
            if (control.kind == PadControl::List) continue;
            const auto point = center(control.bounds);
            const float candidate = origin ? distance(point, origin->bounds) : control.bounds.y;
            if (candidate < score) {
                best = &control;
                score = candidate;
            }
        }
        focus = best ? best->key : Key{};
    }

    void move(PadDirection move, const Control &origin) {
        const bool horizontal = move == PadDirection::Left || move == PadDirection::Right;
        const float sign = move == PadDirection::Left || move == PadDirection::Up ? -1.f : 1.f;
        const auto from = center(origin.bounds);
        const Control *best = nullptr;
        float score = std::numeric_limits<float>::max();
        bool sameLane = false;
        for (const auto &control : previous) {
            if (&control == &origin || control.kind == PadControl::List) continue;
            const auto to = center(control.bounds);
            const float forward = sign * (horizontal ? to.x - from.x : to.y - from.y);
            if (forward < 1.f) continue;
            const float cross = std::abs(horizontal ? to.y - from.y : to.x - from.x);
            const float half = (horizontal ? control.bounds.height : control.bounds.width) * .5f;
            const bool aligned = cross < half;
            const float candidate = forward + 3.f * std::max(0.f, cross - half) + .25f * cross;
            if ((aligned && !sameLane) || (aligned == sameLane && candidate < score)) {
                best = &control;
                score = candidate;
                sameLane = aligned;
            }
        }
        if (best) focus = best->key;
    }

    void prepareScroll(float stick, float dt) {
        if (std::abs(stick) < .2f && !shoulder) {
            scrollRemainder = 0;
            return;
        }
        const auto *selected = focused(previous);
        if (selected && selected->kind == PadControl::Slider) {
            if (std::abs(stick) < .2f) return;
        }
        const Control *best = nullptr;
        float score = std::numeric_limits<float>::max();
        for (const auto &control : previous) {
            if (control.kind != PadControl::Scroll && control.kind != PadControl::List) continue;
            const float candidate = selected ? distance(center(selected->bounds), control.bounds) : 0;
            if (candidate < score) {
                score = candidate;
                best = &control;
            }
        }
        if (!best) return;
        if (scrollTarget != best->key || scrollRemainder * stick < 0) scrollRemainder = 0;
        scrollTarget = best->key;
        scrollRemainder += stick * dt * 18.f;
        rows = int(scrollRemainder);
        scrollRemainder -= rows;
    }

public:
    enum class Exit { None, Back, Close };

    void cancel() {
        forget();
        visible = false;
        blocked = true;
        southHeld = false;
        owner = -1;
    }

    void forget() {
        previous.clear();
        current.clear();
        focus = activation = scrollTarget = {};
        heldDirection = PadDirection::None;
        repeat = scrollRemainder = 0;
        rows = shoulder = 0;
    }

    void usePointerOrKeyboard() {
        visible = false;
        cancelPress();
        rows = shoulder = 0;
    }

    void cancelPress() { activation = {}; }

    Exit begin(const PadFrame &pad, float seconds) {
        if (pad.cancelled || (owner >= 0 && pad.id != owner)) cancel();
        else owner = pad.id;
        current.clear();
        activation = {};
        shoulder = rows = 0;
        if (pad.cancelled) return Exit::None;
        const auto next = direction(pad, heldDirection);
        const bool south = pad.held(PadButton::South);
        const bool select = pad.pressed(PadButton::South) && !southHeld;
        southHeld = south;
        if (blocked) {
            constexpr unsigned buttons = padBit(PadButton::South) | padBit(PadButton::East) |
                padBit(PadButton::Start) | padBit(PadButton::LeftBumper) | padBit(PadButton::RightBumper);
            blocked = ((pad.buttons | pad.presses) & buttons) || next != PadDirection::None ||
                std::abs(pad.right.y) >= .2f;
            return Exit::None;
        }
        if (pad.pressed(PadButton::Start)) return Exit::Close;
        if (pad.pressed(PadButton::East)) return Exit::Back;

        const float dt = std::clamp(seconds, 0.f, .05f);
        bool step = next != heldDirection;
        if (step) repeat = .36f;
        else if (next != PadDirection::None) {
            repeat -= dt;
            step = repeat <= 0;
            if (step) repeat += .105f;
        }
        heldDirection = next;
        if (next == PadDirection::None)
            shoulder = int(pad.pressed(PadButton::RightBumper)) - int(pad.pressed(PadButton::LeftBumper));
        const bool scroll = std::abs(pad.right.y) >= .2f;
        const auto *before = visible ? focused(previous) : nullptr;
        if (select || next != PadDirection::None || scroll || shoulder) {
            visible = true;
            if (!before) choose(previous);
            else if (step && next != PadDirection::None) move(next, *before);
        }
        // The press belongs to a control that was already focused on screen.
        if (select && before && next == PadDirection::None && !scroll && !shoulder)
            activation = before->key;
        prepareScroll(scroll ? pad.right.y : 0.f, dt);
        return Exit::None;
    }

    bool control(Rectangle bounds, std::string_view id, std::string_view identity, PadControl kind,
                 bool selectable) {
        if (id.empty() || bounds.width <= 0 || bounds.height <= 0) return false;
        auto &control = current.emplace_back(Control{bounds, {std::string(id), std::string(identity)}, kind});
        if (!selectable || control.key != activation) return false;
        activation = {};
        return true;
    }

    int adjustment(std::string_view id) const {
        const auto *selected = focused(previous);
        return visible && selected && selected->kind == PadControl::Slider && selected->key.id == id ? shoulder : 0;
    }

    int page() const { return shoulder; }
    bool active() const { return visible; }

    int scroll(std::string_view id, int pageSize) const {
        if (id.empty() || id != scrollTarget.id) return 0;
        const auto *selected = focused(previous);
        return rows + ((!selected || selected->kind != PadControl::Slider) ? shoulder * pageSize : 0);
    }

    const Rectangle *finish() {
        if (visible && !focused(current)) choose(current, focused(previous));
        previous.swap(current);
        const auto *selected = visible ? focused(previous) : nullptr;
        return selected ? &selected->bounds : nullptr;
    }
};

} // namespace office::menus
