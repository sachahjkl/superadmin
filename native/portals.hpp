#pragma once
#include "player.hpp"
#include <span>

namespace office::research {

struct Crossing {
    int index;
    V from, to;
};

class Portals {
public:
    void reset();
    void step(Physics &physics, Player &player, int heldObject, int drivenObject, bool canWalk, float dt);
    std::span<const Crossing> crossings() const { return events; }

private:
    std::array<size_t,2> cursor{};
    vector<Crossing> events;
    vector<Physics::Occupant> candidates, neighbours;
};

} // namespace office::research
