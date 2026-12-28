#pragma once
#include "office.hpp"

namespace office {

// Only the office worker calls these functions. The simulation owns no connection.
class Training {
public:
    explicit Training(int seed);
    ~Training();
    vector<Packet> start();
    vector<Packet> handle(const Packet &command);
    vector<Packet> tick(double seconds);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
