#include "building.hpp"
#include <ctime>

namespace office {

WallTime localClock() {
    const auto now=std::time(nullptr);
    std::tm local{};
    if (!localtime_r(&now,&local)) return {};
    return {local.tm_hour*3600+local.tm_min*60+local.tm_sec,
            static_cast<short>(local.tm_wday),static_cast<short>(local.tm_mday)};
}

} // namespace office
