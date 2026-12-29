#pragma once
#include "building.hpp"
#include "lift.hpp"

namespace office::lift {

struct Cargo {
    vector<int> objects, people;
    bool empty() const { return objects.empty() && people.empty(); }
    void clear() { objects.clear(); people.clear(); }
    bool operator==(const Cargo &) const = default;
};

class Freight {
    vector<Physics::Occupant> cabin;
    Cargo observed;
    bool inspect(const Floor &floor,Deck deck);
public:
    Cargo load;
    bool board(const Floor &floor,Deck deck);
    bool secure(const Floor &floor,Deck deck);
    bool clearLanding(const Floor &floor,Deck deck);
    Delivery prepare(const Floor &floor,V delta) const;
    bool transfer(Floor &from,Floor &to,V delta) const;
};

} // namespace office::lift
