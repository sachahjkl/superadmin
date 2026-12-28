#pragma once
#include "office.hpp"

namespace office {

// Use the wall clock across swaps. The simulation clamps long frames to limit physics catch-up.
struct Benchmark {
    static constexpr int warmup=30, samples=180;
    std::array<std::array<double,samples>,3> frames{};
    std::array<double,16> jumps{};
    size_t route=0, jump=0;
    int step=-warmup;
    double previous=0, started=0, cold=0;
    string destination;

    void present(const string &focus,bool arriving);
    bool done() const { return jump==jumps.size(); }
    void report() const;
};

} // namespace office
