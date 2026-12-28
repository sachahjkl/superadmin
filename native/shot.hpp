#pragma once
#include "physics.hpp"

namespace office {

struct ShotPath {
    V origin, end;
    Hit contact;
    bool clear;

    // An intervening body can receive an impulse, never the action under the crosshair.
    bool selected(const Hit &sight) const {
        return contact.kind==HitKind::Person && sight.kind==HitKind::Person && contact.index==sight.index;
    }
};

inline ShotPath shotPath(const Physics &physics, Pose eye, V muzzle, const Hit &sight, float range=70.f) {
    const V forward=rotate(eye.rot,front);
    const V goal=sight.kind==HitKind::Miss ? eye.pos+forward*range : sight.point;
    const V hand=muzzle-eye.pos;
    const auto near=physics.pick({eye.pos,hand},Vector3Length(hand));
    if (near.kind!=HitKind::Miss && (sight.kind==HitKind::Miss || near.distance<sight.distance))
        return {near.point,near.point,near,false};
    // The first-person model can extend through a wall when the player is against it.
    if (Vector3DotProduct(goal-muzzle,forward)<.025f || near.kind!=HitKind::Miss)
        return {goal,goal,sight,false};
    const V line=goal-muzzle;
    const auto contact=physics.pick({muzzle,line},Vector3Length(line));
    if (contact.kind!=HitKind::Miss) return {muzzle,contact.point,contact,true};
    return {muzzle,goal,sight,true};
}

} // namespace office
