#include "chase.hpp"

namespace office {

std::optional<Pose> Chase::view(const Physics &physics, Pose eye, const Hit &hit, float dt) {
    // A level gaze needs room for the shoes even when the target is far away.
    const V offset = rotate(eye.rot, {0.64f, 0.62f, 3.75f});
    const float length = Vector3Length(offset);
    const V back = offset / length;
    float limit = length;

    // At 65 degrees and 21:9, the corners of the 45 mm near plane are 86 mm from the lens.
    // Centre the passage capsule on the lens, including the 20 mm lift above the feet.
    constexpr float height = .242f, radius = .12f;
    const V start = eye.pos - up * (height/2 + .02f);
    auto clear = [&](float reach) {
        return physics.passage(-1,start,start + back * reach,height,radius);
    };
    if (!clear(length)) {
        float blocked = length;
        limit = 0;
        while (blocked - limit > .005f) {
            const float middle = (blocked + limit) / 2;
            if (clear(middle)) limit = middle;
            else blocked = middle;
        }
        // Reserve zero for a fresh camera even when an object touches the eye.
        limit = std::max(.01f,limit);
    }

    // Only the return to open space has inertia. A new camera starts at the safe distance.
    if (distance == 0 || distance >= limit) distance = limit;
    else distance += (limit - distance) * (1 - std::exp(-5 * std::max(dt, 0.f)));
    if (distance < 1.f) return std::nullopt;

    const V position = eye.pos + back * distance;
    const V forward = rotate(eye.rot, front);
    const V target = hit.kind == HitKind::Miss ? eye.pos + forward * 60.f : hit.point;
    // The shortest rotation retains eye roll even when the player looks straight up.
    const Q aim = QuaternionFromVector3ToVector3(forward, Vector3Normalize(target - position));
    return Pose{position, compose(aim, eye.rot)};
}

} // namespace office
