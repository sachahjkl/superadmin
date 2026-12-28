#pragma once

#include "touch.hpp"
#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace office::device {

struct Mouse {
    Vector2 delta{};
    float wheel = 0;
    bool left = false, right = false, pressed = false, alternate = false;
    bool released = false, middle = false, back = false;
};

#if defined(__ANDROID__)
void desktopMouse(bool capture);
void windowReady(bool connect);
void enterTraining();
#endif
const Mouse &mouse();
void beginFrame();
std::span<const TouchPoint> touches();
bool cancelled();
bool backPressed();
using DraftCheck = std::function<bool()>;
void edit(const std::string &key, const std::string &text, const std::string &hint, bool multiline, size_t limit,
          DraftCheck current);
std::optional<std::string> takeEdit(const std::string &key);
void cancelEdit();
void copy(const std::string &text);

namespace detail {

class TouchQueue {
    struct Sample {
        std::array<TouchPoint,16> points{};
        size_t count = 0;
        bool motion = false;
    };
    std::array<Sample,32> queue{};
    Sample current{};
    size_t first = 0, count = 0;

public:
    // Preserve a whole tap between frames. Only adjacent moves can replace each other.
    bool push(std::span<const TouchPoint> points,bool motion) {
        if (points.size()>current.points.size()) return false;
        if (motion) {
            auto &last=count ? queue[(first+count-1)%queue.size()] : current;
            auto previous=std::span(last.points).first(last.count);
            // A stationary lift needs no extra frame before the release.
            if (std::ranges::equal(points,previous,[](const TouchPoint &a,const TouchPoint &b) {
                return a.id==b.id && a.position.x==b.position.x && a.position.y==b.position.y;
            })) return true;
            if (count && last.motion && points.size()==last.count) {
                for (auto point:points) {
                    auto old=std::ranges::find(previous,point.id,&TouchPoint::id);
                    if (old==previous.end()) return false;
                    old->low={std::min(old->low.x,point.position.x),std::min(old->low.y,point.position.y)};
                    old->high={std::max(old->high.x,point.position.x),std::max(old->high.y,point.position.y)};
                    old->position=point.position;
                }
                return true;
            }
        }
        if (count==queue.size()) return false;
        auto &sample=queue[(first+count++)%queue.size()];
        sample.motion=motion;
        sample.count=points.size();
        std::copy(points.begin(),points.end(),sample.points.begin());
        return true;
    }
    void clear() { first=count=current.count=0; }
    void beginFrame() {
        if (!count) return;
        current=queue[first];
        first=(first+1)%queue.size();
        --count;
    }
    std::span<const TouchPoint> points() const { return {current.points.data(),current.count}; }
};

class MouseInput {
    Mouse pending{};
    unsigned held = 0;
    int finger = -1;
    Vector2 previous{};
    bool waitForLift = true;

public:
    static constexpr unsigned primary = 1, secondary = 2, tertiary = 4, side = 8;
    Mouse frame{};

    void buttons(unsigned down, bool press) {
        // Android reports DOWN and BUTTON_PRESS for the same click. Ignore orphan releases.
        const unsigned added = press ? down & ~held : 0;
        pending.pressed |= (added & primary) != 0;
        pending.alternate |= (added & secondary) != 0;
        pending.middle |= (added & tertiary) != 0;
        pending.back |= (added & side) != 0;
        pending.released |= (held & ~down & primary) != 0;
        held = (held & down) | added;
    }

    void move(float x, float y) {
        pending.delta.x += x;
        pending.delta.y += y;
    }

    void scroll(float amount) { pending.wheel += amount; }

    void beginFrame() {
        frame = std::exchange(pending, {});
        frame.left = (held & primary) != 0;
        frame.right = (held & secondary) != 0;
    }

    void look(std::span<const TouchPoint> points) {
        if (points.empty()) {
            waitForLift = false;
            finger = -1;
        } else if (points.size() != 1 || (finger >= 0 && finger != points.front().id)) {
            waitForLift = true;
        } else if (!waitForLift) {
            const auto &point = points.front();
            if (finger == point.id) {
                frame.delta.x += point.position.x - previous.x;
                frame.delta.y += point.position.y - previous.y;
            }
            previous = point.position;
            finger = point.id;
        }
    }
};

} // namespace detail

} // namespace office::device
