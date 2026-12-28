#include "assets.hpp"
#include <raylib.h>
#include <climits>
#include <cstdint>
#include <cstring>

namespace office {
namespace {
struct Asset {
    const char *path;
    const unsigned char *data;
    const std::uint64_t *size;
};

#include "assets.inc"

unsigned char *loadAsset(const char *path, int *size) {
    if (!size) return nullptr;
    *size = 0;
    if (!path) return nullptr;
    for (const Asset &asset : assets) {
        if (std::strcmp(path, asset.path) != 0) continue;
        const auto length = *asset.size;
        if (!length || length > INT_MAX) return nullptr;
        auto *copy = static_cast<unsigned char *>(MemAlloc(static_cast<unsigned int>(length)));
        if (!copy) return nullptr;
        std::memcpy(copy, asset.data, length);
        *size = static_cast<int>(length);
        return copy;
    }
    return nullptr;
}
} // namespace

void useEmbeddedAssets() {
    SetLoadFileDataCallback(loadAsset);
}
} // namespace office
