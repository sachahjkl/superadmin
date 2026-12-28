#pragma once

#include <functional>
#include <memory>
#include <string>

namespace office {
struct MacConnection {
    virtual ~MacConnection() = default;
};

// Stop the mailbox before releasing the connection. Destroy the mailbox last.
std::unique_ptr<MacConnection> connectMac(void *handle, std::string origin, std::string password,
                                          std::function<void(std::string)> remember);
} // namespace office
