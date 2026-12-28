#pragma once

#include "office.hpp"

namespace office {

struct RoomAddress {
    string project, id;
    int slot = -1;
};

class Directory {
public:
    explicit Directory(bool training);
    ~Directory();
    Directory(const Directory &) = delete;
    Directory &operator=(const Directory &) = delete;

    // The roots arrive in creation order. Shared slots take precedence over local assignments.
    void allocate(const string &server, vector<RoomAddress> &roots, const vector<RoomAddress> &shared);
    std::array<string, 9> pins(const string &server);
    std::array<string, 9> togglePin(const string &server, size_t index, const string &id);
    bool unavailable() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace office
