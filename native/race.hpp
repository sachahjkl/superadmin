#pragma once

#include "scene.hpp"

namespace office::race {

// Gate zero is the shared start and finish. The HUD can always target gates[next].
inline constexpr std::array<V,4> gates{{
    {14.1f,.515f,74}, {22,.515f,65.1f}, {29.9f,.515f,73.5f}, {22,.515f,81.9f}
}};
inline constexpr int gateCount = int(gates.size());
inline constexpr int resetControl = 100;

enum class Transition { None, Start, Gate, Finish, Cancel };

struct Lap {
    bool running = false, finished = false;
    float elapsed = 0, best = 0;
    int next = 0;

    void cancel();
    Transition step(V from, V to, float dt);

private:
    V last{};
};

void build(Level &level);

} // namespace office::race
