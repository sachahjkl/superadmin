#pragma once

#include <cstdint>

namespace office {
enum class UpdateStage { Idle, Downloading, Verifying, Installing, Ready, Failed };
struct UpdateProgress {
    UpdateStage stage;
    uint64_t received, total;
};

UpdateProgress linuxUpdateProgress();
void startLinuxUpdate();
int checkLinuxUpdate(bool reportCli = false);
} // namespace office
