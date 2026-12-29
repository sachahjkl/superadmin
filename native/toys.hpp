#pragma once
#include "physics.hpp"
#include <span>

namespace office {

constexpr float toyInterval(Tool tool) {
    switch (tool) {
        case Tool::Stapler: return .12f;
        case Tool::Band: return .38f;
        case Tool::Plane: return .80f;
        case Tool::Extinguisher: return 1.f/15;
        default: return 0;
    }
}

struct Missile {
    Tool tool;
    V point, velocity, previous;
    float age = 0;
    int bounces = 0;
};

struct ToyImpact {
    Tool tool;
    Hit hit;
    V velocity; // Incoming world velocity in m/s.
    bool bounced;
};

class Toys {
public:
    static constexpr size_t capacity = 48;

    bool launch(Tool tool, V muzzle, V unitDirection);
    // Retain fractional ticks. Limit a single call to eight ticks after a stall.
    void step(const Physics &physics, float dt);
    void clear();
    std::span<const Missile> flying() const { return {missiles.data(),count}; }
    std::span<const ToyImpact> impacts() const { return {contacts.data(),hits}; }

private:
    // Each band can bounce twice before its final contact, even in one tick.
    std::array<Missile,capacity> missiles{};
    std::array<ToyImpact,3*capacity> contacts{};
    size_t count = 0, hits = 0;
    double remainder = 0;
    float sprayAngle = 0;

    bool advance(const Physics &physics, Missile &missile);
};

} // namespace office
