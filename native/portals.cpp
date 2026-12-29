#include "portals.hpp"
#include "research.hpp"

namespace office::research {
namespace {

// The solid wall is 5 cm behind each plane. Leave the trailing face beyond
// the trigger at the exit, even if the traveller comes to an immediate stop.
constexpr float threshold = .12f;
constexpr float clearance = .26f;
constexpr float padding = .02f;
constexpr float playerRadius = .31f;

struct Gate {
    V entry, exit;
    float sign;

    float gap(V centre, V half) const {
        return (entry.x-centre.x)*sign-half.x;
    }

    bool fits(V centre, V half) const {
        return half.x <= portalWidth*.5f &&
            std::abs(centre.z-entry.z)+half.z <= portalWidth*.5f-padding &&
            centre.y-half.y >= entry.y-portalHeight*.5f-padding &&
            centre.y+half.y <= entry.y+portalHeight*.5f-padding;
    }

    V offset(V centre, V half) const {
        return {exit.x+sign*(half.x+clearance)-centre.x,0,exit.z-entry.z};
    }
};

constexpr Gate gates[] = {{west,east,-1},{east,west,1}};

struct PlayerBounds {
    V centre, half;
    explicit PlayerBounds(V eye) {
        // The eye follows the crouch. Allow for landing bob and the capsule padding.
        const float bottom = std::max(0.f,eye.y-1.67f);
        const float top = eye.y+.23f;
        centre = {eye.x,(bottom+top)*.5f,eye.z};
        half = {playerRadius,(top-bottom)*.5f,playerRadius};
    }
    bool overlaps(V point, V radius) const {
        const V d = point-centre;
        const V size = radius+half;
        return std::abs(d.x)<size.x && std::abs(d.y)<size.y && std::abs(d.z)<size.z;
    }
};

bool clearExit(const Physics &physics, V centre, V half) {
    if (physics.occupied(centre,half)) return false;
    // Let a grounded prop keep its floor contact without testing the padding below it.
    const float bottom = std::max(.002f,centre.y-half.y);
    const float top = centre.y+half.y;
    centre.y = (bottom+top)*.5f;
    half.y = (top-bottom)*.5f;
    return !physics.fixedOccupied(centre,half);
}

} // namespace

void Portals::reset() {
    cursor = {};
    events.clear();
    candidates.clear();
    neighbours.clear();
}

void Portals::step(Physics &physics, Player &player, int heldObject, int drivenObject, bool canWalk, float dt) {
    events.clear();
    if (!(dt>0) || !std::isfinite(dt)) return;
    if (canWalk && !player.flying() && !physics.holding() && heldObject<0 && drivenObject<0) {
        const V eye = player.eye().pos;
        const PlayerBounds body(eye);
        for (const auto &gate : gates) {
            const float distance = gate.gap(body.centre,body.half);
            if (distance < -.08f || distance > threshold || !gate.fits(body.centre,body.half)) continue;
            const V delta = gate.offset(body.centre,body.half);
            const V target = body.centre+delta;
            const V feet = target-up*body.half.y;
            if (physics.occupied(target,body.half) ||
                !physics.passage(-1,feet,feet,2*body.half.y,playerRadius)) continue;
            player.translate(delta);
            events.push_back({-1,eye,player.eye().pos});
            break;
        }
    }

    const PlayerBounds body(player.eye().pos);
    // Linear casts cap prop speed at 65 m/s. Trigger fast throws one tick before wall contact.
    dt = std::min(dt,1.f/120);
    const float reach = threshold+65*dt;
    for (size_t side=0; side<std::size(gates); ++side) {
        const auto &gate = gates[side];
        physics.occupants(gate.entry,{reach,portalHeight*.5f,portalWidth*.5f},candidates);
        // A pile at the entrance must not cause a quadratic number of local queries.
        // Resume at the next candidate so a blocked stack cannot starve the rest.
        int checks = 8;
        for (size_t i=0; i<candidates.size() && checks>0; ++i) {
            if (cursor[side]>=candidates.size()) cursor[side]=0;
            const auto &item = candidates[cursor[side]++];
            if (item.kind != HitKind::Object || item.index == heldObject || item.index == drivenObject) continue;
            const V centre = (item.low+item.high)*.5f;
            const V half = (item.high-item.low)*.5f;
            if (!gate.fits(centre,half)) continue;
            const float distance = gate.gap(centre,half);
            const float speed = gate.sign*physics.pointVelocity(item.index,centre).x;
            if (distance < -.08f || speed < -.01f || distance > threshold+speed*dt) continue;

            const V delta = gate.offset(centre,half);
            const V margin = half+V{padding,padding,padding};
            if (body.overlaps(centre,margin) || body.overlaps(centre+delta,margin)) continue;
            --checks;
            // Keep a stack, its support and any passenger together on the source side.
            physics.occupants(centre,margin,neighbours);
            if (neighbours.size()!=1 || !clearExit(physics,centre+delta,margin)) continue;
            const V from = physics.object(item.index).pos;
            physics.translateObject(item.index,delta);
            events.push_back({item.index,from,physics.object(item.index).pos});
        }
    }
}

} // namespace office::research
