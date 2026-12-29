#pragma once
#include "player.hpp"
#include "portal.hpp"
#include <span>

namespace office::research {

struct Crossing {
    int index;
    V from, to;
};

class Portals {
public:
    PortalSet gates;
    void reset();
    void step(Physics &physics,const Player &player,int heldObject,int drivenObject,float dt);
    std::span<const Crossing> crossings() const { return events; }

private:
    std::array<size_t,PortalSet::count> cursor{};
    vector<Crossing> events;
    vector<Physics::Occupant> candidates, neighbours;
};

} // namespace office::research
