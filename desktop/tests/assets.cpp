#include "../assets.hpp"
#include <raylib.h>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

namespace fs = std::filesystem;

static bool matches(const fs::path &file, const std::string &prefix) {
    const auto path = prefix + "/" + file.filename().string();
    int size = 0;
    std::unique_ptr<unsigned char, decltype(&UnloadFileData)> data(
        LoadFileData(path.c_str(), &size), UnloadFileData);
    std::ifstream input(file, std::ios::binary);
    if (!data || size <= 0 || fs::file_size(file) != static_cast<unsigned>(size)) return false;
    std::string bytes(size, '\0');
    if (!input.read(bytes.data(), size) || std::memcmp(data.get(), bytes.data(), size)) return false;
    data.get()[0] ^= 1;
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "Usage: %s ASSETS FONTS\n", argv[0]);
        return 2;
    }
    office::useEmbeddedAssets();
    for (const auto &entry : fs::directory_iterator(argv[1])) {
        const auto ext = entry.path().extension();
        if (!entry.is_regular_file() || (ext != ".png" && ext != ".jpg" && ext != ".ogg")) continue;
        if (!matches(entry.path(), "office")) return 1;
    }
    for (const char *name : {"DejaVuSans.ttf", "DejaVuSansCondensed-Bold.ttf", "DejaVuSansMono.ttf"}) {
        if (!matches(fs::path(argv[2]) / name, "fonts")) return 1;
    }
    for (const char *path : {"", "office/missing.png", "fonts/../fonts/DejaVuSans.ttf",
                             "fonts//DejaVuSans.ttf", "fonts/dejavusans.ttf", static_cast<const char *>(argv[0])}) {
        int size = 1;
        if (LoadFileData(path, &size) || size != 0) return 1;
    }
    return 0;
}
