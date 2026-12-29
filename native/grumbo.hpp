#pragma once

#include "grumbo_model.hpp"

namespace office {

class Audio;
class Effects;
struct Floor;

struct Grumbo {
    int index = -1;
    size_t stop = 0;
    Errand job = Errand::Mop;
    V feet{}, goal{};
    float yaw = 0, look = 0, walk = 0, distance = 0, work = 0, remaining = 0;
    float probe = 0, blocked = 0, stride = 0, swish = 0, laugh = 0, hurry = 0, retort = 0;
    unsigned pranks = 0, completed = 0;
    bool working = false;
    int cartIndex = -1;
    bool pushingCart = false;
    V cartStand{}, cartGoal{};
    float cartTime = 0, stalled = 0, bestRange = 0;
    bool resetPath = false;

    const char *task() const;
    const char *callCart(Floor &floor,int object);
    void cancelCart();
    const char *tease(Floor &floor, V eye, Effects &effects, Audio &audio);
    void start(Floor &floor, const std::array<V,BoneCount> &sizes);
    void update(Floor &floor, V eye, float time, float dt, int held, Effects &effects, Audio &audio);
};

} // namespace office
